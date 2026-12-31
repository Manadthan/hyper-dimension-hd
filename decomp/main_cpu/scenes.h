/* États à deux, communs aux personnages : prises, choc d'ouverture, duel de rayons, fin du round. */
#ifndef HD_SCENES_H
#define HD_SCENES_H

#include "machine.h"

void ko_fade(hd_machine *m, uint16_t fighter);

void state_beam_follow(hd_machine *m, uint16_t fighter);
void state_released(hd_machine *m, uint16_t fighter);
void state_dive(hd_machine *m, uint16_t fighter);
void state_dive_end(hd_machine *m, uint16_t fighter);
void state_carried(hd_machine *m, uint16_t fighter, uint16_t left_in_y);
void state_shaken(hd_machine *m, uint16_t fighter);
void state_absorbed(hd_machine *m, uint16_t fighter);

void state_duel_attacker(hd_machine *m, uint16_t fighter);
void state_duel_defender(hd_machine *m, uint16_t fighter);
void state_duel_move_up(hd_machine *m, uint16_t fighter);
void state_duel_move_down(hd_machine *m, uint16_t fighter);
void state_duel_deflect(hd_machine *m, uint16_t fighter);
void state_duel_struck(hd_machine *m, uint16_t fighter);
void state_duel_blasted(hd_machine *m, uint16_t fighter);
void state_duel_dodge(hd_machine *m, uint16_t fighter);
void state_duel_start(hd_machine *m, uint16_t fighter);
void state_duel_over(hd_machine *m, uint16_t fighter);
void state_duel_approach(hd_machine *m, uint16_t fighter);

void state_clash(hd_machine *m, uint16_t fighter);
void state_reload(hd_machine *m, uint16_t fighter);
void state_round_over(hd_machine *m, uint16_t fighter);
void state_victory(hd_machine *m, uint16_t fighter);

#endif
