/* Écran des options, dans le mode du titre. */
#ifndef HD_OPTIONS_H
#define HD_OPTIONS_H

#include "machine.h"

void options_draw(hd_machine *m);
void options_line_show(hd_machine *m);
bool options_step(hd_machine *m);        /* vrai quand on retourne au menu */
void options_change(hd_machine *m);
void option_sound(hd_machine *m);
void option_stage_color(hd_machine *m);
void option_rush_battle(hd_machine *m);
void option_knock_away(hd_machine *m);
void option_effect(hd_machine *m);
void option_music(hd_machine *m);

#endif
