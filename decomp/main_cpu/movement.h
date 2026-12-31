/* Déplacement des combattants et de la caméra. `fighter` vaut PLAYER_1 ou PLAYER_2. */
#ifndef HD_MOVEMENT_H
#define HD_MOVEMENT_H

#include "machine.h"

void fighter_hover(hd_machine *m, uint16_t fighter);
void fighter_hover_step(hd_machine *m, uint16_t fighter);
void fighter_hover_slow(hd_machine *m, uint16_t fighter);
void fighters_move(hd_machine *m);
void fighters_move_x(hd_machine *m);
void fighters_move_y(hd_machine *m);
void fighters_fly_y(hd_machine *m);
void fighter_move_y(hd_machine *m, uint16_t fighter);
bool fighter_landed(hd_machine *m, uint16_t fighter);
bool fighter_landed_in_flight(hd_machine *m, uint16_t fighter);
bool state_ignores_wall(const hd_machine *m, uint16_t fighter);
int fighters_distance(const hd_machine *m, uint16_t fighter);

#endif
