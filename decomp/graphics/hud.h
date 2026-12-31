/* Affichage du combat : barres et nombres de ki. La carte des tuiles est préparée en $7F:7000. */
#ifndef HD_HUD_H
#define HD_HUD_H

#include "machine.h"

void hud_load(hd_machine *m);
void hud_names(hd_machine *m);
void hud_name(hd_machine *m, uint8_t character, uint16_t at);
void hud_ki_number(hd_machine *m, uint16_t ki, uint16_t at);
void hud_ki_bar(hd_machine *m, uint16_t ki, uint16_t at);
void hud_ki_color(hd_machine *m, uint16_t ki, uint16_t color);
void hud_ki_update(hd_machine *m);
void hud_ki_colors(hd_machine *m);
void hud_recharge_number(hd_machine *m, uint16_t count, uint16_t at);
void hud_recharge_update(hd_machine *m);

#endif
