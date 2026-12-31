/* Écran du titre et menu. */
#ifndef HD_TITLE_H
#define HD_TITLE_H

#include "machine.h"

enum { TITLE_MUSIC = 0x14 };

void menu_lines_send(hd_machine *m);
void menu_line_show(hd_machine *m);
void sides_line_show(hd_machine *m);
void menu_text_draw(hd_machine *m);
void title_logo_draw(hd_machine *m);

#endif
