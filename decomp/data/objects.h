/* Projectiles et effets, dans les places $3300 à $3390. */
#ifndef HD_OBJECTS_H
#define HD_OBJECTS_H

#include "machine.h"

bool object_active(const hd_machine *m, uint16_t object);
uint16_t object_kind(const hd_machine *m, uint16_t object);
uint16_t object_free_slot(const hd_machine *m, uint16_t owner);
uint16_t object_free_slot_or_end(const hd_machine *m, uint16_t owner);
uint16_t object_effect_slot(const hd_machine *m, uint16_t owner);
uint16_t object_owner(uint16_t object);
void object_destroy(hd_machine *m, uint16_t object);
void object_spawn(hd_machine *m, uint16_t object, uint16_t type_number, uint16_t x, uint16_t y);
void object_dust(hd_machine *m, uint16_t fighter);
void object_spawn_over(hd_machine *m, uint16_t object, uint16_t type_number, uint16_t x, uint16_t y);
void object_spawn_on_screen(hd_machine *m, uint8_t which);

#endif
