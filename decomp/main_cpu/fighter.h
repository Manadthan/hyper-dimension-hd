/* Opérations communes sur un combattant. `fighter` vaut PLAYER_1 ou PLAYER_2. */
#ifndef HD_FIGHTER_H
#define HD_FIGHTER_H

#include "machine.h"

uint16_t fighter_opponent(uint16_t fighter);
void fighter_stop(hd_machine *m, uint16_t fighter);
void fighter_stop_speed(hd_machine *m, uint16_t fighter);
void stun_gauge_recover(hd_machine *m, uint16_t fighter);
bool fighter_turn_check(hd_machine *m, uint16_t fighter, bool facing_only);
void fighter_set_state(hd_machine *m, uint16_t fighter, uint8_t state);
void fighter_set_state_in(hd_machine *m, uint16_t fighter, uint8_t state, uint8_t flight); /* combat en vol si non nul */
void fighter_draw_front(hd_machine *m, uint16_t fighter);
void fighter_draw_behind(hd_machine *m, uint16_t fighter);
void fighter_attack_start(hd_machine *m, uint16_t fighter);
void fighter_attack_end(hd_machine *m, uint16_t fighter);
void fighter_guard_clear(hd_machine *m, uint16_t fighter);
void fighter_beam_end(hd_machine *m, uint16_t fighter);
void fighter_combo_reset(hd_machine *m, uint16_t fighter);
bool fighter_can_chain(const hd_machine *m, uint16_t fighter);
void fighter_counter_check(hd_machine *m, uint16_t fighter);
bool fight_step_scripted(const hd_machine *m);
void fighters_ki_check(hd_machine *m);
void ko_check(hd_machine *m);
void fighter_palette_load(hd_machine *m, uint16_t fighter, uint16_t number);

#endif
