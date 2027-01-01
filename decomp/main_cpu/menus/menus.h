/* Introduction, titre, menu, options, choix des combattants, tournoi, réplique du vainqueur, histoire, « continuer », fin et
 * génériques : préparation et trame de chacun de ces modes. */
#ifndef HD_MENUS_H
#define HD_MENUS_H

#include "machine.h"

void intro_setup(hd_machine *m);
void intro_disc_start(hd_machine *m);
void intro_ball_step(hd_machine *m, unsigned number);
enum { INTRO_BALL_AGES = 0x1ADB };         /* sept mots */
void intro_ball_draw(hd_machine *m, unsigned number);
void intro_disc_window(hd_machine *m);
void intro_balls_wait(hd_machine *m);
void intro_wind_step(hd_machine *m);
int intro_frame(hd_machine *m);          /* mode à lancer, ou NO_MODE ; de même pour les autres */
void title_setup(hd_machine *m);
int title_frame(hd_machine *m);
void select_setup(hd_machine *m);
int select_frame(hd_machine *m);
void entry_setup(hd_machine *m);
int entry_frame(hd_machine *m);
void table_setup(hd_machine *m);
int table_frame(hd_machine *m);
void quote_setup(hd_machine *m);
int quote_frame(hd_machine *m);
void story_setup(hd_machine *m);
int story_frame(hd_machine *m);
void continue_setup(hd_machine *m);
int continue_frame(hd_machine *m);
void ending_setup(hd_machine *m);
int ending_frame(hd_machine *m);
void epilogue_setup(hd_machine *m);
int epilogue_frame(hd_machine *m);
void credits_setup(hd_machine *m);
int credits_frame(hd_machine *m);
void test_setup(hd_machine *m);          /* menu d'essai */
int test_frame(hd_machine *m);

#endif
