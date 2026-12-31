/* États des combattants. Chaque personnage a sa table (« $0F:8061 »), 3 octets par état. */
#ifndef HD_STATES_H
#define HD_STATES_H

#include "machine.h"

void fighter_run_state(hd_machine *m, uint16_t fighter, uint16_t left_in_y);

bool state_try_attack(hd_machine *m, uint16_t fighter);
void state_rest(hd_machine *m, uint16_t fighter);
void state_land(hd_machine *m, uint16_t fighter);

void state_standing(hd_machine *m, uint16_t fighter);
void state_walking(hd_machine *m, uint16_t fighter);
void state_crouching(hd_machine *m, uint16_t fighter);
void state_rising(hd_machine *m, uint16_t fighter);
void state_jumping(hd_machine *m, uint16_t fighter);
void fighter_palette_cycle(hd_machine *m, uint16_t fighter);

#endif
