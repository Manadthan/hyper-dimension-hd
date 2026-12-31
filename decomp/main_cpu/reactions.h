/* États communs aux dix personnages : garde, saut, coups reçus, chutes, étourdissement, charge du ki. */
#ifndef HD_REACTIONS_H
#define HD_REACTIONS_H

#include "machine.h"

void fighter_turn_around(hd_machine *m, uint16_t fighter);
void fighter_turn_if_behind(hd_machine *m, uint16_t fighter);
void fighter_advance(hd_machine *m, uint16_t fighter);
void fighter_palette_restore(hd_machine *m, uint16_t fighter);
void fighter_down(hd_machine *m, uint16_t fighter);
void fighter_bounce(hd_machine *m, uint16_t fighter);
void fighter_friction(hd_machine *m, uint16_t fighter);
void state_rest_crouched(hd_machine *m, uint16_t fighter);

void fighter_charge(hd_machine *m, uint16_t fighter);
void fighter_charge_palette(hd_machine *m, uint16_t fighter);

void state_idle(hd_machine *m, uint16_t fighter);
void state_guarding(hd_machine *m, uint16_t fighter);
void state_guarding_crouched(hd_machine *m, uint16_t fighter);
void state_guard_start(hd_machine *m, uint16_t fighter);
void state_guard_crouched_start(hd_machine *m, uint16_t fighter);
void state_jump_start(hd_machine *m, uint16_t fighter);
void state_jump_begin(hd_machine *m, uint16_t fighter);
void state_hit(hd_machine *m, uint16_t fighter);
void state_hit_crouched(hd_machine *m, uint16_t fighter);
void state_hit_flying(hd_machine *m, uint16_t fighter);
void state_knocked_back(hd_machine *m, uint16_t fighter);
void state_knocked_back_6(hd_machine *m, uint16_t fighter);
void state_falling(hd_machine *m, uint16_t fighter);
void state_thrown(hd_machine *m, uint16_t fighter);
void state_thrown_spinning(hd_machine *m, uint16_t fighter);
void state_knocked_down(hd_machine *m, uint16_t fighter);
void state_knocked_down_6(hd_machine *m, uint16_t fighter);
void state_getting_up(hd_machine *m, uint16_t fighter);
void state_blinking(hd_machine *m, uint16_t fighter);
void state_landing(hd_machine *m, uint16_t fighter);
void state_stunned(hd_machine *m, uint16_t fighter);
void state_stunned_flying(hd_machine *m, uint16_t fighter);
void state_turning(hd_machine *m, uint16_t fighter);
void state_acting(hd_machine *m, uint16_t fighter);
void state_ending(hd_machine *m, uint16_t fighter);
void state_ending_crouched(hd_machine *m, uint16_t fighter);
void state_ending_jump(hd_machine *m, uint16_t fighter);
void state_sinking(hd_machine *m, uint16_t fighter);
void state_sinking_dead(hd_machine *m, uint16_t fighter);

#endif
