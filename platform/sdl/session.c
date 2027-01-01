#include "session.h"

#include <stdlib.h>
#include <string.h>

const char *const GRAPHICS_NAMES[GRAPHICS_COUNT] = { "classic", "hd", "hd_carre" };

graphics_mode graphics_named(const char *name)
{
    graphics_mode mode = GRAPHICS_CLASSIC;
    while (mode < GRAPHICS_COUNT && strcmp(name, GRAPHICS_NAMES[mode]))
        mode++;
    return mode;
}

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
    bool hd = s->graphics != GRAPHICS_CLASSIC;
    s->texture = SDL_CreateTexture(s->renderer, hd ? SDL_PIXELFORMAT_XRGB8888 : SDL_PIXELFORMAT_XBGR1555, SDL_TEXTUREACCESS_STREAMING,
                                   hd ? session_width(s) * CANVAS_SCALE : PPU_WIDTH, hd ? CANVAS_HEIGHT : PPU_HEIGHT);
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

int session_width(const session *s)
{
    return s->wide && s->graphics != GRAPHICS_CLASSIC ? PPU_WIDE : PPU_WIDTH;
}

static SDL_FRect picture_place(const session *s)
{
    int width, height, points = session_width(s);
    SDL_GetCurrentRenderOutputSize(s->renderer, &width, &height);
    SDL_FRect place;
    if (s->shape == SHAPE_SQUARE) {
        int scale = SDL_max(1, SDL_min(width / points, height / PPU_HEIGHT));
        place.w = (float)(points * scale);
        place.h = (float)(PPU_HEIGHT * scale);
    } else {
        place.h = SDL_roundf(SDL_min((float)height, (float)width / TV_RATIO(points)));
        place.w = SDL_min((float)width, SDL_roundf(place.h * TV_RATIO(points)));
    }
    place.x = SDL_floorf(((float)width - place.w) / 2);
    place.y = SDL_floorf(((float)height - place.h) / 2);
    return place;
}

static void picture_send(session *s)
{
    if (s->graphics != GRAPHICS_CLASSIC) {
        SDL_UpdateTexture(s->texture, NULL, s->big, session_width(s) * CANVAS_SCALE * (int)sizeof *s->big);
        return;
    }
    SDL_UpdateTexture(s->texture, NULL, s->engine->picture, PPU_WIDTH * (int)sizeof *s->engine->picture);
}

static void picture_show(session *s)
{
    SDL_FRect place = picture_place(s);
    /* PIXELART : des points nets, même quand l'agrandissement n'est pas entier. Une image plus grande que sa place est lissée. */
    bool smaller = place.h < (float)s->texture->h;
    SDL_SetTextureScaleMode(s->texture, smaller ? SDL_SCALEMODE_LINEAR : s->shape == SHAPE_SQUARE && s->graphics == GRAPHICS_CLASSIC ? SDL_SCALEMODE_NEAREST
                                                                                                         : SDL_SCALEMODE_PIXELART);
    SDL_SetRenderDrawColor(s->renderer, 0, 0, 0, 255);
    SDL_RenderClear(s->renderer);
    SDL_RenderTexture(s->renderer, s->texture, NULL, &place);
    SDL_RenderPresent(s->renderer);
}

/* --- Mode HD */

enum { BANDS = 14 };                               /* de seize lignes : assez pour qu'un cœur lent ne fasse attendre qu'un peu */

static void band_paint(void *owner, int band)
{
    const session *s = owner;
    canvas_paint(s->canvas, (unsigned)band * PPU_HEIGHT / BANDS, (unsigned)(band + 1) * PPU_HEIGHT / BANDS, s->big);
}

static void forms_attach(session *s)
{
    bool open = s->forms && s->graphics != GRAPHICS_CLASSIC;
    forms_set(&s->engine->forms, open ? s->pack.forms : NULL, open ? s->pack.form_count : 0);
}

static void canvas_attach(session *s)
{
    bool hd = s->graphics != GRAPHICS_CLASSIC;
    forms_attach(s);
    s->engine->painter = hd ? canvas_take : NULL;
    s->engine->painter_owner = s->canvas;
    if (hd)
        canvas_init(s->canvas, &s->engine->m, &s->engine->shown, s->pack.count || s->pack.form_count ? &s->pack : NULL,
                    (canvas_options){ .smooth = s->graphics == GRAPHICS_HD, .fine = true, .wide = s->wide });
}

const char *session_pack(session *s, const char *path)
{
    size_t size;
    s->pack_file = SDL_LoadFile(path, &size);
    return s->pack_file ? pack_open(&s->pack, s->pack_file, size) : "fichier introuvable ou illisible";
}

bool session_graphics(session *s, graphics_mode mode)
{
    graphics_mode last = s->graphics;
    if (mode != GRAPHICS_CLASSIC && !s->canvas) {
        s->canvas = malloc(sizeof *s->canvas);
        s->big = calloc(CANVAS_WIDE * CANVAS_HEIGHT, sizeof *s->big);
        crew_open(&s->painters, BANDS, band_paint, s);
    }
    hd_ppu *ppu = malloc(sizeof *ppu);
    bool ready = ppu && (mode == GRAPHICS_CLASSIC || (s->canvas && s->big));
    if (ready) {
        s->graphics = mode;
        ready = texture_make(s);
        if (!ready) {
            s->graphics = last;
            texture_make(s);
        }
        canvas_attach(s);
        /* La même image dans l'autre mode, même en pause : la dessiner change des registres, qui sont remis. */
        *ppu = s->engine->ppu;
        engine_draw(s->engine);
        if (s->graphics != GRAPHICS_CLASSIC)
            crew_run(&s->painters);
        s->engine->ppu = *ppu;
        picture_send(s);
    }
    free(ppu);
    return ready;
}

bool session_wide(session *s, bool wide)
{
    bool last = s->wide;
    s->wide = wide;
    if (s->graphics == GRAPHICS_CLASSIC || session_graphics(s, s->graphics))
        return true;
    s->wide = last;
    session_graphics(s, s->graphics);
    return false;
}

void session_forms(session *s, bool forms)
{
    s->forms = forms;
    forms_attach(s);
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
    canvas_attach(s);
}

static void play(session *s, int steps)
{
    for (int i = 0; i < steps; i++) {
        uint16_t pads[PLAYERS] = { controls_read(s->controls, 0), controls_read(s->controls, 1) };
        uint64_t start = SDL_GetTicksNS();
        engine_step(s->engine, pads[0], pads[1]);
        if (s->graphics != GRAPHICS_CLASSIC && i == steps - 1)
            crew_run(&s->painters);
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
    crew_close(&s->painters);
    SDL_DestroyTexture(s->texture);
    SDL_DestroyRenderer(s->renderer);
    SDL_DestroyWindow(s->window);
    SDL_free(s->file);
    SDL_free(s->pack_file);
    free(s->canvas);
    free(s->big);
    free(s->engine);
}
