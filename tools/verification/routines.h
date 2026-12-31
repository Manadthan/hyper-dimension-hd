/* Registre des routines reconstruites : comment appeler chaque fonction C à la place du code d'origine. */
#ifndef HD_ROUTINES_H
#define HD_ROUTINES_H

#include "cpu65816.h"
#include "machine.h"

typedef struct {
    uint16_t first, last;
} hd_range;

/* EXIT_PLP : PLP puis RTL, P ayant été empilé par l'appelant. EXIT_LOOP : la routine finit dans l'attente d'un mode (console_idle). */
enum { EXIT_RTL, EXIT_RTS, EXIT_PLP, EXIT_LOOP };

typedef struct {
    int cpu;                    /* CPU_MAIN ou CPU_SA1 */
    uint32_t address;
    const char *name;
    /* Lit les arguments dans les registres, appelle la fonction et range ses résultats. */
    void (*run)(hd_machine *m, hd_regs *r);
    /* Registres rendus à l'appelant : « a » ou « A » (8 ou 16 bits), « c », « z », « n ». X et Y sont conservés, sauf « X » ou
     * « Y » qui les déclare détruits. « m » : la largeur de A rendue varie sans que l'appelant s'en serve. Ce qui n'est pas garanti est brouillé quand la fonction C remplace l'original. */
    const char *outputs;
    /* Temporaires que la fonction C ne reproduit pas, jusqu'à une plage nulle. */
    hd_range scratch[6];
    uint16_t exit;              /* adresse où la routine saute pour finir, ou bien EXIT_… */
    int wide;                   /* 1 : utilise la WRAM au-delà de $2000 */
    int menu;                   /* 1 : écran hors combat ; les variantes y respectent les variables des menus, pas les
                                 * combattants ; 2 : préparation, qui part de n'importe quelles variables */
    int quiet;                  /* 1 : n'écrit aucun registre matériel ; une variante où l'original en écrit s'est perdue */
    /* Pour les variantes : tire des arguments au hasard (les registres et la page directe viennent d'un appel observé, ou de
     * nulle part si la routine n'a jamais été atteinte), et dit si le jeu peut produire ces entrées. NULL si inutile. */
    void (*arguments)(hd_machine *m, hd_regs *r, uint32_t random);
    bool (*domain)(const hd_machine *m, const hd_regs *r);
} hd_routine;

/* Vrai si la table des coups a une liste pour cet état : les attaques commencent à $90. */
bool routine_move_exists(const hd_machine *m, int character, int state);
bool routine_object_exists(const hd_machine *m, uint32_t object);     /* famille et numéro prévus par le jeu */
bool routine_menu_possible(const hd_machine *m);                      /* variables des menus dans les bornes tenues par le jeu */

extern const hd_routine HD_ROUTINES[];
extern const int HD_ROUTINE_COUNT;

#endif
