/* Tuiles des combattants : décompressées par le SA-1, puis envoyées à la VRAM pendant l'interruption d'affichage. */
#ifndef HD_GRAPHICS_H
#define HD_GRAPHICS_H

#include "machine.h"

void fighter_graphics_load(hd_machine *m, uint16_t fighter);
void fighter_graphics_update(hd_machine *m, uint16_t fighter);
void fighter_extra_graphics_load(hd_machine *m, uint16_t fighter, uint16_t number, uint16_t to);
void fighter_extra_palette_load(hd_machine *m, uint16_t fighter, uint16_t number);
void fighter_extra_restore(hd_machine *m, uint16_t fighter);
void fighter_palette_flash(hd_machine *m, uint16_t fighter, uint16_t color, uint16_t at);

#endif
