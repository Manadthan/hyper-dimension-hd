/* Quand jouer une image de la console : elle en fait 60,099 par seconde, l'écran rarement autant. Aucune dépendance, pas même à l'horloge. */
#ifndef HD_PACE_H
#define HD_PACE_H

#include <stdint.h>

enum {
    PACE_PICTURE = 16639265,   /* ns : 357 366 impulsions à 21 477 270 Hz */
    PACE_STALL = 100000000     /* au-delà de ce retard, le temps perdu n'est pas rattrapé */
};

typedef struct {
    int64_t due;               /* instant de la prochaine image de la console */
    int64_t last;              /* dernier passage */
    int64_t interval;          /* durée habituelle entre deux passages */
} pace;

void pace_start(pace *p, int64_t now);

/* Nombre d'images à jouer maintenant. `follow` : chaque passage est un rafraîchissement de l'écran. Le rythme s'en rapproche alors, de
 * 0,4 % au plus : sur un écran à 60 ou 59,94 Hz, chaque image est montrée une fois, sans saut ni doublon. */
int pace_steps(pace *p, int64_t now, int follow);

#endif
