#include "crew.h"

static void shares_take(crew *c)
{
    for (;;) {
        int share = SDL_AddAtomicInt(&c->next, 1);
        if (share >= c->shares)
            return;
        c->work(c->owner, share);
        if (SDL_AddAtomicInt(&c->finished, 1) == c->shares - 1)
            SDL_SignalSemaphore(c->done);
    }
}

static int SDLCALL helper(void *owner)
{
    crew *c = owner;
    for (;;) {
        SDL_WaitSemaphore(c->wake);
        if (SDL_GetAtomicInt(&c->leaving))
            return 0;
        shares_take(c);
    }
}

void crew_open(crew *c, int shares, crew_work *work, void *owner)
{
    SDL_zerop(c);
    c->shares = shares;
    c->work = work;
    c->owner = owner;
    SDL_SetAtomicInt(&c->next, shares);
    c->wake = SDL_CreateSemaphore(0);
    c->done = SDL_CreateSemaphore(0);
    int wanted = c->wake && c->done ? SDL_min(CREW_HELPERS, SDL_GetNumLogicalCPUCores() - 1) : 0;
    while (c->count < wanted && (c->threads[c->count] = SDL_CreateThread(helper, "dessin", c)))
        c->count++;
}

void crew_run(crew *c)
{
    if (!c->count) {
        for (int i = 0; i < c->shares; i++)
            c->work(c->owner, i);
        return;
    }
    /* Dans cet ordre : dès que `next` change, même un aide en retard peut prendre une part. */
    SDL_SetAtomicInt(&c->finished, 0);
    SDL_SetAtomicInt(&c->next, 0);
    for (int i = 0; i < c->count; i++)
        SDL_SignalSemaphore(c->wake);
    shares_take(c);
    SDL_WaitSemaphore(c->done);
}

void crew_close(crew *c)
{
    SDL_SetAtomicInt(&c->leaving, 1);
    for (int i = 0; i < c->count; i++)
        SDL_SignalSemaphore(c->wake);
    for (int i = 0; i < c->count; i++)
        SDL_WaitThread(c->threads[i], NULL);
    SDL_DestroySemaphore(c->wake);
    SDL_DestroySemaphore(c->done);
    SDL_zerop(c);
}
