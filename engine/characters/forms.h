/* Transformations : un ajout du mode HD, que le jeu d'origine n'a pas. Décrit dans docs/transformations.md.
 *
 * Ce module agit entre deux trames, sur la mémoire du jeu ; le code reconstruit n'en sait rien. Sans liste, il ne fait rien : c'est le cas du mode Classic.
 * Les règles de chaque transformation sont des données, lues dans le paquet du mode HD (mods/characters/…/forme.json).
 */
#ifndef HD_FORMS_H
#define HD_FORMS_H

#include "machine.h"

enum { FORMS_MAX = 32, FORM_TINTS = 5 };

typedef struct {
    uint8_t index;             /* couleur du jeu, de 1 à 15 ; 0 : aucune */
    uint8_t color[3];          /* celle qu'elle devient dans les cheveux */
} form_tint;

typedef struct {
    uint8_t character;         /* numéro du jeu ; une transformation au plus par personnage */
    uint8_t attack, defense;   /* ajoutés aux bonus du jeu, donc à chaque coup */
    uint16_t hold;             /* trames à tenir L et R, immobile */
    uint16_t drain;            /* trames pour un point de ki perdu ; 0 : gratuite */
    uint16_t low_ki;           /* à ce ki ou en dessous, elle cesse, et ne peut commencer */
    /* Pour les images pas encore redessinées. Cheveux et peau partagent des couleurs ; `hair` n'est qu'aux cheveux (0 : rien à teindre), et `skin` qu'à la peau. */
    uint8_t hair, skin;
    form_tint tints[FORM_TINTS];
    /* Images où l'aura blanche sépare les mèches : tout ce qui y est teint, à plus de `crown_height` points au-dessus de l'ancre, est aux cheveux. */
    uint8_t crown_first, crown_last, crown_height;     /* height 0 : aucune */
} hd_form;

typedef struct {
    bool active, released;     /* released : L et R ont été relâchés depuis le dernier changement */
    bool charging;             /* L et R font jouer la recharge du jeu */
    uint16_t held, drained, after, gauge;  /* after : trames de recharge qui suivent le changement ; gauge : jauge de recharge d'avant la trame */
    uint8_t attack, defense;   /* bonus du jeu, mis de côté pendant la trame */
    bool intro;
} hd_form_state;

typedef struct {
    const hd_form *list;
    unsigned count;
    hd_form_state players[2];
} hd_forms;

/* Choisit la liste ; une liste différente remet les deux combattants à la normale. `list` doit durer. */
void forms_set(hd_forms *f, const hd_form *list, unsigned count);

/* Les boutons à donner au jeu pour la trame qui vient : ceux du joueur, ou Y et B, sa recharge, tant que L et R déclenchent une transformation. L'animation et
 * l'aura sont donc celles du jeu. À appeler avant forms_before. */
uint16_t forms_pad(hd_forms *f, hd_machine *m, unsigned player, uint16_t pad);

/* Avant et après une trame jouée. Entre les deux seulement, les bonus du combattant transformé sont dans la mémoire du jeu. */
void forms_before(hd_forms *f, hd_machine *m);
void forms_after(hd_forms *f, hd_machine *m);

/* Ce qu'il faut montrer : transformé ou non. */
void forms_show(const hd_forms *f, hd_drawing *shown);

const hd_form *form_of(const hd_form *list, unsigned count, unsigned character);

#endif
