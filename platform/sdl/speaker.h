/* Sortie audio. Le son du moteur suit l'horloge de l'écran, la carte son a la sienne : une petite réserve, dont la taille est tenue
 * en jouant jusqu'à 0,5 % plus vite ou plus lentement, absorbe l'écart. */
#ifndef HD_SPEAKER_H
#define HD_SPEAKER_H

#include <SDL3/SDL.h>
#include <stdint.h>

typedef struct {
    SDL_AudioStream *stream;   /* NULL : pas de carte son */
    int target;                /* réserve voulue, en échantillons */
    float held;                /* réserve moyenne */
    unsigned gaps;             /* fois où elle s'est vidée */
} speaker;

bool speaker_open(speaker *s, int rate, int volume);
void speaker_close(speaker *s);
void speaker_play(speaker *s, int16_t (*samples)[2], int count);
void speaker_volume(speaker *s, int volume);         /* 0 à 100 */
void speaker_pause(speaker *s, bool paused);

#endif
