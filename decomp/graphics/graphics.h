/* Tuiles des combattants : décompressées par le SA-1, puis envoyées à la VRAM pendant l'interruption d'affichage. */
#ifndef HD_GRAPHICS_H
#define HD_GRAPHICS_H

#include "machine.h"

void fighter_graphics_load(hd_machine *m, uint16_t fighter);
void fighter_graphics_update(hd_machine *m, uint16_t fighter);

#endif
