/* Joueur automatique des contrôles, et hasard reproductible. */
#ifndef HD_PLAYER_H
#define HD_PLAYER_H

#include "machine.h"

extern uint64_t random_state;
uint32_t next_random(void);

/* Une direction et des boutons au hasard, tenus quelques trames. */
uint16_t random_pad(uint16_t previous);

/* Joueur qui connaît les manipulations de son personnage : il en saisit une au hasard dans la liste du jeu, puis laisse passer
 * quelques trames. Une fois sur deux, il rejoint d'abord l'adversaire, pour les prises. Il a une manipulation
 * préférée, différente toutes les 600 trames : cinq graines qui se suivent les passent toutes en revue. Les gestes sont ceux que
 * vérifie command_sequence_done, dans l'ordre. Quand elle doit suivre une autre attaque, celle-ci est lancée d'abord. */
typedef struct { uint16_t pads[160]; int count, next, rest, approach; uint16_t last; uint32_t favorite; } player;
uint16_t player_pad(const hd_machine *m, uint16_t fighter, player *p);

#endif
