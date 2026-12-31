/* Décors : choix, chargement, animation des palettes. */
#ifndef HD_STAGE_H
#define HD_STAGE_H

#include "machine.h"

void stage_set(hd_machine *m, uint8_t stage);
uint32_t stage_entry(hd_machine *m);
void stage_load(hd_machine *m);
void stage_animate(hd_machine *m);

/* Décors 6 à 8, en mode 7 : passage des tuiles et de la carte à la disposition que ce mode demande. */
void floor_tiles_unpack(hd_machine *m);
void floor_map_unpack(hd_machine *m, uint16_t from, uint16_t to);
void floor_interleave(hd_machine *m);

#endif
