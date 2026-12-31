/* Situation d'un combattant : 24 bits qui décident des coups possibles, et servent aussi à l'ordinateur. */
#ifndef HD_SITUATION_H
#define HD_SITUATION_H

#include "machine.h"

void fighter_situation(hd_machine *m, uint16_t fighter);

#endif
