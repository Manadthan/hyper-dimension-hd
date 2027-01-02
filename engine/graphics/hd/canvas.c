#include "canvas.h"
#include "beams.h"
#include "game.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { S = CANVAS_SCALE, W = CANVAS_WIDE, FULL = 248 };   /* une composante va de 0 à 248 : cinq bits de la console, et trois de plus */
enum { LUT_DIRECT = 1, LUT_TINTS = 2, LUT_IMAGES = 3, LUT_PLANES = LUT_IMAGES + CANVAS_IMAGES, LUTS = LUT_PLANES + CANVAS_PLANES };

#define REG(l, address) PPU_REG((l)->registers, address)

void canvas_init(hd_canvas *c, const hd_machine *machine, const hd_drawing *shown, const hd_pack *pack, canvas_options options)
{
    memset(c, 0, sizeof *c);
    c->machine = machine;
    c->shown = shown;
    c->pack = pack;
    c->options = options;
    c->stage = -1;
    c->width = options.wide ? PPU_WIDE : PPU_WIDTH;
    for (unsigned y = 0; y < PPU_HEIGHT; y++)
        c->lines[y].registers[0] = 0x80;           /* écran éteint tant que rien n'a été reçu */
}

/* --- Réception des lignes */

/* Rang d'une image parmi les sprites : celui de son premier, ou, si aucun n'est sur l'écran d'origine, après eux tous. */
static uint8_t image_rank(const hd_drawing *shown, unsigned i)
{
    return shown->items[i].count ? shown->items[i].first : (uint8_t)(PPU_SPRITE_COUNT + i);
}

/* Joueur à qui est cette image, d'après sa palette ($01:8004) ; -1 pour un objet. */
static int player_of(const hd_drawn *d) { return d->name >> 28 == 1 ? d->flags >> 1 & 1 : -1; }

static bool image_find(const hd_canvas *c, const hd_drawn *d, pack_image *out)
{
    int player = player_of(d);
    return (player >= 0 && c->shown->formed[player] && pack_find(c->pack, HD_FORMED(d->name), out)) || pack_find(c->pack, d->name, out);
}

/* Un objet que contient déjà le dessin du combattant qui le porte : le plus proche de ce personnage, s'ils sont deux. */
static bool object_included(const hd_canvas *c, const hd_drawn *d)
{
    pack_image unused;
    uint32_t character = d->name >> 16 & 0xFF;
    if (d->name >> 28 != 2 || !pack_find(c->pack, HD_INCLUDED(character, d->name >> 8 & 0xFF), &unused))
        return false;
    const hd_drawn *owner = NULL;
    for (unsigned i = 0, best = 0; i < c->shown->count; i++) {
        const hd_drawn *f = &c->shown->items[i];
        unsigned far = (unsigned)(abs(f->x - d->x) + abs(f->y - d->y));
        if (player_of(f) >= 0 && (f->name >> 16 & 0xFF) == character && (!owner || far < best)) {
            owner = f;
            best = far;
        }
    }
    return owner && image_find(c, owner, &unused);
}

static void images_find(hd_canvas *c)
{
    c->image_count = 0;
    memset(c->replaced, 0, sizeof c->replaced);
    for (unsigned i = 0; c->pack && i < c->shown->count && c->image_count < CANVAS_IMAGES; i++) {
        canvas_image *image = &c->images[c->image_count];
        image->drawn = c->shown->items[i];
        bool included = object_included(c, &image->drawn);
        if (!included && (!image->drawn.name || !image_find(c, &image->drawn, &image->image)))
            continue;
        image->drawn.first = image_rank(c->shown, i);
        for (unsigned k = 0; k < image->drawn.count && image->drawn.first + k < PPU_SPRITE_COUNT; k++)
            c->replaced[image->drawn.first + k] = true;
        c->image_count += !included;
    }
}

/* Ce que porte, sur les images d'origine, un combattant transformé qui n'a pas tous ses dessins. */
static void forms_find(hd_canvas *c)
{
    c->forms[0] = c->forms[1] = NULL;
    for (unsigned i = 0; c->pack && i < c->shown->count; i++) {
        int player = player_of(&c->shown->items[i]);
        if (player < 0 || !c->shown->formed[player])
            continue;
        const hd_form *form = form_of(c->pack->forms, c->pack->form_count, c->shown->items[i].name >> 16 & 0xFF);
        if (form && form->hair)
            c->forms[player] = form;
    }
}

static bool line_used(const hd_canvas *c, const layer_line *l)
{
    unsigned any = 0;
    for (unsigned x = 0; x < c->width; x++)
        any |= l->index[x];
    return any;
}

static unsigned wanted_layers(const canvas_line *l)
{
    return REG(l, 0x212C) | (REG(l, 0x2130) & 2 ? REG(l, 0x212D) : 0u);
}

static bool line_is_7(const canvas_line *l) { return (REG(l, 0x2105) & 7) == 7; }

enum { LAST = 255 };            /* dernière position d'un plan de 512 points */

static int shift_within(int at)
{
    return at < PPU_MARGIN ? PPU_MARGIN - at : at > LAST + 1 - PPU_MARGIN ? LAST + 1 - PPU_MARGIN - at : 0;
}

static void stage_take(hd_canvas *c);

/* L'image large montre 46 points de plus de chaque côté. Les décors à plans font 512 points, et la position va de 0 à 255 : près d'un bord, l'image s'arrête
 * au bout du décor, et c'est le combat qui s'y déplace. */
static void scene_read(hd_canvas *c)
{
    enum { POSITION = 0x0560, FAR = 4 * PPU_WIDTH };
    const hd_machine *m = c->machine;
    int stage = hd_r8(m, G_STAGE), x = hd_r16(m, I_CAMERA_X_INT), y = hd_r16(m, I_CAMERA_Y_INT);
    c->fight = c->options.wide && hd_r8(m, G_MODE) == 1;
    c->slid = false;
    c->sea = c->fight && stage >= 6 && stage <= 8;
    c->short_sky = stage == 16 || stage == 17;
    c->shift = 0;
    c->bands = c->fight && hd_r8(m, G_FIGHT_STEP) & 0x40 && hd_r8(m, G_SPEED_LINES);
    c->parked = c->bands && ((hd_r8(m, G_FIGHT_STEP) & 0x3F) == 6 || (hd_r8(m, G_FIGHT_STEP) & 0x3F) == 7);
    if (stage < 3 || stage > 8) {
        int at = hd_rs16(m, POSITION);
        c->world = at < 0 ? 0 : at > LAST ? LAST : at;
        c->shift = shift_within(c->world);
    }
    for (unsigned i = 0; i < 2; i++) {
        uint16_t beam = i ? I_BEAM_2 : I_BEAM_1;
        int kind = hd_r8(m, beam), left = hd_r16(m, beam + BM_X + 0u) - x, right = hd_r16(m, beam + BM_X2 + 0u) - x;
        canvas_beam *b = &c->beams[i];
        *b = (canvas_beam){ -FAR, FAR, left, hd_r16(m, beam + BM_Y + 0u) - y, 0 };
        if (kind == 1 || kind == 3 || kind == 4) {
            b->left = left;
            b->right = right;
        } else if (kind == 2 || kind == 5) {
            b->radius = hd_r16(m, beam + BM_SIZE + 0u);
        }
    }
    c->more_count = 0;
    for (unsigned i = 0; c->fight && i < c->shown->beyond_count; i++) {
        const hd_beyond *b = &c->shown->beyond[i];
        const hd_drawn *d = &c->shown->items[b->item];
        pack_image unused;
        if (!c->pack || !d->name || (!image_find(c, d, &unused) && !object_included(c, d)))
            c->more[c->more_count++] = (ppu_sprite){ b->x, b->y, b->number, b->flags, image_rank(c->shown, b->item), b->large };
    }
}

/* Un plan lointain défile moins vite que le décor, un plan proche plus vite : il suit l'écart à son propre pas. Ses pas sont ceux de background_scroll. */
static ppu_view plane_view(const hd_canvas *c, const canvas_line *l, unsigned across)
{
    enum { HORIZON = 95, SKY = 0x40 };
    int from = l->from, now = c->world, then = now + c->shift;
    across &= 0x3FF;
    if (l->open && c->sea)                         /* le ciel fait 512 points, et défile à part ; l'horizon ne bouge pas */
        from += across > LAST || l - c->lines >= HORIZON ? 0 : shift_within((int)across);
    if (l->open && c->shift && across != (unsigned)now) {
        from = -PPU_MARGIN;
        if (across == (unsigned)now * 2)
            from += 2 * c->shift;
        else if (across == (unsigned)now / 2 + SKY)
            from += then / 2 - now / 2;
        else if (across == (unsigned)now / 4 + 0x60)
            from += then / 4 - now / 4;
    }
    if (l->open && c->short_sky && across == (unsigned)now / 2 + SKY) {
        int start = (int)across + from, last = SKY + 384 - PPU_WIDE;
        from += start < SKY ? SKY - start : start > last ? last - start : 0;
    }
    return (ppu_view){ from, c->width };
}

/* Bandes de vitesse (speed_lines_step) : 65 points de large, tous les 128. L'original n'en place que deux, coupées au bord de son écran ; le motif donne les
 * autres. Rend la place de l'une d'elles, ou -1 si les fenêtres de la ligne n'en sont pas. */
static int band_place(const canvas_line *l)
{
    int place = -1, free = 0;
    for (unsigned i = 0; i < 4; i++) {
        int edge = REG(l, 0x2126 + i);
        if (edge == 0 || edge == PPU_WIDTH - 1)
            continue;
        int at = (edge + (i & 1 ? 64 : 0)) & 127;
        if (place >= 0 && at != place)
            return -1;
        place = at;
        free++;
    }
    return free < 2 ? -1 : place;
}

/* Le bandeau du combat et les menus font 256 points : au-delà, leur plan se répéterait. */
static void margins_clear(layer_line *l)
{
    enum { RIGHT = PPU_MARGIN + PPU_WIDTH };
    memset(l->index, 0, PPU_MARGIN);
    memset(l->depth, 0, PPU_MARGIN);
    memset(l->index + RIGHT, 0, PPU_MARGIN);
    memset(l->depth + RIGHT, 0, PPU_MARGIN);
}

/* Une couleur partagée est aux cheveux si, de proche en proche, elle touche ceux-ci avant la peau. Ces points reçoivent un numéro au-dessous de 128, que les sprites
 * n'emploient pas : palette << 4, et rang de la teinte à partir de 1. */
static void hair_tint(hd_canvas *c)
{
    enum { POINTS = PPU_HEIGHT * PPU_WIDE, UNKNOWN = 1, SKIN, HAIR };
    static const int STEPS[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    uint8_t *kind = c->hair;
    unsigned first = 0, end = 0;
    memset(kind, 0, POINTS);
    const hd_drawn *mine[256] = { NULL };          /* par rang de sprite, l'image à teindre */
    for (unsigned i = 0; i < c->shown->count; i++) {
        int player = player_of(&c->shown->items[i]);
        for (unsigned k = 0; player >= 0 && c->forms[player] && (k < c->shown->items[i].count || !k); k++)
            mine[(image_rank(c->shown, i) + k) & 255] = &c->shown->items[i];
    }
    for (unsigned at = 0; at < POINTS; at++) {
        unsigned y = at / PPU_WIDE, x = at % PPU_WIDE, index = c->used[PPU_SPRITES][y] && x < c->width ? c->layers[PPU_SPRITES][y].index[x] : 0;
        const hd_drawn *image = index ? mine[c->owners[y][x]] : NULL;
        if (!image)
            continue;
        const hd_form *form = c->forms[player_of(image)];
        unsigned number = image->name & 0xFFFF;
        bool crown = form->crown_height && number >= form->crown_first && number <= form->crown_last && image->y - (int)y > form->crown_height;
        index &= 15;
        for (unsigned t = 0; t < FORM_TINTS; t++) {
            if (form->tints[t].index == index)
                kind[at] = UNKNOWN;
        }
        if (index == form->hair || (index == form->skin && !crown) || (crown && kind[at])) {
            kind[at] = index == form->skin && !crown ? SKIN : HAIR;
            c->queue[end++] = at;
        }
    }
    while (first < end) {
        unsigned at = c->queue[first++], y = at / PPU_WIDE, x = at % PPU_WIDE;
        for (unsigned k = 0; k < 4; k++) {
            unsigned nx = x + (unsigned)STEPS[k][0], ny = y + (unsigned)STEPS[k][1], next = ny * PPU_WIDE + nx;
            if (nx >= PPU_WIDE || ny >= PPU_HEIGHT || kind[next] != UNKNOWN || (c->layers[PPU_SPRITES][ny].index[nx] ^ c->layers[PPU_SPRITES][y].index[x]) & 0xF0)
                continue;
            kind[next] = kind[at];
            c->queue[end++] = next;
        }
        uint8_t *index = &c->layers[PPU_SPRITES][y].index[x];
        const hd_form *form = c->forms[*index >> 4 & 1];
        for (unsigned t = 0; kind[at] == HAIR && t < FORM_TINTS; t++) {
            if (form->tints[t].index == (*index & 15)) {
                *index = (uint8_t)((*index & 0x70) | (t + 1));
                break;
            }
        }
    }
}

void canvas_take(hd_ppu *p, unsigned y, void *canvas)
{
    hd_canvas *c = canvas;
    unsigned row = y - 1;
    canvas_line *l = &c->lines[row];
    if (!row) {
        c->ppu = p;
        c->palette_count = 0;
        images_find(c);
        forms_find(c);
        scene_read(c);
        stage_take(c);
    }
    memcpy(l->registers, p->registers, sizeof l->registers);
    for (unsigned i = 0; i < PPU_BACKDROP; i++)
        c->used[i][row] = false;
    if (ppu_is_off(p))
        return;
    l->fixed_color = p->fixed_color;
    l->layout = ppu_layout(p);
    if (!c->palette_count || memcmp(c->palettes[c->palette_count - 1], p->cgram, sizeof p->cgram))
        memcpy(c->palettes[c->palette_count++], p->cgram, sizeof p->cgram);
    l->palette = c->palette_count - 1;
    if (c->parked && band_place(l) >= 0)
        PPU_REG(l->registers, 0x212C) &= (uint8_t)~0x10;
    unsigned wanted = wanted_layers(l);
    l->open = c->fight && wanted & 0x13;           /* le bandeau n'emploie que le troisième plan */
    l->drawn[0] = l->drawn[1] = false;
    l->from = c->options.wide ? -PPU_MARGIN + (l->open ? c->shift : 0) : 0;
    c->slid |= l->open && c->shift;
    if (line_is_7(l)) {
        l->trip = ppu_trip_7(p, y);
        l->trip.x += l->from * l->trip.step_x;
        l->trip.y += l->from * l->trip.step_y;
        c->used[1][row] = wanted & 1;
        l->drawn[0] = c->stage >= 0 && c->planes[HD_FLOOR - 1].present;
    } else {
        for (unsigned plane = 1; plane <= 4; plane++) {
            if (!l->layout.bits[plane - 1] || !(wanted >> (plane - 1) & 1))
                continue;
            layer_line *out = &c->layers[plane][row];
            ppu_view view = plane_view(c, l, p->scroll[plane - 1].across);
            c->slid |= c->options.wide && view.from != -PPU_MARGIN;
            if (plane <= 2 && c->stage >= 0 && c->planes[plane - 1].present && ppu_mosaic(p, plane) == 1) {
                ppu_background_places(p, plane, y, l->layout.planes[plane - 1], view, &c->places[plane - 1][row]);
                l->drawn[plane - 1] = c->used[plane][row] = true;
                memset(out->index, 0, sizeof out->index);
                continue;
            }
            ppu_background(p, plane, l->layout.bits[plane - 1], y, l->layout.planes[plane - 1], view, out);
            if (c->options.wide && !l->open)
                margins_clear(out);
            c->used[plane][row] = line_used(c, out);
        }
    }
    if (wanted & 0x10) {
        ppu_sprites(p, y, l->layout.sprites, c->replaced, c->options.limited, (ppu_view){ l->from, c->width }, c->more, l->open ? c->more_count : 0,
                    &c->layers[PPU_SPRITES][row], c->owners[row]);
        c->used[PPU_SPRITES][row] = line_used(c, &c->layers[PPU_SPRITES][row]);
    }
    if (row == PPU_HEIGHT - 1 && (c->forms[0] || c->forms[1]))
        hair_tint(c);
}

/* --- Agrandissement : Scale2x, deux fois. Un point prend la couleur de deux voisins égaux qui se touchent dans son coin. Il ne crée aucune couleur. */

typedef struct {
    uint8_t key[S][W], value[S][W];                /* couleur, et ce qui l'accompagne : profondeur ou numéro de sprite */
} big_lines;

/* Une ligne avec un point de marge de chaque côté, pour ses voisins. */
typedef struct {
    uint8_t key[W / 2 + 2], value[W / 2 + 2];
} padded_line;

static void line_pad(padded_line *out, const uint8_t *key, const uint8_t *value, unsigned width)
{
    memcpy(out->key + 1, key, width);
    memcpy(out->value + 1, value, width);
    out->key[0] = key[0];
    out->value[0] = value[0];
    out->key[width + 1] = key[width - 1];
    out->value[width + 1] = value[width - 1];
}

/* La moitié, du côté de `near`, de la ligne `middle` agrandie deux fois. */
static void half_scale(const padded_line *restrict near, const padded_line *restrict middle, const padded_line *restrict far, unsigned width,
                       uint8_t *restrict key, uint8_t *restrict value)
{
    uint8_t keys[2][W / 2], values[2][W / 2];
    for (unsigned x = 0; x < width; x++) {
        uint8_t up = near->key[x + 1], down = far->key[x + 1], left = middle->key[x], right = middle->key[x + 2];
        uint8_t first = (uint8_t)-((left == up) & (up != right) & (left != down)), second = (uint8_t)-((right == up) & (up != left) & (right != down));
        keys[0][x] = (uint8_t)((left & first) | (middle->key[x + 1] & ~first));
        keys[1][x] = (uint8_t)((right & second) | (middle->key[x + 1] & ~second));
        values[0][x] = (uint8_t)((middle->value[x] & first) | (middle->value[x + 1] & ~first));
        values[1][x] = (uint8_t)((middle->value[x + 2] & second) | (middle->value[x + 1] & ~second));
    }
    for (unsigned x = 0; x < width; x++) {
        key[2 * x] = keys[0][x];
        key[2 * x + 1] = keys[1][x];
        value[2 * x] = values[0][x];
        value[2 * x + 1] = values[1][x];
    }
}

static const uint8_t *layer_values(const hd_canvas *c, unsigned layer, unsigned row)
{
    return layer == PPU_SPRITES ? c->owners[row] : c->layers[layer][row].depth;
}

/* La ligne voisine, ou la plus proche encore où ce plan a le même sens. */
static unsigned neighbour(const hd_canvas *c, unsigned layer, unsigned row, int step)
{
    unsigned found = row;
    for (int k = 1; k <= (step < 0 ? -step : step); k++) {
        int next = (int)row + (step < 0 ? -k : k);
        if (next < 0 || next >= PPU_HEIGHT)
            break;
        const canvas_line *l = &c->lines[next];
        unsigned bit = layer == PPU_SPRITES ? 4 : layer - 1;
        if (REG(l, 0x2100) & 0x80 || l->open != c->lines[row].open || !(wanted_layers(l) >> bit & 1) || (layer && (line_is_7(l) || !l->layout.bits[layer - 1])))
            break;
        found = (unsigned)next;
    }
    return found;
}

static void layer_repeat(const uint8_t *key, const uint8_t *value, unsigned width, big_lines *out)
{
    for (unsigned x = 0; x < S * width; x++) {
        out->key[0][x] = key[x / S];
        out->value[0][x] = value[x / S];
    }
    for (unsigned j = 1; j < S; j++) {
        memcpy(out->key[j], out->key[0], W);
        memcpy(out->value[j], out->value[0], W);
    }
}

/* Rend faux si le plan est vide à cet endroit. */
static bool layer_enlarge(const hd_canvas *c, unsigned layer, unsigned row, big_lines *out)
{
    bool smooth = c->options.smooth && (!layer || !(REG(&c->lines[row], 0x2106) >> (layer - 1) & 1));      /* une mosaïque garde ses carrés */
    if (!smooth) {
        if (c->used[layer][row])
            layer_repeat(c->layers[layer][row].index, layer_values(c, layer, row), c->width, out);
        return c->used[layer][row];
    }
    unsigned rows[5];
    bool any = false;
    for (int k = -2; k <= 2; k++) {
        rows[k + 2] = neighbour(c, layer, row, k);
        any |= c->used[layer][rows[k + 2]];
    }
    if (!any)
        return false;
    padded_line small[5], middle[4];
    for (unsigned k = 0; k < 5; k++)
        line_pad(&small[k], c->layers[layer][rows[k]].index, layer_values(c, layer, rows[k]), c->width);
    /* À demi-taille : bas de la ligne du dessus, haut et bas de celle-ci, haut de celle du dessous. */
    static const uint8_t SOURCES[4][3] = { { 2, 1, 0 }, { 1, 2, 3 }, { 3, 2, 1 }, { 2, 3, 4 } };
    for (unsigned k = 0; k < 4; k++) {
        uint8_t key[W / 2], value[W / 2];
        half_scale(&small[SOURCES[k][0]], &small[SOURCES[k][1]], &small[SOURCES[k][2]], c->width, key, value);
        line_pad(&middle[k], key, value, c->width * 2);
    }
    for (unsigned j = 0; j < S; j++) {
        unsigned at = 1 + j / 2;
        half_scale(&middle[j & 1 ? at + 1 : at - 1], &middle[at], &middle[j & 1 ? at - 1 : at + 1], c->width * 2, out->key[j], out->value[j]);
    }
    return true;
}

/* Un plan du décor, par son dessin : mêmes places et mêmes profondeurs que les tuiles d'origine. */
static void plane_paint(const hd_canvas *c, unsigned plane, unsigned row, big_lines *out)
{
    const ppu_places *from = &c->places[plane - 1][row];
    const canvas_plane *drawing = &c->planes[plane - 1];
    for (unsigned x = 0, end; x < c->width; x = end) {
        /* Une suite de points voisins dans la carte se copie d'un coup. */
        for (end = x + 1; end < c->width && from->y[end] == from->y[x] && from->x[end] == from->x[end - 1] + 1;)
            end++;
        for (unsigned j = 0; j < S; j++)
            memcpy(&out->key[j][S * x], &drawing->points[from->y[x] * S + j][from->x[x] * S], S * (end - x));
    }
    for (unsigned x = 0; x < c->width; x++)
        memset(&out->value[0][S * x], from->depth[x], S);
    for (unsigned j = 1; j < S; j++)
        memcpy(out->value[j], out->value[0], W);
}

/* --- Entre deux lignes de la console. La ligne HD j est à trois ou un huitièmes du chemin vers la ligne voisine. */

static int toward(unsigned j) { return j == 0 || j == S - 1 ? 3 : 1; }

static const canvas_line *line_toward(const hd_canvas *c, unsigned row, unsigned j)
{
    if (!c->options.fine || (j < S / 2 && !row) || (j >= S / 2 && row == PPU_HEIGHT - 1))
        return NULL;
    const canvas_line *l = &c->lines[j < S / 2 ? row - 1 : row + 1];
    return REG(l, 0x2100) & 0x80 ? NULL : l;
}

static int64_t eighths(int64_t here, int64_t there, unsigned j) { return here * (8 - toward(j)) + there * toward(j); }

/* Décors 6 à 8 : la mer occupe la moitié haute de la carte, et c'est un motif de 512 points ; l'image large en voit les répétitions. */
static uint8_t point_7(const hd_canvas *c, bool drawn, int x, int y)
{
    enum { SEA = (512 << 8) - 1 };
    if (drawn)                                     /* x et y sont en 256es de point */
        return c->planes[HD_FLOOR - 1].points[(y & SEA) * S >> 8][(x & SEA) * S >> 8];
    return c->sea ? ppu_point_7(c->ppu, x & SEA, y & SEA) : ppu_point_7(c->ppu, x, y);
}

static void layer_7(const hd_canvas *c, unsigned row, big_lines *out)
{
    enum { JUMP = 32 << 8, TURN = 256 };           /* au-delà, les deux lignes ne montrent pas la même surface */
    const ppu_trip *t = &c->lines[row].trip;
    unsigned mosaic = REG(&c->lines[row], 0x2106) & 1 ? (REG(&c->lines[row], 0x2106) >> 4) + 1u : 1;
    bool fine = c->options.fine && mosaic == 1, drawn = c->lines[row].drawn[0];
    for (unsigned j = 0; j < S; j++) {
        const canvas_line *l = line_toward(c, row, j);
        const ppu_trip *o = l && line_is_7(l) ? &l->trip : t;
        if (llabs((long long)o->x - t->x) > JUMP || llabs((long long)o->y - t->y) > JUMP || llabs((long long)o->step_x - t->step_x) > TURN
            || llabs((long long)o->step_y - t->step_y) > TURN)
            o = t;
        /* En 64es de la précision d'origine : huitièmes de ligne, et demi-points HD. */
        int64_t x = eighths(t->x, o->x, j) * 8, y = eighths(t->y, o->y, j) * 8, step_x = eighths(t->step_x, o->step_x, j), step_y = eighths(t->step_y, o->step_y, j);
        if (!fine && j) {
            memcpy(out->key[j], out->key[0], W);
        } else if (!fine) {
            for (unsigned i = 0; i < S * c->width; i++) {
                int point = (int)(i / S) + c->lines[row].from, back = (point % (int)mosaic + (int)mosaic) % (int)mosaic, at = (int)(i / S) - back;
                out->key[0][i] = point_7(c, drawn, t->x + at * t->step_x, t->y + at * t->step_y);
            }
        } else {
            x -= 3 * step_x;                       /* le point de la console est au milieu des quatre points HD */
            y -= 3 * step_y;
            for (unsigned i = 0; i < S * c->width; i++, x += 2 * step_x, y += 2 * step_y)
                out->key[j][i] = point_7(c, drawn, (int)(x >> 6), (int)(y >> 6));
        }
        memset(out->value[j], c->lines[row].layout.planes[0][0], W);
    }
}

/* --- Fenêtres */

/* Un bord tenu par celui de l'écran de la console va aussi loin que le rayon ; une fenêtre qui n'est pas un rayon ne s'arrête pas. */
static void edges_open(const hd_canvas *c, const canvas_beam *beam, unsigned row, int *a, int *b)
{
    int left = beam->left, right = beam->right, first = *a, last = *b - 1;
    if (!c->options.wide)
        return;
    if (beam->radius) {
        int down = (int)row - beam->y, half = (int)sqrtf(fmaxf(0, (float)(beam->radius * beam->radius - down * down)));
        left = beam->x - half;
        right = beam->x + half;
    }
    if (first == 0 && left < 0)
        *a = left;
    if (last == PPU_WIDTH - 1 && right > last)
        *b = right + 1;
    if (first == PPU_WIDTH - 1 && left > first)
        *a = left;
    if (last == 0 && right < 0)
        *b = right + 1;
}

static void edges(const hd_canvas *c, unsigned row, unsigned j, uint16_t left_reg, int *left, int *right)
{
    enum { JUMP = 24 };
    const canvas_line *l = &c->lines[row], *o = line_toward(c, row, j);
    const canvas_beam *beam = &c->beams[left_reg == 0x2128];
    int a = REG(l, left_reg), b = REG(l, left_reg + 1) + 1, oa = 1, ob = 0;
    bool empty = a >= b;
    if (o) {
        oa = REG(o, left_reg);
        ob = REG(o, left_reg + 1) + 1;
    }
    bool alone = empty || oa >= ob;
    if (!empty)
        edges_open(c, beam, row, &a, &b);
    if (!alone)
        edges_open(c, beam, j < S / 2 ? row - 1 : row + 1, &oa, &ob);
    *left = a * S;
    *right = b * S;
    if (!alone && abs(oa - a) <= JUMP)
        *left = (int)(eighths(a, oa, j) * S / 8);
    if (!alone && abs(ob - b) <= JUMP)
        *right = (int)(eighths(b, ob, j) * S / 8);
    *left -= l->from * S;
    *right -= l->from * S;
}

static void span_fill(uint8_t *out, int left, int right, bool inverted)
{
    left = left < 0 ? 0 : left;
    right = right > W ? W : right;
    memset(out, inverted, W);
    if (left < right)
        memset(out + left, !inverted, (size_t)(right - left));
}

static bool bands_row(const hd_canvas *c, unsigned row, unsigned j, uint8_t *restrict inside)
{
    const canvas_line *l = &c->lines[row], *o = line_toward(c, row, j);
    int place = c->bands ? band_place(l) : -1, other = o ? band_place(o) : -1;
    if (place < 0)
        return false;
    other = other < 0 ? place : place + ((other - place + 64) & 127) - 64;
    unsigned left = (unsigned)((int)(eighths(place + 128, other + 128, j) * S / 8) - l->from * S);
    bool outside = REG(l, 0x2125) >> 4 & 1;
    for (unsigned x = 0; x < W; x++)
        inside[x] = ((x - left) % (128 * S) < 65 * S) != outside;
    return true;
}

/* Comme `window` dans ppu.c, à la taille HD. Rend faux si aucune fenêtre ne concerne la source. */
static bool window_row(const hd_canvas *c, unsigned row, unsigned j, unsigned source, uint8_t *restrict inside)
{
    const canvas_line *l = &c->lines[row];
    unsigned select = REG(l, 0x2123 + source / 2) >> 4 * (source & 1) & 15u, logic = REG(l, 0x212A + source / 4) >> 2 * (source & 3) & 3u;
    int left, right;
    if (!(select & 10)) {
        memset(inside, 0, W);
        return false;
    }
    if (source == 5 && (select & 10) == 10 && bands_row(c, row, j, inside))
        return true;
    if (select & 2) {
        edges(c, row, j, 0x2126, &left, &right);
        span_fill(inside, left, right, select & 1);
    }
    if (select & 8) {
        uint8_t second[W], *restrict b = select & 2 ? second : inside;
        edges(c, row, j, 0x2128, &left, &right);
        span_fill(b, left, right, select >> 2 & 1);
        for (unsigned x = 0; b == second && x < W; x++)
            inside[x] = (uint8_t)(logic == 0 ? inside[x] | b[x] : logic == 1 ? inside[x] & b[x] : logic == 2 ? inside[x] ^ b[x] : !(inside[x] ^ b[x]));
    }
    return true;
}

/* --- Couleurs */

static unsigned to_full(unsigned v) { return v - (v >> 5); }   /* huit bits ordinaires vers 0 à 248 ; en sortie, v | v >> 5 */

static uint32_t word_color(unsigned word)
{
    return (word & 31) << 19 | (word >> 5 & 31) << 11 | (word >> 10 & 31) << 3;
}

typedef struct {
    float c[3];
} rgb_color;

static rgb_color word_rgb(unsigned word)
{
    return (rgb_color){ { (float)((word & 31) << 3), (float)((word >> 5 & 31) << 3), (float)((word >> 10 & 31) << 3) } };
}

static float light(const rgb_color *k) { return (2 * k->c[0] + 5 * k->c[1] + k->c[2]) / 8; }

/* `from`, plus claire ou plus sombre dans le rapport de `wanted` à `reference` ; `up` et `down`, de 0 à 1, en limitent l'effet. */
static rgb_color relight(const rgb_color *from, float wanted, float reference, float up, float down)
{
    rgb_color out = *from;
    for (unsigned i = 0; i < 3; i++) {
        if (wanted <= reference)
            out.c[i] *= reference > 0 ? 1 - down * (1 - wanted / reference) : 1;
        else
            out.c[i] += up * (FULL - out.c[i]) * (wanted - reference) / (FULL - reference);
    }
    return out;
}

static float apart(const rgb_color *a, const rgb_color *b)
{
    return fabsf(a->c[0] - b->c[0]) + fabsf(a->c[1] - b->c[1]) + fabsf(a->c[2] - b->c[2]);
}

/* Couleur HD `art`, dessinée pour un point de couleur `reference`, quand le jeu montre ce point en `now` : autre décor, autre joueur, éclair, fondu. Exacte si
 * `now` est la référence. Sinon, `now` éclaircie ou assombrie comme le dessin, et la teinte propre du dessin ; les deux s'effacent vers le noir et le blanc. */
static uint32_t follow(const rgb_color *art, const rgb_color *reference, const rgb_color *now)
{
    float wanted = light(art), before = light(reference), after = light(now);
    float dark = before > 0 ? fminf(1, after / before) : 1, pale = before < FULL ? fminf(1, (FULL - after) / (FULL - before)) : 1;
    float same = fminf(dark, pale);
    rgb_color out = relight(now, wanted, before, dark, pale), base = relight(reference, wanted, before, 1, 1);
    uint32_t color = 0;
    for (unsigned i = 0; i < 3; i++)
        color = color << 8 | (uint32_t)(fminf(FULL, fmaxf(0, out.c[i] + (art->c[i] - base.c[i]) * same)) + 0.5f);
    return color;
}

static unsigned cgram_word(const uint8_t *cgram, unsigned index) { return cgram[2 * index] | (unsigned)cgram[2 * index + 1] << 8; }

/* Couleurs pour lesquelles une image est dessinée, lues dans la ROM du joueur ($09:8000, cinq octets par entrée : adresse, puis taille). Rend leur nombre, au plus
 * `most` ; 0 si l'image n'en nomme pas, ou si cette palette est compressée ou n'existe pas. */
static unsigned reference_palette(const hd_machine *m, unsigned number, uint16_t *out, unsigned most)
{
    enum { NUMBERS = 400 };
    if (!number || number >= NUMBERS)
        return 0;
    uint32_t entry = 0x098000 + 5 * number, address = hd_r24(m, entry), size = hd_r16(m, entry + 3);
    unsigned count = !address || address == 0xFFFFFF ? 0 : size / 2 < most ? size / 2 : most;
    for (unsigned i = 0; i < count; i++)
        out[i] = hd_r16(m, address + 2 * i);
    return count;
}

static void image_colors(const hd_canvas *c, const canvas_image *image, const uint8_t *cgram, uint32_t lut[PACK_COLORS])
{
    uint16_t words[16] = { 0 };
    bool known = reference_palette(c->machine, image->image.palette, words, 16);
    rgb_color reference[16];
    for (unsigned i = 0; i < 16; i++)
        reference[i] = word_rgb(words[i]);
    for (unsigned k = 0; k < image->image.color_count; k++) {
        const uint8_t *e = image->image.colors + 4 * k;
        rgb_color art = { { (float)to_full(e[0]), (float)to_full(e[1]), (float)to_full(e[2]) } };
        unsigned source = e[3];
        for (unsigned i = 1; known && !e[3] && i < 16; i++) {
            if (!source || apart(&art, &reference[i]) < apart(&art, &reference[source]))
                source = i;
        }
        unsigned palette = (image->drawn.flags >> 1 & 7) ^ (source >> 4 & 7);
        rgb_color now = word_rgb(cgram_word(cgram, 128 | palette << 4 | (source & 15)));
        /* Sans référence, la couleur du jeu si elle est nommée, sinon celle du dessin. */
        bool follows = known && source < 16;
        lut[k + 1] = follow(follows || !source ? &art : &now, follows ? &reference[source] : source ? &now : &art, source ? &now : &art);
    }
}

/* Les teintes de hair_tint, qui suivent le jeu comme les couleurs d'un dessin. */
static void tint_colors(const hd_canvas *c, const hd_form *form, unsigned player, const uint8_t *cgram, uint32_t lut[PACK_COLORS])
{
    enum { FIGHTER_PALETTES = 64 };                /* seize par personnage ; la première est celle de plein jour */
    uint16_t words[16] = { 0 };
    bool known = reference_palette(c->machine, FIGHTER_PALETTES + 16u * form->character, words, 16);
    for (unsigned t = 0; t < FORM_TINTS; t++) {
        const form_tint *tint = &form->tints[t];
        rgb_color art = { { (float)to_full(tint->color[0]), (float)to_full(tint->color[1]), (float)to_full(tint->color[2]) } };
        for (unsigned palette = player; palette < 8; palette += 2) {
            rgb_color reference = word_rgb(words[tint->index]), now = word_rgb(cgram_word(cgram, 128 | palette << 4 | tint->index));
            lut[palette << 4 | (t + 1)] = known ? follow(&art, &reference, &now) : follow(&art, &art, &art);
        }
    }
}

/* --- Dessins du décor */

enum { STAGE_COLORS = 128 };

/* Couleurs que le jeu fait tourner (stage_animate) : feux, éclairs, lueurs. Un dessin ne les suit que s'il les nomme. */
static bool color_turns(int stage, unsigned index)
{
    unsigned at = index & 15;
    if (stage == 12)
        return index >= 64 && index < 112 && at >= 9;
    if (stage >= 13 && stage <= 15)
        return index >= 70 && index < 80;
    if (stage == 16 && index >= 80 && index < 112 && at >= 10)
        return true;
    return (stage == 16 || stage == 17) && ((index >= 32 && index < 80 && at >= 3 && at <= 12) || (index >= 123 && index <= 126));
}

static void plane_colors(const hd_canvas *c, int stage, const pack_image *image, canvas_plane *out)
{
    uint16_t words[STAGE_COLORS] = { 0 };
    unsigned first = stage == 12 ? 48 : 32, end = first + reference_palette(c->machine, image->palette, words + first, STAGE_COLORS - first);
    out->color_count = image->color_count;
    for (unsigned k = 0; k < image->color_count; k++) {
        const uint8_t *e = image->colors + 4 * k;
        rgb_color art = { { (float)to_full(e[0]), (float)to_full(e[1]), (float)to_full(e[2]) } };
        unsigned source = e[3] < STAGE_COLORS ? e[3] : 0;
        float best = 0;
        for (unsigned i = first; !source && i < end; i++) {
            rgb_color old = word_rgb(words[i]);
            if (!(i & 15) || color_turns(stage, i))
                continue;
            if (!out->sources[k + 1] || apart(&art, &old) < best) {
                out->sources[k + 1] = (uint8_t)i;
                best = apart(&art, &old);
            }
        }
        if (source)
            out->sources[k + 1] = (uint8_t)source;
        memcpy(out->colors[k + 1], e, 3);
        out->references[k + 1] = words[out->sources[k + 1]];
    }
}

/* Étale le dessin : quelle que soit son échelle, un point de la carte fait ensuite S points de côté. */
static void plane_spread(const hd_pack *pack, const pack_image *image, canvas_plane *out)
{
    uint8_t row[PACK_SIDE_MAX];
    uint16_t places[CANVAS_MAP];
    for (unsigned x = 0; x < CANVAS_MAP; x++)
        places[x] = (uint16_t)(x * image->scale / S % image->width);
    for (unsigned y = 0; y < CANVAS_MAP; y++) {
        unsigned from = y * image->scale / S % image->height;
        if (y && from == (y - 1) * image->scale / S) {
            memcpy(out->points[y], out->points[y - 1], CANVAS_MAP);
            continue;
        }
        pack_row(pack, image, from, row);
        for (unsigned x = 0; x < CANVAS_MAP; x++)
            out->points[y][x] = row[places[x]];
    }
}

/* Au premier affichage d'un décor, prépare ses dessins. */
static void stage_take(hd_canvas *c)
{
    int stage = hd_r8(c->machine, G_MODE) == 1 ? c->shown->stage : -1;
    if (!c->pack || stage < 0 || stage == c->stage) {
        c->stage = c->pack ? stage : -1;
        return;
    }
    c->stage = stage;
    for (unsigned plane = 1; plane <= CANVAS_PLANES; plane++) {
        canvas_plane *out = &c->planes[plane - 1];
        pack_image image;
        out->present = pack_find(c->pack, HD_STAGE(stage, plane), &image);
        if (!out->present)
            continue;
        memset(out->sources, 0, sizeof out->sources);
        plane_colors(c, stage, &image, out);
        plane_spread(c->pack, &image, out);
    }
}

static void plane_lut(const canvas_plane *plane, const uint8_t *cgram, uint32_t lut[PACK_COLORS])
{
    for (unsigned k = 1; k <= plane->color_count; k++) {
        const uint8_t *e = plane->colors[k];
        rgb_color art = { { (float)to_full(e[0]), (float)to_full(e[1]), (float)to_full(e[2]) } };
        rgb_color reference = word_rgb(plane->references[k]), now = word_rgb(cgram_word(cgram, plane->sources[k]));
        lut[k] = plane->sources[k] ? follow(&art, &reference, &now) : follow(&art, &art, &art);
    }
}

/* --- Une ligne de la console, en quatre lignes HD */

typedef struct {
    uint8_t index[W], lut[W], depth[W], math[W];
} big_screen;

typedef struct {
    uint32_t luts[LUTS][PACK_COLORS];
    unsigned palette;
    big_screen screens[2][S];
    big_lines layer;
    uint8_t lut[S][W], math[S][W];
} brush;

static void luts_make(const hd_canvas *c, brush *b, unsigned palette)
{
    const uint8_t *cgram = c->palettes[palette];
    b->palette = palette;
    for (unsigned i = 0; i < PACK_COLORS; i++) {
        b->luts[0][i] = word_color(cgram_word(cgram, i));
        b->luts[LUT_DIRECT][i] = word_color((i & 7) << 2 | (i & 0x38) << 4 | (i & 0xC0) << 7);
    }
    memcpy(b->luts[LUT_TINTS], b->luts[0], sizeof b->luts[0]);
    for (unsigned player = 0; player < 2; player++) {
        if (c->forms[player])
            tint_colors(c, c->forms[player], player, cgram, b->luts[LUT_TINTS]);
    }
    for (unsigned i = 0; i < c->image_count; i++)
        image_colors(c, &c->images[i], cgram, b->luts[LUT_IMAGES + i]);
    for (unsigned i = 0; c->stage >= 0 && i < CANVAS_PLANES; i++) {
        if (c->planes[i].present)
            plane_lut(&c->planes[i], cgram, b->luts[LUT_PLANES + i]);
    }
}

static int floor_div(int a, int b) { return a / b - (a % b < 0); }

/* Une ligne d'une image HD, par-dessus les sprites de numéro plus grand. */
static void image_row(const hd_canvas *c, unsigned number, int line, uint8_t *key, uint8_t *owner, uint8_t *lut)
{
    const canvas_image *image = &c->images[number];
    const pack_image *a = &image->image;
    int scale = (int)a->scale, down = line - image->drawn.y * S, from = (image->drawn.x - c->lines[line / S].from) * S;
    if (image->drawn.flags & 0x80)
        down = -1 - down;
    int row = floor_div(down * scale, S) + a->anchor_y;
    if (row < 0 || row >= (int)a->height || (!image->drawn.count && !c->lines[line / S].open))
        return;
    uint8_t points[PACK_SIDE_MAX];
    pack_row(c->pack, a, (unsigned)row, points);
    for (int x = 0; x < (int)c->width * S; x++) {
        int across = image->drawn.flags & 0x40 ? from - 1 - x : x - from, at = floor_div(across * scale, S) + a->anchor_x;
        if (at < 0 || at >= (int)a->width || !points[at] || (key[x] && owner[x] < image->drawn.first))
            continue;
        key[x] = points[at];
        owner[x] = image->drawn.first;
        lut[x] = (uint8_t)(LUT_IMAGES + number);
    }
}

/* Sprites de la console agrandis, puis images HD ; remplace les numéros de sprites par leurs profondeurs. */
static bool sprites_paint(const hd_canvas *c, unsigned row, brush *b)
{
    bool any = layer_enlarge(c, PPU_SPRITES, row, &b->layer);
    if (!any && !c->image_count)
        return false;
    if (!any)
        memset(b->layer.key, 0, sizeof b->layer.key);
    memset(b->lut, LUT_TINTS, sizeof b->lut);
    const canvas_line *l = &c->lines[row];
    uint8_t depths[256];
    memset(depths, 0, sizeof depths);
    for (unsigned i = 0; i < PPU_SPRITE_COUNT; i++)
        depths[i] = l->layout.sprites[c->ppu->oam[4 * i + 3] >> 4 & 3];
    for (unsigned i = 0; i < c->shown->count; i++)
        depths[PPU_SPRITE_COUNT + i] = l->layout.sprites[c->shown->items[i].flags >> 4 & 3];
    for (unsigned j = 0; j < S; j++) {
        uint8_t *key = b->layer.key[j], *value = b->layer.value[j];
        for (unsigned i = c->image_count; i-- > 0;)
            image_row(c, i, (int)(row * S + j), key, value, b->lut[j]);
        bool math[LUTS] = { false };               /* quatre dernières palettes : mélangées */
        for (unsigned i = 0; i < c->image_count; i++)
            math[LUT_IMAGES + i] = c->images[i].drawn.flags & 8;
        for (unsigned x = 0; x < S * c->width; x++) {
            if (!key[x])
                continue;
            b->math[j][x] = b->lut[j][x] == LUT_TINTS ? key[x] >> 6 & 1 : math[b->lut[j][x]];
            value[x] = depths[value[x]];
        }
    }
    return true;
}

static void screen_merge(unsigned width, big_screen *restrict o, const uint8_t *restrict key, const uint8_t *restrict depth, const uint8_t *restrict lut,
                         const uint8_t *restrict math, const uint8_t *restrict hidden)
{
    for (unsigned x = 0; x < width; x++) {
        uint8_t take = (uint8_t)-((key[x] != 0) & (depth[x] > o->depth[x]) & !hidden[x]);
        o->index[x] = (uint8_t)((key[x] & take) | (o->index[x] & ~take));
        o->lut[x] = (uint8_t)((lut[x] & take) | (o->lut[x] & ~take));
        o->depth[x] = (uint8_t)((depth[x] & take) | (o->depth[x] & ~take));
        o->math[x] = (uint8_t)((math[x] & take) | (o->math[x] & ~take));
    }
}

static void layer_merge(const hd_canvas *c, unsigned row, unsigned source, brush *b)
{
    static const uint8_t NONE[W];
    const canvas_line *l = &c->lines[row];
    unsigned bit = source == PPU_SPRITES ? 4 : source - 1;
    bool math = REG(l, 0x2131) >> bit & 1;
    for (unsigned j = 0; j < S; j++) {
        uint8_t hidden[W];
        bool windowed = false;
        for (unsigned s = 0; s < 2; s++)
            windowed |= REG(l, 0x212C + s) >> bit & 1 && REG(l, 0x212E + s) >> bit & 1;
        windowed = windowed && window_row(c, row, j, bit, hidden);
        for (unsigned s = 0; s < (REG(l, 0x2130) & 2 ? 2u : 1u); s++) {
            if (REG(l, 0x212C + s) >> bit & 1)
                screen_merge(S * c->width, &b->screens[s][j], b->layer.key[j], b->layer.value[j], b->lut[j], math ? b->math[j] : NONE,
                             windowed && REG(l, 0x212E + s) >> bit & 1 ? hidden : NONE);
        }
    }
}

static bool in_region(unsigned when, bool inside) { return when == 3 || (when == 2 && inside) || (when == 1 && !inside); }

static void bytes_blend(unsigned count, uint8_t *restrict a, const uint8_t *restrict b, const uint8_t *restrict apply, const uint8_t *restrict half, bool subtract)
{
    for (unsigned i = 0; i < count; i++) {
        int sum = subtract ? a[i] - b[i] : a[i] + b[i];
        sum = sum < 0 ? 0 : sum;
        sum = half[i] ? sum >> 1 : sum > FULL ? FULL : sum;
        a[i] = (uint8_t)((sum & apply[i]) | (a[i] & ~apply[i]));
    }
}

/* Mêmes étapes que colors_finish, dans ppu.c. */
static void row_finish(const hd_canvas *c, unsigned row, unsigned j, const brush *b, uint32_t *restrict out)
{
    const canvas_line *l = &c->lines[row];
    const big_screen *main = &b->screens[0][j], *sub = REG(l, 0x2130) & 2 ? &b->screens[1][j] : NULL;
    unsigned w = S * c->width, control = REG(l, 0x2130), math = REG(l, 0x2131), brightness = REG(l, 0x2100) & 15;
    const uint32_t *luts = b->luts[0];
    for (unsigned x = 0; x < w; x++)
        out[x] = luts[(unsigned)main->lut[x] << 8 | main->index[x]];
    if (control >> 6 || (math & 0x3F && (control >> 4 & 3) != 3)) {
        uint32_t other[W], apply[W], half[W];
        uint8_t inside[W];
        uint32_t fixed = word_color(l->fixed_color);
        window_row(c, row, j, 5, inside);
        uint32_t black[2], open[2];
        for (unsigned i = 0; i < 2; i++) {
            black[i] = in_region(control >> 6, i) ? ~0u : 0;
            open[i] = in_region(control >> 4 & 3, i) ? 0 : ~0u;
        }
        for (unsigned x = 0; x < w; x++) {
            bool there = sub && sub->depth[x];     /* là où le second écran est vide, la couleur fixe, sans moitié */
            out[x] &= ~black[inside[x]];
            other[x] = there ? luts[(unsigned)sub->lut[x] << 8 | sub->index[x]] : fixed;
            apply[x] = main->math[x] ? open[inside[x]] : 0;
            half[x] = math & 0x40 && (!sub || there) ? ~black[inside[x]] : 0;
        }
        bytes_blend(4 * w, (uint8_t *)out, (const uint8_t *)other, (const uint8_t *)apply, (const uint8_t *)half, math & 0x80);
    }
    if (brightness < 15) {
        uint8_t *bytes = (uint8_t *)out;
        for (unsigned i = 0; i < 4 * w; i++)
            bytes[i] = (uint8_t)((uint32_t)bytes[i] * brightness * 4370 >> 16);    /* divisé par 15, juste jusqu'à 248 × 15 */
    }
    for (unsigned x = 0; x < S * PPU_MARGIN && c->options.wide && !c->fight; x++)
        out[x] = out[w - 1 - x] = 0;
    for (unsigned x = 0; x < w; x++)
        out[x] |= 0xFF000000 | (out[x] >> 5 & 0x070707);   /* 248 devient 255 ; les cinq bits de la console ne changent pas */
}

static void line_paint(const hd_canvas *c, unsigned row, brush *b, uint32_t *out)
{
    const canvas_line *l = &c->lines[row];
    if (REG(l, 0x2100) & 0x80) {
        for (unsigned x = 0; x < S * S * c->width; x++)
            out[x] = 0xFF000000;
        return;
    }
    if (b->palette != l->palette)
        luts_make(c, b, l->palette);
    for (unsigned j = 0; j < S; j++) {
        memset(b->screens[0][j].index, 0, 3 * W);  /* fond : couleur 0, profondeur 0 */
        memset(b->screens[0][j].math, REG(l, 0x2131) >> 5 & 1, W);
        if (REG(l, 0x2130) & 2)
            memset(&b->screens[1][j], 0, sizeof b->screens[1][j]);
    }
    unsigned wanted = wanted_layers(l);
    memset(b->math, 1, sizeof b->math);
    for (unsigned plane = 1; plane <= 4; plane++) {
        if (!l->layout.bits[plane - 1] || !(wanted >> (plane - 1) & 1))
            continue;
        bool drawn = plane <= 2 && l->drawn[plane - 1];
        if (line_is_7(l))
            layer_7(c, row, &b->layer);
        else if (drawn)
            plane_paint(c, plane, row, &b->layer);
        else if (!layer_enlarge(c, plane, row, &b->layer))
            continue;
        if (drawn)
            memset(b->lut, LUT_PLANES + (int)(line_is_7(l) ? HD_FLOOR : plane) - 1, sizeof b->lut);
        else
            memset(b->lut, l->layout.bits[plane - 1] == 8 && REG(l, 0x2130) & 1 ? LUT_DIRECT : 0, sizeof b->lut);
        layer_merge(c, row, plane, b);
    }
    if (wanted & 0x10 && sprites_paint(c, row, b))
        layer_merge(c, row, PPU_SPRITES, b);
    for (unsigned j = 0; j < S; j++)
        row_finish(c, row, j, b, out + j * S * c->width);
}

void canvas_paint(const hd_canvas *c, unsigned from, unsigned to, uint32_t *picture)
{
    brush b;
    b.palette = ~0u;
    for (unsigned row = from; row < to; row++)
        line_paint(c, row, &b, picture + (size_t)row * S * S * c->width);
}
