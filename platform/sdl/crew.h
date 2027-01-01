/* Partage un travail entre plusieurs cœurs : des parts numérotées, que chacun prend l'une après l'autre. Un cœur lent ou occupé en fait simplement moins. */
#ifndef HD_CREW_H
#define HD_CREW_H

#include <SDL3/SDL.h>

enum { CREW_HELPERS = 3 };

typedef void crew_work(void *owner, int share);

typedef struct {
    SDL_Thread *threads[CREW_HELPERS];
    int count;                 /* aides réellement lancées ; 0 : l'appelant fait tout */
    SDL_Semaphore *wake, *done;
    crew_work *work;
    void *owner;
    int shares;
    SDL_AtomicInt next, finished, leaving;
} crew;

/* Le travail est fixé ici : un aide en retard d'un tour ne peut pas en confondre deux. Jamais un échec : sans aides, le travail est fait par l'appelant. Un cœur est laissé au reste. */
void crew_open(crew *c, int shares, crew_work *work, void *owner);
/* Fait les parts 0 à `shares` exclue et ne rend la main qu'une fois toutes finies. Toujours depuis le même fil. */
void crew_run(crew *c);
void crew_close(crew *c);

#endif
