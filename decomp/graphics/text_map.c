#include "text_map.h"
#include "game.h"

/* $00:B341 — S-CPU. Efface par huit octets, au moins une fois. */
void map_clear(hd_machine *m, uint16_t from, uint16_t to)
{
    uint32_t at = from;
    do {
        for (int i = 0; i < 4; i++, at += 2)
            hd_w16(m, TEXT_MAP + at, 0);
    } while (at < to);
}

/* Un caractère de 16 × 16 points : quatre tuiles qui se suivent, et 16 plus loin pour la seconde rangée. */
static void square(hd_machine *m, uint32_t at, uint16_t tile, unsigned flip)
{
    static const uint8_t PLACES[4] = { 0, 2, MAP_ROW, MAP_ROW + 2 };
    for (unsigned i = 0; i < 4; i++)
        hd_w16(m, at + PLACES[i ^ flip], tile + (int)((i & 1) + (i >> 1) * 16));
}

/* $00:B3D8 — S-CPU. Bits 14 et 15 : retourné ; les attributs communs s'ajoutent. */
void tile16_write(hd_machine *m, uint16_t at, uint16_t tile)
{
    tile ^= hd_r16(m, G_TEXT_FLIP);
    square(m, TEXT_MAP + (uint32_t)at, tile | hd_r16(m, G_TEXT_COLOR), tile >> 14 & 3);
}

/* $02:B8C1 — S-CPU. Sans les attributs communs. */
void tile16_place(hd_machine *m, uint16_t at, uint16_t tile) { square(m, TEXT_MAP + (uint32_t)at, tile, 0); }

/* $00:B367 — S-CPU. Suite de caractères : $FFF0 passe à la ligne, $FFF1 avance d'une demi-case, $FFF2 descend d'une demi-ligne, le
 * reste au-delà de $FFF0 termine. */
void text_draw(hd_machine *m, uint32_t text, uint16_t at)
{
    uint16_t start = at;
    for (;; text += 2) {
        uint16_t code = hd_r16(m, text);
        if (code < 0xFFF0) {
            tile16_write(m, at, code);
            at = (uint16_t)(at + 4);
        } else if (code == 0xFFF1) {
            at = (uint16_t)(at + 2);
        } else if (code == 0xFFF0 || code == 0xFFF2) {
            start = at = (uint16_t)(start + (code == 0xFFF0 ? 2 * MAP_ROW : MAP_ROW));
        } else {
            return;
        }
    }
}

/* $00:B3B1 — S-CPU. Une seule ligne. */
void text_draw_line(hd_machine *m, uint32_t text, uint16_t at)
{
    for (;; text += 2) {
        uint16_t code = hd_r16(m, text);
        if (code < 0xFFF0) {
            tile16_write(m, at, code);
            at = (uint16_t)(at + 4);
        } else if (code == 0xFFF1) {
            at = (uint16_t)(at + 2);
        } else {
            return;
        }
    }
}

/* $02:886F et, pour TEXT_LIT, $02:8898 — S-CPU. Palette d'une ligne de texte, donc de deux rangées de tuiles. */
void line_color(hd_machine *m, uint8_t line, uint16_t color)
{
    uint32_t at = LINE_MAP + (line & 0x3Fu) * MAP_ROW;
    for (uint32_t i = 0; i < 2 * MAP_ROW; i += 2)
        hd_w16(m, at + i, (hd_r16(m, at + i) & 0xE3FF) | color);
}

/* $00:9A3C (de 0 à 255) et $00:9A4F — S-CPU. Chiffres d'un nombre en $10-$14, unités d'abord. */
void decimal_split(hd_machine *m, uint16_t value)
{
    for (uint32_t i = 0; i < 5; i++, value /= 10)
        hd_w8(m, G_DIGITS + i, value % 10);
}

/* $02:B657 — S-CPU. Les `count` derniers chiffres, de 0 à 5, dans la carte $7E:7000. */
void digits_draw(hd_machine *m, uint16_t at, unsigned count)
{
    if (count > 5)
        return;
    while (count-- > 0) {
        uint32_t digit = hd_r8(m, G_DIGITS + count) & 15u;
        square(m, LINE_MAP + (uint32_t)at, hd_r16(m, 0x02B9C9 + digit * 2) | hd_r16(m, G_TEXT_COLOR), 0);
        at = (uint16_t)(at + 4);
    }
}

void number_draw(hd_machine *m, uint16_t at, uint16_t value, unsigned count)
{
    decimal_split(m, value);
    digits_draw(m, at, count);
}

/* --- Rectangles de carte. Leur taille passe par des variables : l'original les garde d'un appel à l'autre. */

enum { BLOCK_ATTRIBUTES = 0x1AD9, BLOCK_COLUMNS = 0x1ADB, BLOCK_ROWS = 0x1ADD, BLOCK_SKIP = 0x1AE1 }; /* tailles moins un */

void map_block_size(hd_machine *m, uint16_t columns, uint16_t rows, uint16_t skip)
{
    hd_w16(m, BLOCK_COLUMNS, columns - 1);
    hd_w16(m, BLOCK_ROWS, rows - 1);
    hd_w16(m, BLOCK_SKIP, skip);
}

/* $02:B12A — S-CPU. De la banque $7F à la banque $7E. Les cases vides restent sans attributs. */
void map_block_copy(hd_machine *m, uint16_t from, uint16_t to)
{
    uint16_t attributes = hd_r16(m, BLOCK_ATTRIBUTES), skip = hd_r16(m, BLOCK_SKIP);
    for (int row = hd_r16(m, BLOCK_ROWS); row >= 0; row--) {
        for (int column = hd_r16(m, BLOCK_COLUMNS); column >= 0; column--) {
            uint16_t tile = hd_r16(m, 0x7F0000 | (uint32_t)from);
            hd_w16(m, 0x7E0000 | (uint32_t)to, tile ? tile | attributes : 0);
            from = (uint16_t)(from + 2);
            to = (uint16_t)(to + 2);
        }
        from = (uint16_t)(from + skip);
        to = (uint16_t)(to + skip);
    }
}

void map_block_place(hd_machine *m, uint16_t attributes, uint16_t from, uint16_t to, uint16_t columns, uint16_t rows, uint16_t skip)
{
    hd_w16(m, BLOCK_ATTRIBUTES, attributes);
    map_block_size(m, columns, rows, skip);
    map_block_copy(m, from, to);
}

void map_block_draw(hd_machine *m, uint16_t from, uint16_t to, uint16_t columns, uint16_t rows, uint16_t skip)
{
    map_block_place(m, 0, from, to, columns, rows, skip);
}

/* $02:B38B (retranche) et $02:B3B4 (ajoute) — S-CPU. Change la palette d'un rectangle de la banque $7E. */
void map_block_add(hd_machine *m, uint16_t at, int amount)
{
    uint16_t skip = hd_r16(m, BLOCK_SKIP);
    for (int row = hd_r16(m, BLOCK_ROWS); row >= 0; row--) {
        for (int column = hd_r16(m, BLOCK_COLUMNS); column >= 0; column--) {
            hd_add16(m, 0x7E0000 | (uint32_t)at, amount);
            at = (uint16_t)(at + 2);
        }
        at = (uint16_t)(at + skip);
    }
}
