/* Projectiles et effets, dans les places $3300 à $3390. */
#ifndef HD_OBJECTS_H
#define HD_OBJECTS_H

#include "machine.h"

bool object_active(const hd_machine *m, uint16_t object);
uint16_t object_kind(const hd_machine *m, uint16_t object);
uint16_t object_free_slot(const hd_machine *m, uint16_t owner);
uint16_t object_effect_slot(const hd_machine *m, uint16_t owner);
uint16_t object_owner(uint16_t object);
void object_destroy(hd_machine *m, uint16_t object);

#endif
