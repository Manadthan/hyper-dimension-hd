/* Clavier et manettes, pour deux joueurs. */
#ifndef HD_CONTROLS_H
#define HD_CONTROLS_H

#include <SDL3/SDL.h>
#include <stdint.h>

enum { PLAYERS = 2, PAD_BUTTONS = 12, TRIGGERS = 2 };

/* Entrées d'une manette branchée : ses boutons, numérotés par SDL, puis ses deux gâchettes. */
enum { INPUT_TRIGGER = SDL_GAMEPAD_BUTTON_COUNT, INPUTS = INPUT_TRIGGER + TRIGGERS };

/* Noms employés par les réglages, et bits correspondants de la manette d'origine. */
extern const char *const PAD_NAMES[PAD_BUTTONS];
extern const uint16_t PAD_BITS[PAD_BUTTONS];

typedef struct {
    SDL_Scancode keys[PLAYERS][PAD_BUTTONS];       /* touches, par leur place sur le clavier */
    SDL_GamepadButton buttons[PAD_BUTTONS];        /* communs aux deux manettes */
    int8_t triggers[TRIGGERS];                     /* place dans PAD_NAMES de ce que font les gâchettes, en plus du bouton */
    int trigger_buttons[TRIGGERS];                 /* boutons bruts qui valent une gâchette ; -1 : aucun. Voir controls_android */
    SDL_Gamepad *pads[PLAYERS];                    /* la première branchée est au joueur 1 */
    uint16_t pressed[PLAYERS];                     /* appuyés depuis la dernière lecture, même relâchés aussitôt */
    uint16_t touch;                                /* boutons dessinés à l'écran, pour le joueur 1 */
} controls;

void controls_init(controls *c);                   /* commandes par défaut, aucune manette */
void controls_close(controls *c);
void controls_swap(controls *c);                   /* échange A et B, X et Y sur les manettes : certaines consoles portables les annoncent à l'envers */
void controls_event(controls *c, const SDL_Event *event);
void controls_touch(controls *c, uint16_t state);  /* boutons dessinés à l'écran, désormais appuyés */
void controls_forget(controls *c);                 /* oublie les appuis pas encore lus : ceux faits dans un menu */

/* Android : des gâchettes sans course arrivent comme deux boutons que SDL reçoit sans les ranger dans la manette. */
void controls_android(controls *c);

/* --- Choix des boutons. `name` est une place dans PAD_NAMES. */

int controls_input(const controls *c, const SDL_Event *event);             /* entrée que cet événement appuie, ou -1 */
void controls_assign(controls *c, int name, int input);                    /* un bouton déjà pris est échangé ; une gâchette s'ajoute au bouton */
void controls_default(controls *c);                                        /* boutons et gâchettes d'origine */
void controls_write(const controls *c, char *text, size_t size);           /* PAD_BUTTONS boutons, puis TRIGGERS gâchettes, séparés par des virgules */
bool controls_restore(controls *c, const char *text);                      /* faux, et rien n'est changé, si le texte n'est pas de cette forme */

/* État d'une manette d'origine. Gauche et droite ensemble s'annulent, comme haut et bas : sa croix ne le permet pas. */
uint16_t controls_read(controls *c, int player);

#endif
