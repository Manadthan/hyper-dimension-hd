/* Boucle du combat, exécutée tout entière pendant l'interruption d'affichage. */
#ifndef HD_FIGHT_H
#define HD_FIGHT_H

#include "machine.h"

enum { NO_MODE = -1 };

void objects_update(hd_machine *m);
void fight_quit_check(hd_machine *m);
void fight_step_play(hd_machine *m);
void fight_step_dispatch(hd_machine *m);
int fight_end_check(hd_machine *m);      /* mode à lancer, ou NO_MODE */
int fight_frame(hd_machine *m);          /* de même */

#endif
