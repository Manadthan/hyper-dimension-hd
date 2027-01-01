#include "session.h"

#include <stdlib.h>

size_t rom_header(size_t file_size)
{
    enum { COPIER_HEADER = 512 };
    return file_size % 1024 == COPIER_HEADER ? COPIER_HEADER : 0;
}

const char *session_load(session *s, const char *path)
{
    size_t size;
    s->file = SDL_LoadFile(path, &size);
    if (!s->file)
        return "La ROM indiquée est introuvable ou illisible.";
    s->rom = s->file + rom_header(size);
    s->rom_size = (uint32_t)(size - rom_header(size));
    s->engine = malloc(sizeof *s->engine);
    if (!s->engine || engine_init(s->engine, s->rom, s->rom_size) != ENGINE_OK)
        return "Cette ROM n'est pas la version japonaise attendue de Dragon Ball Z: Hyper Dimension.";
    engine_boot(s->engine);
    return NULL;
}

static bool texture_make(session *s)
{
    SDL_DestroyTexture(s->texture);
    /* Les mots de la console ont déjà cet ordre : rouge dans les bits bas. */
    s->texture = SDL_CreateTexture(s->renderer, SDL_PIXELFORMAT_XBGR1555, SDL_TEXTUREACCESS_STREAMING, PPU_WIDTH, PPU_HEIGHT);
    return s->texture;
}

bool session_window(session *s, int width, int height, SDL_WindowFlags flags, bool vsync)
{
    if (!SDL_CreateWindowAndRenderer("Hyper Dimension HD", width, height, flags, &s->window, &s->renderer) || !texture_make(s))
        return false;
    SDL_SetWindowMinimumSize(s->window, PPU_WIDTH, PPU_HEIGHT);
    s->vsync = vsync && SDL_SetRenderVSync(s->renderer, 1);
    return true;
}

/* --- Image */

static SDL_FRect picture_place(const session *s)
{
    int width, height;
    SDL_GetCurrentRenderOutputSize(s->renderer, &width, &height);
    SDL_FRect place;
    if (s->shape == SHAPE_SQUARE) {
        int scale = SDL_max(1, SDL_min(width / PPU_WIDTH, height / PPU_HEIGHT));
        place.w = (float)(PPU_WIDTH * scale);
        place.h = (float)(PPU_HEIGHT * scale);
    } else {
        float scale = SDL_min((float)width / TV_WIDTH, (float)height / TV_HEIGHT);
        place.w = SDL_roundf(TV_WIDTH * scale);
        place.h = SDL_roundf(TV_HEIGHT * scale);
    }
    place.x = SDL_floorf(((float)width - place.w) / 2);
    place.y = SDL_floorf(((float)height - place.h) / 2);
    return place;
}

static void picture_send(session *s)
{
    SDL_UpdateTexture(s->texture, NULL, s->engine->picture, PPU_WIDTH * (int)sizeof *s->engine->picture);
}

static void picture_show(session *s)
{
    SDL_FRect place = picture_place(s);
    /* PIXELART : des points nets, même quand l'agrandissement n'est pas entier. */
    SDL_SetTextureScaleMode(s->texture, s->shape == SHAPE_SQUARE ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_PIXELART);
    SDL_SetRenderDrawColor(s->renderer, 0, 0, 0, 255);
    SDL_RenderClear(s->renderer);
    SDL_RenderTexture(s->renderer, s->texture, NULL, &place);
    SDL_RenderPresent(s->renderer);
}

/* --- Marche */

void session_pause(session *s, bool paused)
{
    s->paused = paused;
    speaker_pause(&s->speaker, paused);
    pace_start(&s->pace, (int64_t)SDL_GetTicksNS());
}

void session_restart(session *s)
{
    engine_init(s->engine, s->rom, s->rom_size);
    engine_boot(s->engine);
}

static void play(session *s, int steps)
{
    for (int i = 0; i < steps; i++) {
        uint16_t pads[PLAYERS] = { controls_read(s->controls, 0), controls_read(s->controls, 1) };
        uint64_t start = SDL_GetTicksNS();
        engine_step(s->engine, pads[0], pads[1]);
        uint64_t spent = SDL_GetTicksNS() - start;
        s->working += spent;
        s->longest = SDL_max(s->longest, spent);
        speaker_play(&s->speaker, s->engine->samples, (int)s->engine->sample_count);
        s->quit |= ++s->played == s->last;
    }
    picture_send(s);
}

static void events_pass(session *s, session_event *handle, void *owner)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_RENDER_DEVICE_RESET && texture_make(s))    /* Android reprend la carte graphique à une application cachée */
            picture_send(s);
        handle(owner, &event);
    }
}

void session_run(session *s, session_event *handle, session_step *step, void *owner)
{
    enum { NOT_WAITING = 2000000 };                /* ns : en dessous, l'affichage n'attend pas l'écran, par exemple fenêtre cachée */
    pace_start(&s->pace, (int64_t)SDL_GetTicksNS());
    while (!s->quit) {
        events_pass(s, handle, owner);
        if (s->paused) {
            picture_show(s);
            SDL_WaitEventTimeout(NULL, 50);
            continue;
        }
        int64_t now = (int64_t)SDL_GetTicksNS();
        int steps = pace_steps(&s->pace, now, s->vsync && s->pace.interval > NOT_WAITING);
        s->doubled += !steps;
        s->skipped += steps > 1 ? (unsigned)steps - 1 : 0;
        s->shown++;
        if (steps)
            play(s, steps);
        if (steps || s->vsync)
            picture_show(s);
        if (step)
            step(owner);
        now = (int64_t)SDL_GetTicksNS();
        if ((!s->vsync || s->pace.interval <= NOT_WAITING) && s->pace.due > now)
            SDL_DelayPrecise((Uint64)(s->pace.due - now));
    }
}

void session_close(session *s)
{
    speaker_close(&s->speaker);
    SDL_DestroyTexture(s->texture);
    SDL_DestroyRenderer(s->renderer);
    SDL_DestroyWindow(s->window);
    SDL_free(s->file);
    free(s->engine);
}
