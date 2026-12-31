/* Ce que devient un projectile qui vient de toucher, et l'effet propre à certains sur les deux combattants. */
#ifndef HD_OBJECT_HITS_H
#define HD_OBJECT_HITS_H

#include "machine.h"

void sa1_object_consequence(hd_machine *m, uint16_t object, uint16_t victim);

#endif
