/* Modes du jeu : combat, titre, choix des combattants, etc. Chacun a une préparation, écran éteint, puis une routine appelée à
 * chaque trame par l'interruption d'affichage. */
#ifndef HD_MODES_H
#define HD_MODES_H

#include "machine.h"

typedef enum {
    NO_MODE = -1,              /* rien à lancer : rendu par une routine de trame qui veut rester dans son mode */
    MODE_TEST = 0,
    MODE_FIGHT = 1,
    MODE_TITLE = 4,
    MODE_INTRO = 5,
    MODE_SELECT = 6,
    MODE_ENTRY = 7,            /* inscription au tournoi */
    MODE_TABLE = 8,            /* tableau du tournoi */
    MODE_QUOTE = 9,            /* réplique du vainqueur */
    MODE_STORY = 10,
    MODE_CONTINUE = 11,
    MODE_ENDING = 12,
    MODE_EPILOGUE = 13,        /* dernier écran, après le générique */
    MODE_CREDITS = 14,
    MODE_COUNT
} hd_mode;

void game_boot(hd_machine *m);           /* mise sous tension : prépare le jeu et lance l'introduction */
void game_variables_init(hd_machine *m);
void mode_start(hd_machine *m, int mode);
int mode_frame(hd_machine *m);           /* trame du mode courant : mode à lancer, ou NO_MODE */
bool mode_known(int mode);               /* mode reconstruit */

/* Fin d'une préparation : le mode demandé devient celui des trames, l'interruption est autorisée. */
void mode_ready(hd_machine *m);

#endif
