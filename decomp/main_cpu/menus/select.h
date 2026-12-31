/* Choix des combattants et du décor. Les deux joueurs sont traités de la même façon ; `player` vaut 0 ou 1. */
#ifndef HD_SELECT_H
#define HD_SELECT_H

#include "machine.h"

enum {
    CHOSEN = 0x8000,                       /* dans S_CURSOR : choix validé */
    S_ROUND = 0x1A1E,                      /* tracé des ronds de lumière : rangée, rayon, demi-largeur */
    S_RADIUS = 0x1A21,
    S_HALF_WIDTH = 0x1A29,
    S_SAND_Y = 0x1A2F,
    S_HURRIED = 0x1A73,                    /* un joueur presse la présentation */
    S_ROULETTE = 0x1A75,                   /* joueur 2 : 4 octets plus loin ; choix au hasard en cours, puis sa durée */
    S_ROULETTE_TIME = 0x1A77,
    S_PRESENTED = 0x1A89,                  /* les combattants sont choisis : plus de curseurs */
    S_CURSOR = 0x1A8D,                     /* 4 octets par joueur : place de 0 à 9, puis place montrée */
    S_CURSOR_SHOWN = 0x1A8F,
    S_TIME_LEFT = 0x1A99,
    S_STAGE = 0x1A9B,
    S_STAGE_SHOWN = 0x1A9D,
    S_CURSOR_2_FRONT = 0x1A9F,
    S_WAITING = 0x1AA1,                    /* le temps ne s'écoule plus */
    S_SETTING = 0x1AC7,                    /* ligne des réglages */
    S_SETTING_SHOWN = 0x1AC8,
    S_HOURGLASS_IMAGE = 0x1ADF,
    S_BLINK = 0x1AE3,                      /* curseurs validés, 2 octets par joueur : image et durée */
    S_BLINK_TIME = 0x1AE7,
    S_SAND_IMAGE = 0x1AEB,
    S_POSE_TIME = 0x1AED,                  /* 2 octets par joueur : durée de sa présentation */
    S_CURSOR_AGE = 0x1AF5                  /* 2 octets par joueur : trames depuis le dernier mouvement */
};

void cursor_step(hd_machine *m, unsigned player);
void cursor_draw(hd_machine *m, unsigned player);
void cursors_draw(hd_machine *m);
void portrait_name_draw(hd_machine *m, unsigned player);
void portrait_tiles_send(hd_machine *m, unsigned player);
uint16_t character_at(const hd_machine *m, unsigned place);           /* place à l'écran, de 0 à 9 */
void portraits_tiles_load(hd_machine *m);
void portrait_ask(hd_machine *m, unsigned side, uint16_t character); /* `side` : 0 à gauche, 1 à droite */
void portrait_palette_load(hd_machine *m, unsigned player);
void portraits_update(hd_machine *m);
void portraits_clear(hd_machine *m);
void hourglass_step(hd_machine *m);
void hourglass_sand_draw(hd_machine *m);
void select_time_step(hd_machine *m);
void spotlight_draw(hd_machine *m, unsigned player);
void choices_apply(hd_machine *m);
void stage_choose(hd_machine *m);
void stage_block_add(hd_machine *m, uint16_t stage, int amount);
void stage_cursor_show(hd_machine *m);
void presentation_step(hd_machine *m);

#endif
