/* Réglages d'avant combat : ki, attaque et défense de chacun, niveau de l'ordinateur, musique. */
#ifndef HD_SETTINGS_H
#define HD_SETTINGS_H

#include "machine.h"

bool button_repeats(hd_machine *m, unsigned player, uint16_t buttons); /* enfoncé, ou tenu assez longtemps */
void settings_page_draw(hd_machine *m);
void settings_draw(hd_machine *m);
void settings_line_show(hd_machine *m);
void settings_send(hd_machine *m);
void settings_change(hd_machine *m);
void setting_ki(hd_machine *m);
void setting_attack(hd_machine *m);
void setting_defense(hd_machine *m);
void setting_level(hd_machine *m);
void setting_music(hd_machine *m);
bool settings_step(hd_machine *m);         /* vrai une fois validés */

#endif
