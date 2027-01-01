/* Ce que partagent les écrans hors combat : variables, boutons, fondus, musique. */
#ifndef HD_MENU_H
#define HD_MENU_H

#include "game.h"
#include "modes.h"

enum { /* boutons, en mots, dans G_NEW_PADS et G_HELD_PADS */
    BUTTON_A = 0x0080, BUTTON_X = 0x0040, BUTTON_B = 0x8000, BUTTON_START = 0x1000, BUTTON_Y = 0x4000, BUTTON_SELECT = 0x2000,
    BUTTON_UP = 0x0800, BUTTON_DOWN = 0x0400, BUTTON_LEFT = 0x0200, BUTTON_RIGHT = 0x0100
};

enum { FADE_FULL = 0x0F00 };

enum { /* bruitages */
    SOUND_CURSOR = 3, SOUND_CHOOSE = 4,                                          /* écran de sélection */
    SOUND_MENU_CURSOR = 0x27, SOUND_MENU_CHOOSE = 0x28, SOUND_INTRO = 0x48       /* titre et introduction */
};

/* Variables $1A00 à $1B7F, vidées par le titre et l'introduction. Certaines changent de sens d'un écran à l'autre. */
enum {
    MENU_VARIABLES = 0x1A00,
    MENU_VARIABLES_END = 0x1B80,
    M_FADE = 0x1A00,                   /* mot dont G_FADE_STEP est l'octet haut */
    M_GAME_TYPE_SHOWN = 0x1A03,        /* ligne du menu éclairée */
    M_STEP = 0x1A04,
    M_TIME = 0x1A08,
    M_FADE_PERIOD = 0x1A0A,
    M_PLAYERS = 0x1A8B,                /* 0 : contre l'autre joueur ; 1 : contre l'ordinateur */
    M_ALONE_1 = 0x1A95,                /* le joueur 1 affronte l'ordinateur */
    M_ALONE_2 = 0x1A97,
    M_KI_1 = 0x1AC9, M_KI_2 = 0x1ACF,  /* réglages des joueurs */
    M_ATTACK_1 = 0x1ACB, M_ATTACK_2 = 0x1AD1,
    M_DEFENSE_1 = 0x1ACD, M_DEFENSE_2 = 0x1AD3,
    M_LEVEL = 0x1AD5,                  /* de l'ordinateur, de 1 à 4 */
    M_MUSIC = 0x1AD7
};

/* Options, gardées d'un mode à l'autre. */
enum {
    O_LINE = 0x1B80,
    O_LINE_SHOWN = 0x1B81,
    O_MONO = 0x1B82,                   /* 0 : stéréo */
    O_STAGE_COLOR = 0x1B84,
    O_RUSH_BATTLE = 0x1B86,
    O_KNOCK_AWAY = 0x1B88,             /* 1 : interdit de changer de décor */
    O_SOUND = 0x1B8A,                  /* bruitage et musique à essayer */
    O_MUSIC = 0x1B8C
};

bool pressed(const hd_machine *m, unsigned player, uint16_t buttons); /* player : 0 ou 1 */
bool pressed_any(const hd_machine *m, uint16_t buttons);
void step_next(hd_machine *m);
void variables_clear(hd_machine *m);

void music_stop(hd_machine *m);
void music_begin(hd_machine *m, uint8_t music);
void music_change(hd_machine *m, uint8_t music);
void tiles_load(hd_machine *m, uint32_t source, uint16_t to);

typedef struct { uint16_t palette, to; } palette_place;
void palettes_ask(hd_machine *m, const palette_place *places, unsigned count);   /* chargées, puis envoyées à la prochaine trame */
void palettes_setup(hd_machine *m, const palette_place *places, unsigned count); /* chargées, puis envoyées aussitôt */

void light_raise(hd_machine *m);                    /* d'un cran, ou étape suivante */
void light_lower(hd_machine *m);
void light_up(hd_machine *m);                       /* la luminosité monte d'un cran quand M_TIME atteint M_FADE_PERIOD */
void light_down(hd_machine *m);
void light_up_every(hd_machine *m, uint16_t period);
void light_down_every(hd_machine *m, uint16_t period);
void step_wait(hd_machine *m);
void step_after(hd_machine *m, uint16_t frames);    /* étape suivante après une attente */
int leave_to(hd_machine *m, int mode);              /* s'éteint avec la musique, puis rend le mode à lancer */
void mosaic_grow(hd_machine *m);                    /* étape suivante une fois la mosaïque au plus gros */
void mosaic_shrink(hd_machine *m);
void backdrop_start(hd_machine *m);                 /* dégradé du fond, par le canal HDMA 1 ; à autoriser par P_HDMA */
void text_layers_clear(hd_machine *m, uint32_t size);
void screen_off(hd_machine *m);

#endif
