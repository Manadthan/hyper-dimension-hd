/* Changement de décor : un combattant projeté hors de l'image emmène le combat dans le décor voisin. */
#ifndef HD_STAGE_CHANGE_H
#define HD_STAGE_CHANGE_H

#include "machine.h"

typedef enum { LEAVE_UP, LEAVE_SIDE, LEAVE_DOWN } hd_way;
bool stage_next(hd_machine *m, hd_way way, uint16_t fighter); /* faux si aucun décor voisin */

void speed_lines_start(hd_machine *m);
void speed_lines_step(hd_machine *m);
void speed_lines_table(hd_machine *m);
void beam_windows_start(hd_machine *m);
void beam_windows_clear(hd_machine *m);
void fighters_replace(hd_machine *m);

void change_side_leave(hd_machine *m);
void change_side_fly(hd_machine *m);
void change_side_arrive(hd_machine *m);
void change_height_leave(hd_machine *m);
void change_height_arrive(hd_machine *m);
void change_height_end(hd_machine *m);

#endif
