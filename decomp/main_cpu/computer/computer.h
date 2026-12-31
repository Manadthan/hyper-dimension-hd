/* Combattant géré par l'ordinateur. Il remplace la manette : ses décisions choisissent une action, une suite d'étapes, et chaque
 * étape tient ou frappe des boutons. Son niveau est en FT_LEVEL, de 0 à 3 (au-delà, comme 3). */
#ifndef HD_COMPUTER_H
#define HD_COMPUTER_H

#include "machine.h"

/* Boutons, tels qu'ils sont rangés dans les deux octets de FT_HELD_RAW et de FT_NEW_RAW. */
enum { PAD_A = 0x80, PAD_X = 0x40, PAD_L = 0x20, PAD_R = 0x10 };                                           /* premier octet */
enum { PAD_B = 0x80, PAD_Y = 0x40, PAD_UP = 8, PAD_DOWN = 4, PAD_LEFT = 2, PAD_RIGHT = 1 };                /* second octet */

/* Ce que fait l'adversaire, d'après son état. Seules les valeurs auxquelles le code en compare une ont un nom. */
enum { DOING_HIT = 2, DOING_DOWN = 3, DOING_GUARD = 5, DOING_KNOCKED_UP = 6, DOING_AIR_RISING = 8, DOING_AIR_FALLING = 9,
       DOING_ATTACK = 10, DOING_0B = 11, DOING_LOW_ATTACK = 12 };

void ai_update(hd_machine *m, uint16_t fighter);

/* Décisions */
bool ai_hurry_up(hd_machine *m, uint16_t fighter);
bool ai_hit_when_down(hd_machine *m, uint16_t fighter);
bool ai_knocked_up(hd_machine *m, uint16_t fighter);
bool ai_after_guard(hd_machine *m, uint16_t fighter);
bool ai_blow_exchange(hd_machine *m, uint16_t fighter);
bool ai_scene_buttons(hd_machine *m, uint16_t fighter);
bool ai_piccolo_scene(hd_machine *m, uint16_t fighter);
bool ai_answer_object(hd_machine *m, uint16_t fighter);
bool ai_answer_close(hd_machine *m, uint16_t fighter);
bool ai_choose_often(hd_machine *m, uint16_t fighter);
bool ai_choose_idle(hd_machine *m, uint16_t fighter);
bool ai_choose_rarely(hd_machine *m, uint16_t fighter);
bool ai_keep_action(hd_machine *m, uint16_t fighter);

/* Choix d'une action dans les tables de $2A:B291, selon la situation */
void ai_choose(hd_machine *m, uint16_t fighter);
void ai_choose_after_guard(hd_machine *m, uint16_t fighter);
void ai_choose_against_object(hd_machine *m, uint16_t fighter, uint16_t object);
void ai_choose_calm(hd_machine *m, uint16_t fighter);
void ai_choose_bored(hd_machine *m, uint16_t fighter);
void ai_choose_knocked_up(hd_machine *m, uint16_t fighter);

/* Ce que l'ordinateur observe */
int ai_distance(const hd_machine *m, uint16_t fighter, uint32_t x);
int ai_position(hd_machine *m, uint16_t fighter, uint32_t x, uint32_t y);
bool ai_much_ki(const hd_machine *m, uint16_t fighter);
int ai_opponent_doing(hd_machine *m, uint16_t opponent);
uint8_t ai_object_sort(hd_machine *m, uint16_t object);
bool ai_ignores_opponent(const hd_machine *m, uint16_t fighter);
uint16_t ai_object_coming(const hd_machine *m, uint16_t fighter);
bool ai_long_attack(hd_machine *m, uint16_t fighter);
bool ai_dares(hd_machine *m, uint16_t fighter);

/* Actions et étapes */
void ai_action_set(hd_machine *m, uint16_t fighter, uint8_t action);
void ai_action_run(hd_machine *m, uint16_t fighter);
void ai_action(hd_machine *m, uint16_t fighter, uint32_t action);
void ai_step(hd_machine *m, uint16_t fighter, uint16_t step);
void ai_next_step(hd_machine *m, uint16_t fighter);
void ai_next_step_if_frozen(hd_machine *m, uint16_t fighter);
void ai_hold_ahead(hd_machine *m, uint16_t fighter, uint8_t buttons);
void ai_hold_toward(hd_machine *m, uint16_t fighter, uint8_t buttons);
void ai_play_sequence(hd_machine *m, uint16_t fighter, uint8_t sequence);

#endif
