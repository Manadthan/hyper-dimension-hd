/* Manettes, historique des appuis et reconnaissance des manipulations. */
#ifndef HD_COMMANDS_H
#define HD_COMMANDS_H

#include "machine.h"

void fighter_input_pad(hd_machine *m, uint16_t fighter, uint16_t pad);
void input_history_push(hd_machine *m, uint16_t fighter);
void fighters_input(hd_machine *m);
uint16_t input_history_back(uint16_t fighter, uint16_t at);
uint16_t command_list_select(hd_machine *m, uint16_t fighter);
bool command_blocked_by_object(const hd_machine *m, uint16_t fighter, uint8_t command);
bool command_sequence_done(const hd_machine *m, uint16_t fighter, uint32_t sequence, uint16_t newest, uint16_t at);
bool command_match(hd_machine *m, uint16_t fighter);
bool command_follow_up(hd_machine *m, uint16_t fighter);
bool fighter_tapped_twice(const hd_machine *m, uint16_t fighter);
bool fighter_try_charge(hd_machine *m, uint16_t fighter);
bool fighter_try_attack(hd_machine *m, uint16_t fighter);
void fighter_late_charge(hd_machine *m, uint16_t fighter);
void fighter_late_command(hd_machine *m, uint16_t fighter);
void fighter_freeze_step(hd_machine *m, uint16_t fighter);

#endif
