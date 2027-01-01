/* Clavier et manettes, pour deux joueurs. */
#ifndef HD_CONTROLS_H
#define HD_CONTROLS_H

#include <SDL3/SDL.h>
#include <stdint.h>

enum { PLAYERS = 2, PAD_BUTTONS = 12 };

/* Noms employés par les réglages, et bits correspondants de la manette d'origine. */
extern const char *const PAD_NAMES[PAD_BUTTONS];
extern const uint16_t PAD_BITS[PAD_BUTTONS];

typedef struct {
    SDL_Scancode keys[PLAYERS][PAD_BUTTONS];       /* touches, par leur place sur le clavier */
    SDL_GamepadButton buttons[PAD_BUTTONS];        /* communs aux deux manettes */
    SDL_Gamepad *pads[PLAYERS];                    /* la première branchée est au joueur 1 */
    uint16_t pressed[PLAYERS];                     /* appuyés depuis la dernière lecture, même relâchés aussitôt */
} controls;

void controls_init(controls *c);                   /* commandes par défaut, aucune manette */
void controls_close(controls *c);
void controls_swap(controls *c);                   /* échange A et B, X et Y sur les manettes : certaines consoles portables les annoncent à l'envers */
void controls_event(controls *c, const SDL_Event *event);

/* État d'une manette d'origine. Gauche et droite ensemble s'annulent, comme haut et bas : sa croix ne le permet pas. */
uint16_t controls_read(controls *c, int player);

#endif
