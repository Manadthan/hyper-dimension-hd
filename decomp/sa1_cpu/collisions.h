/* Collisions du combat, calculées par le SA-1 (commande 10). `fighter`, `attacker`, `victim` : PLAYER_1 ou PLAYER_2. */
#ifndef HD_COLLISIONS_H
#define HD_COLLISIONS_H

#include "machine.h"

enum { BOX_BODY = 0x00, BOX_ATTACK = 0x10, BOX_GUARD = 0x20, BOX_HURT = 0x30 };

void sa1_command_10_collisions(hd_machine *m);
void sa1_fighter_boxes(hd_machine *m, uint16_t fighter);
void sa1_boxes_world_1(hd_machine *m, uint16_t kind);
void sa1_boxes_world_2(hd_machine *m, uint16_t kind);
void sa1_boxes_world_object(hd_machine *m, uint16_t object);
bool sa1_boxes_overlap(hd_machine *m);
bool sa1_boxes_overlap_8(hd_machine *m);
void sa1_bodies_touch(hd_machine *m);
void sa1_bodies_separate(hd_machine *m);
bool sa1_fighter_protected(hd_machine *m, uint16_t fighter);
bool sa1_guard_covers(const hd_machine *m, uint16_t attacker, uint16_t victim);
bool sa1_blows_clash(hd_machine *m);
void sa1_reflectors_check(hd_machine *m);
void sa1_guards_check(hd_machine *m);
void sa1_hits_check(hd_machine *m);
void sa1_objects_clash(hd_machine *m, uint16_t first, uint16_t second);
void sa1_hit_record(hd_machine *m, uint16_t attacker, uint16_t victim);
void sa1_object_hit_record(hd_machine *m, uint16_t object, uint16_t victim);
void sa1_guard_record(hd_machine *m, uint16_t attacker, uint16_t victim);
void sa1_object_guard_record(hd_machine *m, uint16_t object, uint16_t victim);
void sa1_spawn_effect(hd_machine *m, uint16_t slot, uint16_t kind);
void sa1_fighter_set_state(hd_machine *m, uint16_t fighter, uint8_t state);

#endif
