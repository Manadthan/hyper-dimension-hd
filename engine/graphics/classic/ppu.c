#include "ppu_lines.h"

#include <string.h>

enum { SPRITES = PPU_SPRITES, BACKDROP = PPU_BACKDROP, SPRITE_COUNT = PPU_SPRITE_COUNT };
enum { SPRITES_PER_LINE = 32, TILES_PER_LINE = 34 };

#define REG(p, address) PPU_REG((p)->registers, address)

/* --- Registres */

void ppu_init(hd_ppu *p)
{
    memset(p, 0, sizeof *p);
    REG(p, 0x2100) = 0x80;
}

bool ppu_is_off(const hd_ppu *p) { return REG(p, 0x2100) & 0x80; }

static uint16_t vram_target(const hd_ppu *p)
{
    uint16_t a = p->vram_address;
    switch (REG(p, 0x2115) >> 2 & 3) {             /* ordre des adresses, pour envoyer des tuiles ligne par ligne */
    case 1: return (uint16_t)((a & 0xFF00) | (a & 0x001F) << 3 | (a >> 5 & 7));
    case 2: return (uint16_t)((a & 0xFE00) | (a & 0x003F) << 3 | (a >> 6 & 7));
    case 3: return (uint16_t)((a & 0xFC00) | (a & 0x007F) << 3 | (a >> 7 & 7));
    default: return a;
    }
}

static void vram_write(hd_ppu *p, unsigned high, uint8_t value)
{
    static const uint8_t STEPS[4] = { 1, 32, 128, 128 };
    p->vram[(vram_target(p) << 1 | high) & 0xFFFF] = value;
    if (REG(p, 0x2115) >> 7 == high)
        p->vram_address = (uint16_t)(p->vram_address + STEPS[REG(p, 0x2115) & 3]);
}

static void oam_write(hd_ppu *p, uint8_t value)
{
    uint16_t at = p->oam_address & 0x3FF;
    if (at >= 0x200) {
        p->oam[0x200 | (at & 0x1F)] = value;
    } else if (at & 1) {                           /* les 512 premiers octets s'écrivent par mots */
        p->oam[at - 1] = p->oam_latch;
        p->oam[at] = value;
    } else {
        p->oam_latch = value;
    }
    p->oam_address = (uint16_t)(at + 1);
}

static void scroll_write(hd_ppu *p, unsigned index, uint8_t value)
{
    ppu_scroll *s = &p->scroll[index >> 1];
    if (index & 1) {
        s->down = (uint16_t)((value << 8 | p->scroll_latch) & 0x3FF);
    } else {
        s->across = (uint16_t)((value << 8 | (p->scroll_latch & ~7) | (p->scroll_fine_latch & 7)) & 0x3FF);
        p->scroll_fine_latch = value;
    }
    p->scroll_latch = value;
}

static uint16_t word_7(hd_ppu *p, uint8_t value)
{
    uint16_t word = (uint16_t)(value << 8 | p->latch_7);
    p->latch_7 = value;
    return word;
}

void ppu_write(hd_ppu *p, uint16_t reg, uint8_t value)
{
    if (reg < 0x2100 || reg > 0x2133)
        return;
    REG(p, reg) = value;
    switch (reg) {
    case 0x2102: case 0x2103:
        p->oam_address = (uint16_t)((REG(p, 0x2102) | (REG(p, 0x2103) & 1) << 8) << 1);
        break;
    case 0x2104: oam_write(p, value); break;
    case 0x210D: case 0x210E:                      /* les deux registres du premier plan servent aussi au mode 7 */
        p->scroll_7[reg - 0x210D] = word_7(p, value);
        scroll_write(p, reg - 0x210Du, value);
        break;
    case 0x210F: case 0x2110: case 0x2111: case 0x2112: case 0x2113: case 0x2114:
        scroll_write(p, reg - 0x210Du, value);
        break;
    case 0x2116: p->vram_address = (uint16_t)((p->vram_address & 0xFF00) | value); break;
    case 0x2117: p->vram_address = (uint16_t)((p->vram_address & 0x00FF) | value << 8); break;
    case 0x2118: case 0x2119: vram_write(p, reg & 1, value); break;
    case 0x211B: case 0x211C: case 0x211D: case 0x211E: p->matrix[reg - 0x211B] = word_7(p, value); break;
    case 0x211F: case 0x2120: p->center[reg - 0x211F] = word_7(p, value); break;
    case 0x2121: p->cgram_address = (uint16_t)(value << 1); break;
    case 0x2122:
        if (p->cgram_address & 1) {
            p->cgram[p->cgram_address - 1] = p->cgram_latch;
            p->cgram[p->cgram_address] = value & 0x7F;
        } else {
            p->cgram_latch = value;
        }
        p->cgram_address = (p->cgram_address + 1) & 0x1FF;
        break;
    case 0x2132:                                   /* intensité, et composantes qui la reçoivent */
        for (unsigned i = 0; i < 3; i++) {
            if (value >> (5 + i) & 1)
                p->fixed_color = (uint16_t)((p->fixed_color & ~(31u << 5 * i)) | (value & 31u) << 5 * i);
        }
        break;
    default: break;
    }
}

/* --- HDMA : des registres changés à chaque fin de ligne, d'après une table */

typedef struct {
    uint32_t table, source;
    uint8_t lines;
    bool repeat, done;
} channel_state;

static uint8_t next_byte(uint32_t *address, ppu_read read, const void *context)
{
    uint8_t value = read(context, *address);
    *address = (*address & 0xFF0000) | ((*address + 1) & 0xFFFF);
    return value;
}

static void channel_step(hd_ppu *p, const ppu_channel *c, channel_state *s, ppu_read read, const void *context)
{
    static const uint8_t PATTERNS[8][4] = { { 0 }, { 0, 1 }, { 0, 0 }, { 0, 0, 1, 1 }, { 0, 1, 2, 3 }, { 0, 1, 0, 1 }, { 0, 0 }, { 0, 0, 1, 1 } };
    static const uint8_t COUNTS[8] = { 1, 2, 2, 4, 4, 4, 2, 4 };
    if (s->done)
        return;
    bool first = !s->lines;
    if (first) {
        uint8_t head = next_byte(&s->table, read, context);
        if (!head) {
            s->done = true;
            return;
        }
        s->lines = head & 0x7F ? head & 0x7F : 0x80;
        s->repeat = head > 0x80;
        if (c->control & 0x40) {
            s->source = next_byte(&s->table, read, context);
            s->source |= (uint32_t)next_byte(&s->table, read, context) << 8 | (uint32_t)c->data_bank << 16;
        }
    }
    if (first || s->repeat) {
        for (int i = 0; i < COUNTS[c->control & 7]; i++) {
            uint8_t value = next_byte(c->control & 0x40 ? &s->source : &s->table, read, context);
            ppu_write(p, (uint16_t)(0x2100 | (uint8_t)(c->target + PATTERNS[c->control & 7][i])), value);
        }
    }
    s->lines--;
}

/* --- Une ligne. Chaque plan écrit ses pixels là où rien de plus proche n'est déjà dessiné. */

typedef struct {
    uint16_t color[PPU_WIDTH];
    uint8_t depth[PPU_WIDTH], source[PPU_WIDTH];
    bool math[PPU_WIDTH];
} screen_line;

static const ppu_view CLASSIC_VIEW = { 0, PPU_WIDTH };

static uint16_t palette_color(const hd_ppu *p, unsigned index)
{
    return (uint16_t)(p->cgram[index * 2] | p->cgram[index * 2 + 1] << 8);
}

/* Les huit points d'une ligne de tuile, de gauche à droite. */
static bool tile_line(const hd_ppu *p, uint32_t tile, unsigned row, unsigned bits, uint8_t out[8])
{
    uint8_t planes[8];
    unsigned any = 0;
    for (unsigned k = 0; k < bits; k++)
        any |= planes[k] = p->vram[(tile + 16 * (k >> 1) + 2 * row + (k & 1)) & 0xFFFF];
    if (!any)
        return false;
    for (unsigned x = 0; x < 8; x++) {
        unsigned value = 0;
        for (unsigned k = 0; k < bits; k++)
            value |= (planes[k] >> (7 - x) & 1u) << k;
        out[x] = (uint8_t)value;
    }
    return true;
}

static uint16_t map_word(const hd_ppu *p, unsigned plane, unsigned column, unsigned row)
{
    unsigned screen = REG(p, 0x2106 + plane), wide = screen & 1, tall = screen >> 1 & 1;
    unsigned block = (column >> 5 & wide) + (row >> 5 & tall) * (wide ? 2 : 1);
    unsigned at = ((screen & 0xFC) << 9) + 0x800 * block + 2 * (32 * (row & 31) + (column & 31));
    return (uint16_t)(p->vram[at & 0xFFFF] | p->vram[(at + 1) & 0xFFFF] << 8);
}

unsigned ppu_mosaic(const hd_ppu *p, unsigned plane)
{
    return REG(p, 0x2106) >> (plane - 1) & 1 ? (REG(p, 0x2106) >> 4) + 1u : 1;
}

/* Mosaïque : chaque bloc prend le point de son coin. */
static void mosaic_apply(const hd_ppu *p, unsigned plane, ppu_view view, layer_line *l)
{
    unsigned size = ppu_mosaic(p, plane);
    int start = view.from % (int)size + (int)size;                     /* les carrés partent du bord de l'écran de la console */
    for (unsigned x = 0; size > 1 && x < view.width; x++) {
        unsigned back = ((unsigned)start + x) % size;
        l->index[x] = l->index[back < x ? x - back : 0];
        l->depth[x] = l->depth[back < x ? x - back : 0];
    }
}

static unsigned mosaic_line(const hd_ppu *p, unsigned plane, unsigned y)
{
    return y - (y - 1) % ppu_mosaic(p, plane);
}

/* Une case d'un plan : le défilement qui vaut pour elle, et son mot dans la carte. */
typedef struct {
    unsigned sx, sy, word;
} plane_cell;

static plane_cell cell_read(const hd_ppu *p, unsigned plane, int cell, unsigned y)
{
    plane_cell c = { p->scroll[plane - 1].across, p->scroll[plane - 1].down + y, 0 };
    if ((REG(p, 0x2105) & 7) == 2 && cell) {       /* le troisième plan donne un défilement par colonne */
        unsigned column = (p->scroll[2].across >> 3) + (unsigned)cell - 1;
        unsigned h = map_word(p, 3, column, p->scroll[2].down >> 3), v = map_word(p, 3, column, (p->scroll[2].down + 8u) >> 3);
        if (h >> (12 + plane) & 1)
            c.sx = h & 0x3F8;
        if (v >> (12 + plane) & 1)
            c.sy = v + y;
    }
    c.word = map_word(p, plane, (c.sx >> 3) + (unsigned)cell, c.sy >> 3);
    return c;
}

static int first_cell(ppu_view view, unsigned fine) { return (view.from + (int)fine + 8 * PPU_WIDE) / 8 - PPU_WIDE; }
static int cell_count(ppu_view view) { return ((int)view.width + 14) / 8; }

void ppu_background(const hd_ppu *p, unsigned plane, unsigned bits, unsigned y, const uint8_t depths[2], ppu_view view, layer_line *out)
{
    unsigned base = (REG(p, 0x210B + (plane - 1) / 2) >> 4 * ((plane - 1) & 1) & 15u) << 13, mode = REG(p, 0x2105) & 7;
    unsigned fine = p->scroll[plane - 1].across & 7;
    unsigned first = mode == 0 ? 32 * (plane - 1) : 0;
    y = mosaic_line(p, plane, y);
    memset(out->index, 0, sizeof out->index);
    for (int cell = first_cell(view, fine), end = cell + cell_count(view); cell < end; cell++) {
        plane_cell c = cell_read(p, plane, cell, y);
        unsigned word = c.word;
        uint8_t points[8];
        if (!tile_line(p, base + (word & 0x3FF) * 8 * bits, word & 0x8000 ? 7 - (c.sy & 7) : c.sy & 7, bits, points))
            continue;
        unsigned palette = bits == 8 ? 0 : first + ((word >> 10 & 7) << bits);
        for (unsigned k = 0; k < 8; k++) {
            unsigned x = (unsigned)(8 * cell + (int)k - (int)fine - view.from);
            uint8_t value = points[word & 0x4000 ? 7 - k : k];
            if (value && x < view.width) {
                out->index[x] = (uint8_t)(palette + value);
                out->depth[x] = depths[word >> 13 & 1];
            }
        }
    }
    mosaic_apply(p, plane, view, out);
}

void ppu_background_places(const hd_ppu *p, unsigned plane, unsigned y, const uint8_t depths[2], ppu_view view, ppu_places *out)
{
    unsigned fine = p->scroll[plane - 1].across & 7, screen = REG(p, 0x2106 + plane);
    unsigned wide = screen & 1 ? 511 : 255, tall = screen & 2 ? 511 : 255;
    for (int cell = first_cell(view, fine), end = cell + cell_count(view); cell < end; cell++) {
        plane_cell c = cell_read(p, plane, cell, y);
        for (unsigned k = 0; k < 8; k++) {
            unsigned x = (unsigned)(8 * cell + (int)k - (int)fine - view.from);
            if (x < view.width) {
                out->x[x] = (uint16_t)(((c.sx & ~7u) + 8 * (unsigned)cell + k) & wide);
                out->y[x] = (uint16_t)(c.sy & tall);
                out->depth[x] = depths[c.word >> 13 & 1];
            }
        }
    }
}

static int sign_extend(unsigned value, unsigned bits)
{
    value &= (1u << bits) - 1;
    return (int)value - (int)(value >> (bits - 1) << bits);
}

static int clip_7(int value)
{
    return value & 0x2000 ? value | ~0x3FF : value & 0x3FF;
}

/* Mode 7 : un plan tourné et agrandi par une matrice. */
ppu_trip ppu_trip_7(const hd_ppu *p, unsigned y)
{
    int a = (int16_t)p->matrix[0], b = (int16_t)p->matrix[1], c = (int16_t)p->matrix[2], d = (int16_t)p->matrix[3];
    int cx = sign_extend(p->center[0], 13), cy = sign_extend(p->center[1], 13);
    int h = clip_7(sign_extend(p->scroll_7[0], 13) - cx), v = clip_7(sign_extend(p->scroll_7[1], 13) - cy), line = (int)mosaic_line(p, 1, y);
    int px = (a * h & ~63) + (b * line & ~63) + (b * v & ~63) + cx * 256;
    int py = (c * h & ~63) + (d * line & ~63) + (d * v & ~63) + cy * 256;
    return (ppu_trip){ px, py, a, c };
}

uint8_t ppu_point_7(const hd_ppu *p, int x, int y)
{
    unsigned mx = (unsigned)(x >> 8) & 0x3FF, my = (unsigned)(y >> 8) & 0x3FF;
    unsigned tile = p->vram[2 * ((my >> 3) * 128 + (mx >> 3))];
    return p->vram[2 * (64 * tile + 8 * (my & 7) + (mx & 7)) + 1];
}

static void background_7(const hd_ppu *p, unsigned y, const uint8_t depths[2], layer_line *out)
{
    ppu_trip t = ppu_trip_7(p, y);
    for (unsigned x = 0; x < PPU_WIDTH; x++, t.x += t.step_x, t.y += t.step_y) {
        out->index[x] = ppu_point_7(p, t.x, t.y);
        out->depth[x] = depths[0];
    }
    mosaic_apply(p, 1, CLASSIC_VIEW, out);
}

/* Le sprite de plus petit numéro est devant. Au-delà de 32 sprites ou de 34 tuiles sur une ligne, le reste manque. */
void ppu_sprites(const hd_ppu *p, unsigned y, const uint8_t depths[4], const bool *skip, bool limited, ppu_view view, const ppu_sprite *more, unsigned count_more,
                 layer_line *out, uint8_t *owners)
{
    static const uint8_t SIZES[8][2][2] = {        /* largeur et hauteur en points, petits puis grands */
        { { 8, 8 }, { 16, 16 } }, { { 8, 8 }, { 32, 32 } }, { { 8, 8 }, { 64, 64 } }, { { 16, 16 }, { 32, 32 } },
        { { 16, 16 }, { 64, 64 } }, { { 32, 32 }, { 64, 64 } }, { { 16, 32 }, { 32, 64 } }, { { 16, 32 }, { 32, 32 } }
    };
    unsigned select = REG(p, 0x2101), base = (select & 7) << 14, second = ((select >> 3 & 3) + 1) << 13;
    struct { int x; unsigned row, number, flags, width, height, owner; } found[SPRITE_COUNT + PPU_MORE];
    int count = 0, most = limited ? SPRITES_PER_LINE : SPRITE_COUNT + PPU_MORE, end = view.from + (int)view.width;
    memset(out->index, 0, sizeof out->index);
    for (unsigned i = 0; i < SPRITE_COUNT + count_more && count < most; i++) {
        ppu_sprite s;
        if (i < SPRITE_COUNT) {
            if (skip && skip[i])
                continue;
            const uint8_t *o = &p->oam[4 * i];
            unsigned high = p->oam[0x200 + (i >> 2)] >> 2 * (i & 3) & 3u;
            s = (ppu_sprite){ o[0] - (high & 1 ? 256 : 0), o[1], o[2], o[3], (uint8_t)i, high >> 1 };
        } else {
            s = more[i - SPRITE_COUNT];
        }
        unsigned width = SIZES[select >> 5][s.large][0], height = SIZES[select >> 5][s.large][1], row = (y - 1 - s.y) & 0xFF;
        if (row >= height || s.x <= view.from - (int)width || (limited && s.x <= -(int)width))
            continue;
        found[count].x = s.x;
        found[count].row = s.flags & 0x80 ? height - 1 - row : row;
        found[count].number = s.number;
        found[count].flags = s.flags;
        found[count].owner = s.owner;
        found[count].width = width;
        found[count++].height = height;
    }
    int tiles = 0;
    while (count-- > 0) {                          /* les tuiles sont lues en partant du dernier sprite retenu */
        unsigned flags = found[count].flags, number = found[count].number, row = found[count].row, columns = found[count].width / 8;
        for (unsigned k = 0; k < columns; k++) {
            int x = found[count].x + 8 * (int)k;
            if (x <= view.from - 8 || x >= end)
                continue;
            if (++tiles > TILES_PER_LINE && limited)
                return;
            unsigned column = flags & 0x40 ? columns - 1 - k : k;
            unsigned tile = ((number + 16 * (row >> 3)) & 0xF0) | ((number + column) & 15);
            uint8_t points[8];
            if (!tile_line(p, base + 32 * tile + (flags & 1 ? second : 0), row & 7, 4, points))
                continue;
            for (int i = 0; i < 8; i++) {
                uint8_t value = points[flags & 0x40 ? 7 - i : i];
                int at = x + i - view.from;
                if (value && at >= 0 && at < (int)view.width) {
                    out->index[at] = (uint8_t)(128 | (flags >> 1 & 7) << 4 | value);
                    out->depth[at] = depths[flags >> 4 & 3];
                    if (owners)
                        owners[at] = (uint8_t)found[count].owner;
                }
            }
        }
    }
}

/* Intérieur de la fenêtre d'une source : plans 0 à 3, sprites 4, couleur 5. Rend faux si aucune fenêtre ne la concerne. */
static bool window(const hd_ppu *p, unsigned source, bool inside[PPU_WIDTH])
{
    unsigned select = REG(p, 0x2123 + source / 2) >> 4 * (source & 1) & 15u, logic = REG(p, 0x212A + source / 4) >> 2 * (source & 3) & 3u;
    bool first = select & 2, second = select & 8;
    memset(inside, 0, PPU_WIDTH * sizeof *inside);
    if (!first && !second)
        return false;
    for (unsigned x = 0; x < PPU_WIDTH; x++) {
        bool a = (x >= REG(p, 0x2126) && x <= REG(p, 0x2127)) != (select & 1);
        bool b = (x >= REG(p, 0x2128) && x <= REG(p, 0x2129)) != (select >> 2 & 1);
        if (first && second)
            inside[x] = logic == 0 ? a || b : logic == 1 ? a && b : logic == 2 ? a != b : a == b;
        else
            inside[x] = first ? a : b;
    }
    return true;
}

static void layer_merge(const hd_ppu *p, const layer_line *l, unsigned source, bool direct, screen_line *screens[2])
{
    unsigned bit = source == SPRITES ? 4 : source - 1;
    bool hidden[PPU_WIDTH], windowed = false;
    for (unsigned s = 0; s < 2; s++) {
        if (REG(p, 0x212C + s) >> bit & 1 && REG(p, 0x212E + s) >> bit & 1)
            windowed = true;
    }
    if (windowed)
        windowed = window(p, bit, hidden);
    for (unsigned s = 0; s < 2; s++) {
        screen_line *out = screens[s];
        if (!out || !(REG(p, 0x212C + s) >> bit & 1))
            continue;
        bool masked = windowed && REG(p, 0x212E + s) >> bit & 1, math = REG(p, 0x2131) >> bit & 1;
        for (unsigned x = 0; x < PPU_WIDTH; x++) {
            unsigned index = l->index[x];
            if (!index || l->depth[x] <= out->depth[x] || (masked && hidden[x]))
                continue;
            out->depth[x] = l->depth[x];
            out->source[x] = (uint8_t)source;
            /* Couleur directe : le point, sur huit bits, est lui-même la couleur. Les sprites des quatre premières palettes
             * échappent aux calculs. */
            out->color[x] = direct ? (uint16_t)((index & 7) << 2 | (index & 0x38) << 4 | (index & 0xC0) << 7) : palette_color(p, index);
            out->math[x] = math && (source != SPRITES || index >= 192);
        }
    }
}

static uint16_t blend(unsigned a, unsigned b, bool subtract, bool half)
{
    unsigned out = 0;
    for (unsigned shift = 0; shift < 15; shift += 5) {
        int value = (int)(a >> shift & 31) + (subtract ? -1 : 1) * (int)(b >> shift & 31);
        value = value < 0 ? 0 : half ? value >> 1 : value;
        out |= (unsigned)(value > 31 ? 31 : value) << shift;
    }
    return (uint16_t)out;
}

static bool in_region(unsigned when, bool inside)  /* 0 jamais, 1 hors de la fenêtre, 2 dedans, 3 partout */
{
    return when == 3 || (when == 2 && inside) || (when == 1 && !inside);
}

static void colors_finish(const hd_ppu *p, const screen_line *main, const screen_line *sub, uint16_t *out)
{
    unsigned control = REG(p, 0x2130), math = REG(p, 0x2131), brightness = REG(p, 0x2100) & 15;
    bool inside[PPU_WIDTH];
    window(p, 5, inside);
    for (unsigned x = 0; x < PPU_WIDTH; x++) {
        unsigned color = main->color[x];
        bool black = in_region(control >> 6, inside[x]);
        if (black)
            color = 0;
        if (main->math[x] && !in_region(control >> 4 & 3, inside[x])) {
            bool other = sub && sub->source[x] != BACKDROP; /* là où le second écran est vide, la couleur fixe, sans moitié */
            bool half = math & 0x40 && !black && (!sub || other);
            color = blend(color, other ? sub->color[x] : p->fixed_color, math & 0x80, half);
        }
        if (brightness < 15)
            color = (color & 31) * brightness / 15 | (color >> 5 & 31) * brightness / 15 << 5 | (color >> 10 & 31) * brightness / 15 << 10;
        out[x] = (uint16_t)color;
    }
}

static void screen_clear(screen_line *s, uint16_t color, bool math)
{
    memset(s->depth, 0, sizeof s->depth);
    for (unsigned x = 0; x < PPU_WIDTH; x++) {
        s->color[x] = color;
        s->source[x] = BACKDROP;
        s->math[x] = math;
    }
}

static const mode_layout MODES[8] = {
    [0] = { { 2, 2, 2, 2 }, { { 8, 11 }, { 7, 10 }, { 2, 5 }, { 1, 4 } }, { 3, 6, 9, 12 } },
    [1] = { { 4, 4, 2, 0 }, { { 6, 9 }, { 5, 8 }, { 1, 3 }, { 0, 0 } }, { 2, 4, 7, 10 } },
    [2] = { { 4, 4, 0, 0 }, { { 3, 7 }, { 1, 5 }, { 0, 0 }, { 0, 0 } }, { 2, 4, 6, 8 } },
    [3] = { { 8, 4, 0, 0 }, { { 3, 7 }, { 1, 5 }, { 0, 0 }, { 0, 0 } }, { 2, 4, 6, 8 } },
    [7] = { { 8, 0, 0, 0 }, { { 2, 2 }, { 0, 0 }, { 0, 0 }, { 0, 0 } }, { 1, 3, 4, 5 } }
};

mode_layout ppu_layout(const hd_ppu *p)
{
    unsigned mode = REG(p, 0x2105) & 7;
    mode_layout layout = MODES[mode];
    if (mode == 1 && REG(p, 0x2105) & 8)           /* troisième plan devant tout le reste */
        layout.planes[2][1] = 11;
    return layout;
}

static void line_draw(hd_ppu *p, unsigned y, void *picture)
{
    uint16_t *out = (uint16_t *)picture + (y - 1) * PPU_WIDTH;
    unsigned mode = REG(p, 0x2105) & 7;
    if (ppu_is_off(p)) {
        memset(out, 0, PPU_WIDTH * sizeof *out);
        return;
    }
    p->unsupported |= (mode >= 4 && mode <= 6 ? PPU_NO_MODE : 0u) | (REG(p, 0x2105) & 0xF0 ? PPU_NO_BIG_TILES : 0u)
                    | (REG(p, 0x2133) ? PPU_NO_SETINI : 0u) | (mode == 7 && REG(p, 0x211A) ? PPU_NO_MODE_7_OPTION : 0u)
                    | (REG(p, 0x2103) & 0x80 ? PPU_NO_SPRITE_ROTATION : 0u);
    mode_layout layout = ppu_layout(p);
    screen_line main, sub, *screens[2] = { &main, REG(p, 0x2130) & 2 ? &sub : NULL };
    screen_clear(&main, palette_color(p, 0), REG(p, 0x2131) >> 5 & 1);
    if (screens[1])
        screen_clear(&sub, p->fixed_color, false);
    unsigned wanted = REG(p, 0x212C) | (screens[1] ? REG(p, 0x212D) : 0u);
    layer_line layer;
    for (unsigned plane = 1; plane <= 4; plane++) {
        unsigned bits = layout.bits[plane - 1];
        if (!bits || !(wanted >> (plane - 1) & 1))
            continue;
        if (mode == 7)
            background_7(p, y, layout.planes[0], &layer);
        else
            ppu_background(p, plane, bits, y, layout.planes[plane - 1], CLASSIC_VIEW, &layer);
        layer_merge(p, &layer, plane, bits == 8 && REG(p, 0x2130) & 1, screens);
    }
    if (wanted & 0x10) {
        ppu_sprites(p, y, layout.sprites, NULL, true, CLASSIC_VIEW, NULL, 0, &layer, NULL);
        layer_merge(p, &layer, SPRITES, false, screens);
    }
    colors_finish(p, &main, screens[1], out);
}

void ppu_walk(hd_ppu *p, const ppu_channel channels[PPU_CHANNELS], uint8_t enabled, ppu_read read, const void *context, ppu_line *line, void *owner)
{
    channel_state states[PPU_CHANNELS] = { { 0 } };
    for (unsigned i = 0; i < PPU_CHANNELS; i++)
        states[i].table = (uint32_t)channels[i].bank << 16 | channels[i].table;
    p->unsupported = 0;
    for (unsigned y = 1; y <= PPU_HEIGHT; y++) {   /* la ligne 0 n'est pas montrée : ses transferts servent à la première */
        for (unsigned i = 0; i < PPU_CHANNELS; i++) {
            if (enabled >> i & 1)
                channel_step(p, &channels[i], &states[i], read, context);
        }
        line(p, y, owner);
    }
}

void ppu_draw(hd_ppu *p, const ppu_channel channels[PPU_CHANNELS], uint8_t enabled, ppu_read read, const void *context,
              uint16_t *picture)
{
    ppu_walk(p, channels, enabled, read, context, line_draw, picture);
}
