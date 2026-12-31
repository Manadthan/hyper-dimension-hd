/* Textes et cadres des menus, composés dans des copies de cartes en WRAM puis envoyés à la mémoire vidéo. `at` : octet dans la
 * carte $7E:6000 ; celle de $7E:7000 la suit. */
#ifndef HD_TEXT_MAP_H
#define HD_TEXT_MAP_H

#include "machine.h"

enum { TEXT_MAP = 0x7E6000, LINE_MAP = 0x7E7000, MAP_ROW = 0x40 };
enum { TEXT_LIT = 0x0000, TEXT_DIM = 0x0400 };     /* palettes des lignes de menu */

void map_clear(hd_machine *m, uint16_t from, uint16_t to);
void text_draw(hd_machine *m, uint32_t text, uint16_t at);
void text_draw_line(hd_machine *m, uint32_t text, uint16_t at);
void tile16_write(hd_machine *m, uint16_t at, uint16_t tile);
void tile16_place(hd_machine *m, uint16_t at, uint16_t tile);

void line_color(hd_machine *m, uint8_t line, uint16_t color);
void decimal_split(hd_machine *m, uint16_t value);
enum { TILE_PLAYER_1 = 0x02C2, TILE_PLAYER_2 = 0x02C4, TILE_COMPUTER = 0x02E8 }; /* « 1 », « 2 » et « C » */
void digits_draw(hd_machine *m, uint16_t at, unsigned count);
void number_draw(hd_machine *m, uint16_t at, uint16_t value, unsigned count);

/* Rectangles : `skip` octets séparent la fin d'une rangée du début de la suivante. */
void map_block_size(hd_machine *m, uint16_t columns, uint16_t rows, uint16_t skip);
void map_block_place(hd_machine *m, uint16_t attributes, uint16_t from, uint16_t to, uint16_t columns, uint16_t rows, uint16_t skip);
void map_block_draw(hd_machine *m, uint16_t from, uint16_t to, uint16_t columns, uint16_t rows, uint16_t skip);
void map_block_copy(hd_machine *m, uint16_t from, uint16_t to);
void map_block_add(hd_machine *m, uint16_t at, int amount);

#endif
