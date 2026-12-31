/* Palettes des menus et des scènes : fondus au noir, et suites de couleurs qui tournent toutes seules. */
#ifndef HD_PALETTES_H
#define HD_PALETTES_H

#include "machine.h"

/* Bornes en octets dans la palette. Les deux fondus travaillent sur une copie, prise par palettes_keep, et rendent vrai une fois
 * finis ; leur niveau, de 0 à 15, est en G_FADE_STEP. */
void palettes_keep(hd_machine *m, uint16_t from, uint16_t to);
void palettes_scale(hd_machine *m, uint16_t from, uint16_t to, uint8_t level);
bool palettes_fade_in(hd_machine *m, uint16_t from, uint16_t to);
bool palettes_fade_out(hd_machine *m, uint16_t from, uint16_t to);

/* Deux suites de couleurs, décrites par une table en ROM. */
enum { SCRIPT_ON = 0x80, SCRIPT_BACK = 0x40, SCRIPT_LOOP = 0x20 };
void palette_script_start(hd_machine *m, unsigned which, uint8_t flags, uint32_t table);
void palette_scripts_step(hd_machine *m);

#endif
