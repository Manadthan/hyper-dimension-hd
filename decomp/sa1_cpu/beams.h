/* Rayons lumineux, dessinés par le SA-1 dans les fenêtres d'affichage (commande 14) : une fenêtre par combattant, dont les bords
 * changent à chaque ligne. `beam` : I_BEAM_1 ou I_BEAM_2. */
#ifndef HD_BEAMS_H
#define HD_BEAMS_H

#include "machine.h"

void sa1_command_14_beams(hd_machine *m);
void sa1_beam_windows(hd_machine *m);
void sa1_beam_flare(hd_machine *m, uint16_t beam);
void sa1_beam_disc(hd_machine *m, uint16_t beam);
void sa1_beam_band(hd_machine *m, uint16_t beam);
void sa1_beam_cone(hd_machine *m, uint16_t beam);

#endif
