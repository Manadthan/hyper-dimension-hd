/* Animations des combattants. */
#ifndef HD_ANIMATION_H
#define HD_ANIMATION_H

#include "machine.h"

uint16_t animation_step(hd_machine *m, uint16_t fighter);
void fighter_animate(hd_machine *m, uint16_t fighter);

#endif
