/* Interruption d'affichage : une fois par trame, au retour de balayage. Tout le jeu s'y déroule. */
#ifndef HD_FRAME_H
#define HD_FRAME_H

#include "machine.h"

void frame_interrupt(hd_machine *m);
void pads_read(hd_machine *m);

#endif
