/* Hyper Dimension HD sur ordinateur : une fenêtre, le son, le clavier et les manettes autour du moteur.
 *
 *   hyper_dimension [ROM] [--reglages FICHIER] [--images N] [--mesures]
 *
 * --images : s'arrête après N images. --mesures : écrit à la fin le rythme tenu, pour les essais.
 */
#include "engine.h"
#include "pace.h"
#include "preferences.h"
#include "speaker.h"

#include <SDL3/SDL_main.h>
#include <stdlib.h>
#include <string.h>

enum { TV_WIDTH = PPU_WIDTH * 8, TV_HEIGHT = PPU_HEIGHT * 7, WINDOW_SCALE = 3 };

typedef struct {
    settings settings;
    hd_engine *engine;
    uint8_t *file, *rom;       /* la ROM commence après un éventuel en-tête de copieur */
    uint32_t rom_size;
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    speaker speaker;
    pace pace;
    bool paused, quit;
    bool vsync;
    /* Mesures */
    unsigned played, shown, doubled, skipped;
    unsigned long long last;   /* dernière image à jouer ; 0 : sans fin */
} app;

/* --- Départ */

static bool fail(app *a, const char *text)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hyper Dimension HD", text, a->window);
    return false;
}

static bool rom_open(app *a, const char *path)
{
    enum { COPIER_HEADER = 512 };
    size_t size;
    if (!*path)
        return fail(a, "Aucune ROM indiquée.\n\nLancez le programme avec le chemin de votre ROM japonaise, ou écrivez-le dans le fichier de réglages.");
    a->file = SDL_LoadFile(path, &size);
    if (!a->file)
        return fail(a, "La ROM indiquée est introuvable ou illisible.");
    size_t header = size % 1024 == COPIER_HEADER ? COPIER_HEADER : 0;
    a->rom = a->file + header;
    a->rom_size = (uint32_t)(size - header);
    a->engine = malloc(sizeof *a->engine);
    if (!a->engine || engine_init(a->engine, a->rom, a->rom_size) != ENGINE_OK)
        return fail(a, "Cette ROM n'est pas la version japonaise attendue de Dragon Ball Z: Hyper Dimension.");
    engine_boot(a->engine);
    return true;
}

static bool window_open(app *a)
{
    int width = PPU_WIDTH * WINDOW_SCALE, height = PPU_HEIGHT * WINDOW_SCALE;
    if (a->settings.shape == SHAPE_TV)
        width = height * TV_WIDTH / TV_HEIGHT;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (a->settings.fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    if (!SDL_CreateWindowAndRenderer("Hyper Dimension HD", width, height, flags, &a->window, &a->renderer))
        return fail(a, SDL_GetError());
    /* Les mots de la console ont déjà cet ordre : rouge dans les bits bas. */
    a->texture = SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_XBGR1555, SDL_TEXTUREACCESS_STREAMING, PPU_WIDTH, PPU_HEIGHT);
    if (!a->texture)
        return fail(a, SDL_GetError());
    SDL_SetWindowMinimumSize(a->window, PPU_WIDTH, PPU_HEIGHT);
    a->vsync = a->settings.vsync && SDL_SetRenderVSync(a->renderer, 1);
    if (a->settings.fullscreen)
        SDL_HideCursor();
    return true;
}

/* --- Image */

static SDL_FRect picture_place(const app *a)
{
    int width, height;
    SDL_GetCurrentRenderOutputSize(a->renderer, &width, &height);
    SDL_FRect place;
    if (a->settings.shape == SHAPE_SQUARE) {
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

static void picture_show(app *a)
{
    SDL_FRect place = picture_place(a);
    /* PIXELART : des points nets, même quand l'agrandissement n'est pas entier. */
    SDL_SetTextureScaleMode(a->texture, a->settings.shape == SHAPE_SQUARE ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_PIXELART);
    SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 255);
    SDL_RenderClear(a->renderer);
    SDL_RenderTexture(a->renderer, a->texture, NULL, &place);
    SDL_RenderPresent(a->renderer);
}

/* --- Commandes du programme */

static void pause_set(app *a, bool paused)
{
    a->paused = paused;
    speaker_pause(&a->speaker, paused);
    SDL_SetWindowTitle(a->window, paused ? "Hyper Dimension HD (pause)" : "Hyper Dimension HD");
    pace_start(&a->pace, (int64_t)SDL_GetTicksNS());
}

static void fullscreen_set(app *a, bool fullscreen)
{
    a->settings.fullscreen = fullscreen;
    SDL_SetWindowFullscreen(a->window, fullscreen);
    (fullscreen ? SDL_HideCursor : SDL_ShowCursor)();
}

static void restart(app *a)
{
    engine_init(a->engine, a->rom, a->rom_size);
    engine_boot(a->engine);
}

/* Vrai si la touche est pour le programme, pas pour le jeu. */
static bool key_handle(app *a, const SDL_KeyboardEvent *key)
{
    bool control = key->mod & SDL_KMOD_CTRL;
    if (key->key == SDLK_F11 || (key->key == SDLK_RETURN && key->mod & SDL_KMOD_ALT))
        fullscreen_set(a, !a->settings.fullscreen);
    else if (key->key == SDLK_ESCAPE && a->settings.fullscreen)
        fullscreen_set(a, false);
    else if (key->key == SDLK_F8)
        a->settings.shape = a->settings.shape == SHAPE_TV ? SHAPE_SQUARE : SHAPE_TV;
    else if (key->key == SDLK_P || key->key == SDLK_PAUSE)
        pause_set(a, !a->paused);
    else if (key->key == SDLK_R && control)
        restart(a);
    else if (key->key == SDLK_Q && control)
        a->quit = true;
    else
        return false;
    return true;
}

static void events_handle(app *a)
{
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT)
            a->quit = true;
        else if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat || !key_handle(a, &event.key))
            controls_event(&a->settings.controls, &event);
    }
}

/* --- Marche */

static void play(app *a, int steps)
{
    for (int i = 0; i < steps; i++) {
        engine_step(a->engine, controls_read(&a->settings.controls, 0), controls_read(&a->settings.controls, 1));
        speaker_play(&a->speaker, a->engine->samples, (int)a->engine->sample_count);
        a->quit |= ++a->played == a->last;
    }
    SDL_UpdateTexture(a->texture, NULL, a->engine->picture, PPU_WIDTH * (int)sizeof *a->engine->picture);
}

static void run(app *a)
{
    enum { NOT_WAITING = 2000000 };                /* ns : en dessous, l'affichage n'attend pas l'écran, par exemple fenêtre cachée */
    pace_start(&a->pace, (int64_t)SDL_GetTicksNS());
    while (!a->quit) {
        events_handle(a);
        if (a->paused) {
            picture_show(a);
            SDL_WaitEventTimeout(NULL, 50);
            continue;
        }
        int64_t now = (int64_t)SDL_GetTicksNS();
        int steps = pace_steps(&a->pace, now, a->vsync && a->pace.interval > NOT_WAITING);
        a->doubled += !steps;
        a->skipped += steps > 1 ? (unsigned)steps - 1 : 0;
        a->shown++;
        if (steps)
            play(a, steps);
        if (steps || a->vsync)
            picture_show(a);
        now = (int64_t)SDL_GetTicksNS();
        if (!a->vsync || a->pace.interval <= NOT_WAITING) {
            if (a->pace.due > now)
                SDL_DelayPrecise((Uint64)(a->pace.due - now));
        }
    }
}

/* Le fichier de réglages, s'il est créé, garde le chemin complet de la ROM donnée au premier lancement. */
static void rom_remember(settings *s, const char *rom)
{
    char *folder = rom[0] == '/' || strchr(rom, ':') ? NULL : SDL_GetCurrentDirectory();
    SDL_snprintf(s->rom, sizeof s->rom, "%s%s", folder ? folder : "", rom);
    SDL_free(folder);
}

static const char *settings_path(char *buffer, size_t size)
{
    char *folder = SDL_GetPrefPath(NULL, "hyper-dimension-hd");
    SDL_snprintf(buffer, size, "%sreglages.txt", folder ? folder : "");
    SDL_free(folder);
    return buffer;
}

int main(int argc, char **argv)
{
    static app a;
    const char *rom = NULL, *path = NULL;
    char buffer[1024];
    bool measure = false, wrong = false;
    for (int i = 1; i < argc; i++) {
        bool more = i + 1 < argc;
        if (!strcmp(argv[i], "--reglages") && more)
            path = argv[++i];
        else if (!strcmp(argv[i], "--images") && more)
            a.last = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--mesures"))
            measure = true;
        else if (argv[i][0] != '-' && !rom)
            rom = argv[i];
        else
            wrong = true;
    }
    if (wrong) {
        SDL_Log("usage : hyper_dimension [ROM] [--reglages FICHIER] [--images N] [--mesures]");
        return 2;
    }
    SDL_SetAppMetadata("Hyper Dimension HD", NULL, NULL);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", SDL_GetError());
        return 1;
    }
    path = path ? path : settings_path(buffer, sizeof buffer);
    settings_init(&a.settings);
    if (rom)
        rom_remember(&a.settings, rom);
    if (settings_load(&a.settings, path) < 0)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Réglages illisibles : %s", path);
    SDL_Log("Réglages : %s", path);
    rom = rom ? rom : *a.settings.rom ? a.settings.rom : SDL_getenv("HDHD_ROM");
    bool ready = rom_open(&a, rom ? rom : "") && window_open(&a);
    if (ready) {
        /* Sans carte son, le jeu marche quand même. */
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !speaker_open(&a.speaker, SOUND_RATE, a.settings.volume))
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Pas de son : %s", SDL_GetError());
        Uint64 start = SDL_GetTicksNS();
        run(&a);
        double seconds = (double)(SDL_GetTicksNS() - start) / 1e9;
        if (measure)
            SDL_Log("images %u, par seconde %.3f, affichages %u, répétés %u, sautées %u, synchro %d, coupures du son %u, réserve %.0f sur %d",
                    a.played, a.played / seconds, a.shown, a.doubled, a.skipped, a.vsync, a.speaker.gaps, (double)a.speaker.held, a.speaker.target);
    }
    speaker_close(&a.speaker);
    controls_close(&a.settings.controls);
    SDL_DestroyTexture(a.texture);
    SDL_DestroyRenderer(a.renderer);
    SDL_DestroyWindow(a.window);
    SDL_free(a.file);
    free(a.engine);
    SDL_Quit();
    return ready ? 0 : 1;
}
