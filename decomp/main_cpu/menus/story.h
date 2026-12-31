/* Histoire : récit, présentation de l'adversaire et dialogues entre deux combats, « continuer », fin et génériques. */
#ifndef HD_STORY_H
#define HD_STORY_H

#include "machine.h"

enum {
    ST_SPEAKER = 0x1A9F,       /* combattant montré : sa pose a sa propre durée */
    ST_TIME = 0x1AD9,
    ST_KI = 0x1AE3,            /* ki du joueur 1 à la fin du combat : 0 s'il a perdu */
    ST_OPENED = 0x1AF9,        /* l'image d'ouverture a été montrée */
    ST_ANSWER = 0x1AFB,        /* « continuer » : 0 oui, 1 non */
    ST_CONTINUES = 0x1AFD,     /* essais restants, 3 au titre */
    ST_ENDING = 0x1B24,        /* fin atteinte, de 0 à 3 : elle allonge le générique */
    ST_FIGHT = 0x1B28,         /* combat de l'histoire, de 0 à 15 */
    ST_SCENE = 0x1B2A          /* place dans le déroulement des scènes */
};

void story_continue_wait(hd_machine *m);                 /* A du joueur 1 pour passer à la suite */
void story_portrait_keep(hd_machine *m, unsigned player); /* palette du portrait, prête pour le fondu */

void continue_draw(hd_machine *m);

void ball_return_step(hd_machine *m, unsigned number);
void balls_return(hd_machine *m);
void epilogue_wave(hd_machine *m);
void epilogue_stars_move(hd_machine *m);
void epilogue_draw(hd_machine *m);
void credits_draw(hd_machine *m);

#endif
