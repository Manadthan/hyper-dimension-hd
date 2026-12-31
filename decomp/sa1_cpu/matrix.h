/* Matrice du mode 7, pour le sol en perspective et les plans qui tournent : commandes 4 et 12 du SA-1. */
#ifndef HD_MATRIX_H
#define HD_MATRIX_H

#include "machine.h"

void sa1_command_04_matrix(hd_machine *m);
void sa1_command_12_matrix_single(hd_machine *m);

#endif
