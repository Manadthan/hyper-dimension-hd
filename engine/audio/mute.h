/* Processeur sonore muet : il donne au jeu les réponses qu'il attend, sans rien jouer.
 *
 * Provisoire, et signalé comme tel : chaque ordre est reçu aussitôt, alors que le vrai pilote met jusqu'à quelques trames. */
#ifndef HD_MUTE_H
#define HD_MUTE_H

#include "engine.h"

typedef struct {
    uint8_t ports[4];
    bool ready, loading;       /* prêt à recevoir des données ; en train d'en recevoir */
} mute_sound;

engine_sound mute_init(mute_sound *s);

#endif
