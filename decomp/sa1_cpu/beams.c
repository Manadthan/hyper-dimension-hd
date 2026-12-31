#include "beams.h"
#include "arithmetic.h"
#include "game.h"
#include "stage_change.h"

enum {
    FIRST_LINE = 0x1E, LAST_LINE = 0xDF,       /* lignes de l'écran couvertes par les tables */
    LINES = 0xC0,                              /* lignes tracées au plus */
    SHAPE = 0x6A9C,                            /* forme calculée avant d'être placée : un mot par ligne, bord gauche puis droit */
    WINDOW_1 = 0x6796, WINDOW_2 = 0x6798,      /* tables des fenêtres : 4 octets par ligne, deux par rayon */
    SPLIT = 0x180,                             /* au-delà, la seconde moitié des tables, décalée d'un octet */
    DISC = 0x2AA70C                            /* 255 × racine(1 − (i / 128)²), i de 0 à 128 */
};
enum { BM_KIND = 0, BM_CLOSING = 1, BM_RATIO = 0x0C };
enum { FLARE = 1, DISC_FULL = 2, FLARE_BACK = 3, BAND = 4, DISC_SPLIT = 5, CONE = 6 };

static void window_set(hd_machine *m, uint16_t beam, uint16_t line, uint16_t edges)
{
    hd_w16(m, (beam == I_BEAM_1 ? WINDOW_1 : WINDOW_2) + (uint32_t)line + (line >= SPLIT), edges);
}

static uint16_t clamp(uint16_t x)
{
    return x & 0x8000 ? 0 : x < 0xFF ? x : 0xFF;
}

static uint16_t on_screen_x(const hd_machine *m, uint32_t at) { return (uint16_t)(hd_r16(m, at) - hd_r16(m, I_CAMERA_X_INT)); }
static uint16_t on_screen_y(const hd_machine *m, uint32_t at) { return (uint16_t)(hd_r16(m, at) - hd_r16(m, I_CAMERA_Y_INT)); }

/* Un rayon qui se ferme perd `step` d'épaisseur ; vrai s'il a disparu. Chaque sorte a sa fin : épaisseur nulle, négative ou l'une
 * des deux. */
enum { AT_ZERO = 1, BELOW = 2 };
static bool closed(hd_machine *m, uint16_t beam, int step, int when)
{
    if (!hd_r8(m, beam + BM_CLOSING + 0u))
        return false;
    hd_add16(m, beam + BM_SIZE + 0u, -step);
    int size = hd_rs16(m, beam + BM_SIZE + 0u);
    if (!(size == 0 && when & AT_ZERO) && !(size < 0 && when & BELOW))
        return false;
    hd_w16(m, beam, 0);
    hd_w16(m, beam + BM_CLOSING + 0u, 0);
    hd_w16(m, beam + BM_SIZE + 0u, 0);
    return true;
}

/* Première ligne de la forme et des tables pour une forme dont le haut est en `top`. Le haut coupé par l'écran est passé. */
typedef struct { uint16_t shape, line, last; } placing;
static placing place(uint16_t top, uint16_t height)
{
    uint16_t first = (uint16_t)(top - FIRST_LINE), last = (uint16_t)(height - 1);
    if (first & 0x8000) {
        uint16_t above = (uint16_t)-first;
        return (placing){ (uint16_t)(above * 2), 0, (uint16_t)(last - above) };
    }
    return (placing){ 0, (uint16_t)(first * 4), last < LINES ? last : LINES - 1 };
}

static void shape_place(hd_machine *m, uint16_t beam, placing at)
{
    do {
        window_set(m, beam, at.line, hd_r16(m, SHAPE + (uint32_t)at.shape));
        at.shape = (uint16_t)(at.shape + 2);
        at.line = (uint16_t)(at.line + 4);
    } while (!(--at.last & 0x8000));
}

/* Une forme symétrique, écrite par ses deux bouts à la fois. */
typedef struct { uint16_t top, bottom; } mirror;
static mirror mirror_start(uint16_t half) { return (mirror){ 0, (uint16_t)((half & 0x7F) * 4 - 2) }; }
static void mirror_write(hd_machine *m, mirror *at, uint16_t edges)
{
    hd_w16(m, SHAPE + (uint32_t)at->top, edges);
    hd_w16(m, SHAPE + (uint32_t)at->bottom, edges);
    at->top = (uint16_t)(at->top + 2);
    at->bottom = (uint16_t)(at->bottom - 2);
}

/* $2A:A3EF — SA-1. Rayon des sortes 1 et 3 : une bande dont un bout s'évase. Sa demi-hauteur est l'épaisseur multipliée par le
 * rapport ; ce qui dépasse de l'épaisseur est taillé en biais, du côté où regarde le combattant (sorte 1) ou de l'autre (3).
 *
 * Défaut de l'original : si le haut sort de l'écran, le branchement de $2A:A539 repart dans la boucle ($2A:A4D4) au lieu de
 * placer la forme ($2A:A54F), et le SA-1 n'en sort plus. Aucun combat rejoué n'y passe ; ici, la forme est placée. */
void sa1_beam_flare(hd_machine *m, uint16_t beam)
{
    if (closed(m, beam, 1, AT_ZERO))
        return;
    uint16_t size = hd_r16(m, beam + BM_SIZE + 0u), half = sa1_scale(size, hd_r16(m, beam + BM_RATIO + 0u));
    if (half == 0)
        half = 1;
    uint16_t taper = (uint16_t)(half - size);
    uint16_t fighter = beam == I_BEAM_1 ? PLAYER_1 : PLAYER_2;
    bool turned = hd_r8(m, fighter + FT_FACING + 0u) & 0x40, from_left = turned == (hd_r8(m, beam) != FLARE);
    uint16_t left = on_screen_x(m, beam + BM_X + 0u), right = on_screen_x(m, beam + BM_X2 + 0u);
    uint16_t slope = taper ? sa1_quotient((uint16_t)(right - left), taper) : 0;
    mirror at = mirror_start(half);
    for (uint16_t n = half; n; n--) {
        uint16_t cut = (uint16_t)((uint32_t)slope * taper);
        uint16_t from = clamp((uint16_t)(from_left ? left + cut : left)), to = clamp((uint16_t)(from_left ? right : right - cut));
        mirror_write(m, &at, (uint16_t)(from | to << 8));
        if (taper)
            taper--;
    }
    shape_place(m, beam, place((uint16_t)(on_screen_y(m, beam + BM_Y + 0u) - half), (uint16_t)(half * 2)));
}

/* $2A:A58F — SA-1. Rayon des sortes 2 et 5 : un disque, ou un disque coupé en deux dont la seconde moitié saute trois lignes sur
 * quatre. L'épaisseur est son rayon, de 1 à 127. */
void sa1_beam_disc(hd_machine *m, uint16_t beam)
{
    if (closed(m, beam, 2, AT_ZERO | BELOW))
        return;
    uint16_t x = on_screen_x(m, beam + BM_X + 0u), radius = hd_r16(m, beam + BM_SIZE + 0u);
    mirror at = mirror_start(radius);
    for (uint16_t n = radius; n; n--) {
        uint32_t place_in_table = sa1_quotient((uint16_t)(n << 8), radius & 0xFF) >> 1;
        uint16_t half = (uint16_t)(hd_r8(m, DISC + place_in_table) * (radius & 0xFF)) >> 8;
        uint16_t from = clamp((uint16_t)(x - half)), to = clamp((uint16_t)(x + half));
        mirror_write(m, &at, (uint16_t)(from == to ? 0x00FF : from | to << 8)); /* $00FF : rien sur cette ligne */
    }
    placing to = place((uint16_t)(on_screen_y(m, beam + BM_Y + 0u) - radius), (uint16_t)(radius * 2));
    if (hd_r8(m, beam) != DISC_SPLIT) {
        shape_place(m, beam, to);
        return;
    }
    uint16_t until_split = to.last >> 1;
    do {
        window_set(m, beam, to.line, hd_r16(m, SHAPE + (uint32_t)to.shape));
        to.shape = (uint16_t)(to.shape + 2);
        to.line = (uint16_t)(to.line + 4);
        if (until_split == 0 || --until_split == 0) {
            to.shape = (uint16_t)(to.shape + 6);
            to.last = (uint16_t)(to.last - 3);
        }
    } while (!(--to.last & 0x8000));
}

/* Une ligne ramenée dans les tables, comme décalage. */
static uint16_t line_offset(uint16_t y)
{
    if ((y & 0x8000) || y < FIRST_LINE)
        y = FIRST_LINE;
    return (uint16_t)(((y > LAST_LINE ? LAST_LINE : y) - FIRST_LINE) * 4);
}

/* $2A:A78D — SA-1. Rayon de la sorte 4 : une bande droite, de part et d'autre d'une ligne. */
void sa1_beam_band(hd_machine *m, uint16_t beam)
{
    if (closed(m, beam, 1, BELOW))
        return;
    uint16_t size = hd_r16(m, beam + BM_SIZE + 0u), y = on_screen_y(m, beam + BM_Y + 0u);
    uint16_t edges = (uint16_t)(clamp(on_screen_x(m, beam + BM_X + 0u)) | clamp(on_screen_x(m, beam + BM_X2 + 0u)) << 8);
    uint16_t line = line_offset((uint16_t)(y - size)), end = line_offset((uint16_t)(y + size));
    do {
        window_set(m, beam, line, edges);
        line = (uint16_t)(line + 4);
    } while (line < end);
}

/* Un bord oblique : de `from` à `to` en `height` lignes. */
typedef struct { uint16_t from, slope; bool back; } edge;
static edge edge_between(uint16_t from, uint16_t to, uint16_t height)
{
    uint16_t distance = (uint16_t)(from - to);
    bool back = !(distance & 0x8000);
    if (!back)
        distance = (uint16_t)-distance;
    distance = distance < 0x100 ? distance : 0xFF;
    return (edge){ from, (uint16_t)(height ? sa1_quotient((uint16_t)(distance << 4), height) << 4 : 0), back };
}

static uint16_t edge_at(edge side, uint16_t line)
{
    uint16_t moved = sa1_scale(line, side.slope);
    return clamp((uint16_t)(side.back ? side.from - moved : side.from + moved));
}

/* $2A:A859 — SA-1. Rayon de la sorte 6 : un trapèze entre deux hauteurs ; en haut l'épaisseur, en bas l'épaisseur multipliée par
 * le rapport.
 *
 * Même défaut que $2A:A3EF quand le haut sort de l'écran ($2A:A9D1 repart en $2A:A963) : l'original ne s'arrête plus. */
void sa1_beam_cone(hd_machine *m, uint16_t beam)
{
    if (closed(m, beam, 1, AT_ZERO))
        return;
    uint16_t top = on_screen_y(m, beam + BM_Y + 0u), height = (uint16_t)(on_screen_y(m, beam + BM_Y2 + 0u) - top);
    uint16_t size = hd_r16(m, beam + BM_SIZE + 0u), wide = sa1_scale(size, hd_r16(m, beam + BM_RATIO + 0u));
    uint16_t x = on_screen_x(m, beam + BM_X + 0u), x2 = on_screen_x(m, beam + BM_X2 + 0u);
    edge left = edge_between((uint16_t)(x - size), (uint16_t)(x2 - wide), height);
    edge right = edge_between((uint16_t)(x + size), (uint16_t)(x2 + wide), height);
    uint16_t line = 0;
    do
        hd_w16(m, SHAPE + line * 2u, edge_at(left, line) | edge_at(right, line) << 8);
    while (++line < height);
    shape_place(m, beam, place(top, height));
}

/* $2A:A36D — SA-1. Vide les fenêtres, puis trace le rayon de chaque combattant. */
void sa1_beam_windows(hd_machine *m)
{
    static void (*const DRAW[])(hd_machine *, uint16_t) = {
        [FLARE] = sa1_beam_flare, [DISC_FULL] = sa1_beam_disc, [FLARE_BACK] = sa1_beam_flare,
        [BAND] = sa1_beam_band, [DISC_SPLIT] = sa1_beam_disc, [CONE] = sa1_beam_cone
    };
    beam_windows_clear(m);
    for (uint16_t beam = I_BEAM_1; beam <= I_BEAM_2; beam = (uint16_t)(beam + (I_BEAM_2 - I_BEAM_1))) {
        int kind = hd_r8(m, beam);
        if (kind >= FLARE && kind <= CONE)
            DRAW[kind](m, beam);
    }
}

/* $00:8EF4 — SA-1, commande 14. */
void sa1_command_14_beams(hd_machine *m) { sa1_beam_windows(m); }
