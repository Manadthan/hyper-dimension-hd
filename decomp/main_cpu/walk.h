/* Conduite d'un combattant libre de ses mouvements : marche, course, saut, vol et garde. */
#ifndef HD_WALK_H
#define HD_WALK_H

#include "machine.h"

uint16_t fighter_speed(hd_machine *m, uint16_t fighter, uint8_t index);
void fighter_stand(hd_machine *m, uint16_t fighter);
bool fighter_try_guard(hd_machine *m, uint16_t fighter);
void fighter_try_walk(hd_machine *m, uint16_t fighter);

#endif
