#include "canvas.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { S = CANVAS_SCALE, W = CANVAS_WIDTH, FULL = 248 };   /* une composante va de 0 à 248 : cinq bits de la console, et trois de plus */
enum { LUT_DIRECT = 1, LUT_IMAGES = 2, LUTS = LUT_IMAGES + CANVAS_IMAGES };

#define REG(l, address) PPU_REG((l)->registers, address)

void canvas_init(hd_canvas *c, const hd_machine *machine, const hd_drawing *shown, const hd_pack *pack, canvas_options options)
{
    memset(c, 0, sizeof *c);
    c->machine = machine;
    c->shown = shown;
    c->pack = pack;
    c->options = options;
    for (unsigned y = 0; y < PPU_HEIGHT; y++)
        c->lines[y].registers[0] = 0x80;           /* écran éteint tant que rien n'a été reçu */
}

/* --- Réception des lignes */

static void images_find(hd_canvas *c)
{
    c->image_count = 0;
    memset(c->replaced, 0, sizeof c->replaced);
    for (unsigned i = 0; c->pack && i < c->shown->count && c->image_count < CANVAS_IMAGES; i++) {
        canvas_image *image = &c->images[c->image_count];
        image->drawn = c->shown->items[i];
        if (!image->drawn.name || !pack_find(c->pack, image->drawn.name, &image->image))
            continue;
        c->image_count++;
        for (unsigned k = 0; k < image->drawn.count && image->drawn.first + k < PPU_SPRITE_COUNT; k++)
            c->replaced[image->drawn.first + k] = true;
    }
}

static bool line_used(const layer_line *l)
{
    unsigned any = 0;
    for (unsigned x = 0; x < PPU_WIDTH; x++)
        any |= l->index[x];
    return any;
}

static unsigned wanted_layers(const canvas_line *l)
{
    return REG(l, 0x212C) | (REG(l, 0x2130) & 2 ? REG(l, 0x212D) : 0u);
}

static bool line_is_7(const canvas_line *l) { return (REG(l, 0x2105) & 7) == 7; }

void canvas_take(hd_ppu *p, unsigned y, void *canvas)
{
    hd_canvas *c = canvas;
    unsigned row = y - 1;
    canvas_line *l = &c->lines[row];
    if (!row) {
        c->ppu = p;
        c->palette_count = 0;
        images_find(c);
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
    unsigned wanted = wanted_layers(l);
    if (line_is_7(l)) {
        l->trip = ppu_trip_7(p, y);
        c->used[1][row] = wanted & 1;
    } else {
        for (unsigned plane = 1; plane <= 4; plane++) {
            if (!l->layout.bits[plane - 1] || !(wanted >> (plane - 1) & 1))
                continue;
            layer_line *out = &c->layers[plane][row];
            ppu_background(p, plane, l->layout.bits[plane - 1], y, l->layout.planes[plane - 1], out);
            c->used[plane][row] = line_used(out);
        }
    }
    if (wanted & 0x10) {
        ppu_sprites(p, y, l->layout.sprites, c->replaced, c->options.limited, &c->layers[PPU_SPRITES][row], c->owners[row]);
        c->used[PPU_SPRITES][row] = line_used(&c->layers[PPU_SPRITES][row]);
    }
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
        if (REG(l, 0x2100) & 0x80 || !(wanted_layers(l) >> bit & 1) || (layer && (line_is_7(l) || !l->layout.bits[layer - 1])))
            break;
        found = (unsigned)next;
    }
    return found;
}

static void layer_repeat(const uint8_t *key, const uint8_t *value, big_lines *out)
{
    for (unsigned x = 0; x < W; x++) {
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
            layer_repeat(c->layers[layer][row].index, layer_values(c, layer, row), out);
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
        line_pad(&small[k], c->layers[layer][rows[k]].index, layer_values(c, layer, rows[k]), PPU_WIDTH);
    /* À demi-taille : bas de la ligne du dessus, haut et bas de celle-ci, haut de celle du dessous. */
    static const uint8_t SOURCES[4][3] = { { 2, 1, 0 }, { 1, 2, 3 }, { 3, 2, 1 }, { 2, 3, 4 } };
    for (unsigned k = 0; k < 4; k++) {
        uint8_t key[W / 2], value[W / 2];
        half_scale(&small[SOURCES[k][0]], &small[SOURCES[k][1]], &small[SOURCES[k][2]], PPU_WIDTH, key, value);
        line_pad(&middle[k], key, value, W / 2);
    }
    for (unsigned j = 0; j < S; j++) {
        unsigned at = 1 + j / 2;
        half_scale(&middle[j & 1 ? at + 1 : at - 1], &middle[at], &middle[j & 1 ? at - 1 : at + 1], W / 2, out->key[j], out->value[j]);
    }
    return true;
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

static void layer_7(const hd_canvas *c, unsigned row, big_lines *out)
{
    enum { JUMP = 32 << 8, TURN = 256 };           /* au-delà, les deux lignes ne montrent pas la même surface */
    const ppu_trip *t = &c->lines[row].trip;
    unsigned mosaic = REG(&c->lines[row], 0x2106) & 1 ? (REG(&c->lines[row], 0x2106) >> 4) + 1u : 1;
    bool fine = c->options.fine && mosaic == 1;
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
            for (unsigned i = 0; i < W; i++) {
                int at = (int)(i / S - i / S % mosaic);
                out->key[0][i] = ppu_point_7(c->ppu, t->x + at * t->step_x, t->y + at * t->step_y);
            }
        } else {
            x -= 3 * step_x;                       /* le point de la console est au milieu des quatre points HD */
            y -= 3 * step_y;
            for (unsigned i = 0; i < W; i++, x += 2 * step_x, y += 2 * step_y)
                out->key[j][i] = ppu_point_7(c->ppu, (int)(x >> 6), (int)(y >> 6));
        }
        memset(out->value[j], c->lines[row].layout.planes[0][0], W);
    }
}

/* --- Fenêtres */

static void edges(const hd_canvas *c, unsigned row, unsigned j, uint16_t left_reg, int *left, int *right)
{
    enum { JUMP = 24 };
    const canvas_line *l = &c->lines[row], *o = line_toward(c, row, j);
    int a = REG(l, left_reg), b = REG(l, left_reg + 1) + 1;
    *left = a * S;
    *right = b * S;
    if (a >= b || !o)
        return;
    int oa = REG(o, left_reg), ob = REG(o, left_reg + 1) + 1;
    if (oa >= ob)
        return;
    if (abs(oa - a) <= JUMP)
        *left = (int)(eighths(a, oa, j) * S / 8);
    if (abs(ob - b) <= JUMP)
        *right = (int)(eighths(b, ob, j) * S / 8);
}

static void span_fill(uint8_t *out, int left, int right, bool inverted)
{
    memset(out, inverted, W);
    if (left < right)
        memset(out + left, !inverted, (size_t)(right - left));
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

/* Couleurs normales d'un personnage, dans la ROM du joueur : première variante de sa palette ($09:8000, cinq octets par entrée). */
static bool reference_palette(const hd_machine *m, uint32_t name, rgb_color out[16])
{
    if (name >> 28 != 1)
        return false;
    uint32_t address = hd_r24(m, 0x098000 + 5 * (64 + 16 * (name >> 16 & 15)));
    for (unsigned i = 0; i < 16; i++)
        out[i] = word_rgb(hd_r16(m, address + 2 * i));
    return true;
}

static void image_colors(const hd_canvas *c, const canvas_image *image, const uint8_t *cgram, uint32_t lut[PACK_COLORS])
{
    rgb_color reference[16];
    bool known = reference_palette(c->machine, image->drawn.name, reference);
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
    for (unsigned i = 0; i < c->image_count; i++)
        image_colors(c, &c->images[i], cgram, b->luts[LUT_IMAGES + i]);
}

static int floor_div(int a, int b) { return a / b - (a % b < 0); }

/* Une ligne d'une image HD, par-dessus les sprites de numéro plus grand. */
static void image_row(const hd_canvas *c, unsigned number, int line, uint8_t *key, uint8_t *owner, uint8_t *lut)
{
    const canvas_image *image = &c->images[number];
    const pack_image *a = &image->image;
    int scale = (int)a->scale, down = line - image->drawn.y * S, from = image->drawn.x * S;
    if (image->drawn.flags & 0x80)
        down = -1 - down;
    int row = floor_div(down * scale, S) + a->anchor_y;
    if (row < 0 || row >= (int)a->height)
        return;
    uint8_t points[PACK_SIDE_MAX];
    pack_row(c->pack, a, (unsigned)row, points);
    for (int x = 0; x < W; x++) {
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
    memset(b->lut, 0, sizeof b->lut);
    const canvas_line *l = &c->lines[row];
    uint8_t depths[256];
    memset(depths, 0, sizeof depths);
    for (unsigned i = 0; i < PPU_SPRITE_COUNT; i++)
        depths[i] = l->layout.sprites[c->ppu->oam[4 * i + 3] >> 4 & 3];
    for (unsigned j = 0; j < S; j++) {
        uint8_t *key = b->layer.key[j], *value = b->layer.value[j];
        for (unsigned i = c->image_count; i-- > 0;)
            image_row(c, i, (int)(row * S + j), key, value, b->lut[j]);
        bool math[LUTS] = { false };
        for (unsigned i = 0; i < c->image_count; i++)
            math[LUT_IMAGES + i] = c->images[i].drawn.flags & 8;       /* quatre dernières palettes : mélangées */
        for (unsigned x = 0; x < W; x++) {
            if (!key[x])
                continue;
            b->math[j][x] = b->lut[j][x] ? math[b->lut[j][x]] : key[x] >= 192;
            value[x] = depths[value[x]];
        }
    }
    return true;
}

static void screen_merge(big_screen *restrict o, const uint8_t *restrict key, const uint8_t *restrict depth, const uint8_t *restrict lut,
                         const uint8_t *restrict math, const uint8_t *restrict hidden)
{
    for (unsigned x = 0; x < W; x++) {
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
                screen_merge(&b->screens[s][j], b->layer.key[j], b->layer.value[j], b->lut[j], math ? b->math[j] : NONE,
                             windowed && REG(l, 0x212E + s) >> bit & 1 ? hidden : NONE);
        }
    }
}

static bool in_region(unsigned when, bool inside) { return when == 3 || (when == 2 && inside) || (when == 1 && !inside); }

static void bytes_blend(uint8_t *restrict a, const uint8_t *restrict b, const uint8_t *restrict apply, const uint8_t *restrict half, bool subtract)
{
    for (unsigned i = 0; i < 4 * W; i++) {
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
    unsigned control = REG(l, 0x2130), math = REG(l, 0x2131), brightness = REG(l, 0x2100) & 15;
    const uint32_t *luts = b->luts[0];
    for (unsigned x = 0; x < W; x++)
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
        for (unsigned x = 0; x < W; x++) {
            bool there = sub && sub->depth[x];     /* là où le second écran est vide, la couleur fixe, sans moitié */
            out[x] &= ~black[inside[x]];
            other[x] = there ? luts[(unsigned)sub->lut[x] << 8 | sub->index[x]] : fixed;
            apply[x] = main->math[x] ? open[inside[x]] : 0;
            half[x] = math & 0x40 && (!sub || there) ? ~black[inside[x]] : 0;
        }
        bytes_blend((uint8_t *)out, (const uint8_t *)other, (const uint8_t *)apply, (const uint8_t *)half, math & 0x80);
    }
    if (brightness < 15) {
        uint8_t *bytes = (uint8_t *)out;
        for (unsigned i = 0; i < 4 * W; i++)
            bytes[i] = (uint8_t)((uint32_t)bytes[i] * brightness * 4370 >> 16);    /* divisé par 15, juste jusqu'à 248 × 15 */
    }
    for (unsigned x = 0; x < W; x++)
        out[x] |= 0xFF000000 | (out[x] >> 5 & 0x070707);   /* 248 devient 255 ; les cinq bits de la console ne changent pas */
}

static void line_paint(const hd_canvas *c, unsigned row, brush *b, uint32_t *out)
{
    const canvas_line *l = &c->lines[row];
    if (REG(l, 0x2100) & 0x80) {
        for (unsigned x = 0; x < S * W; x++)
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
        if (line_is_7(l))
            layer_7(c, row, &b->layer);
        else if (!layer_enlarge(c, plane, row, &b->layer))
            continue;
        memset(b->lut, l->layout.bits[plane - 1] == 8 && REG(l, 0x2130) & 1 ? LUT_DIRECT : 0, sizeof b->lut);
        layer_merge(c, row, plane, b);
    }
    if (wanted & 0x10 && sprites_paint(c, row, b))
        layer_merge(c, row, PPU_SPRITES, b);
    for (unsigned j = 0; j < S; j++)
        row_finish(c, row, j, b, out + j * W);
}

void canvas_paint(const hd_canvas *c, unsigned from, unsigned to, uint32_t *picture)
{
    brush b;
    b.palette = ~0u;
    for (unsigned row = from; row < to; row++)
        line_paint(c, row, &b, picture + (size_t)row * S * W);
}
