/* Préparation d'un combat : combattants, décor de départ, musique. */
#ifndef HD_FIGHT_START_H
#define HD_FIGHT_START_H

#include "machine.h"

void fight_start(hd_machine *m);
void circuit_start(hd_machine *m);
void fighter_init(hd_machine *m, uint16_t fighter, uint8_t character);
void fighter_stats_init(hd_machine *m, uint16_t fighter);
void fighters_palettes_load(hd_machine *m);
void shared_palette_load(hd_machine *m, uint16_t number);
void objects_clear(hd_machine *m);
void inputs_clear(hd_machine *m);

#endif
