/* Hyper Dimension HD sur ordinateur : une fenêtre, le son, le clavier et les manettes autour du moteur.
 *
 *   hyper_dimension [ROM] [--reglages FICHIER] [--images N] [--mesures] [--graphismes MODE] [--paquet FICHIER]
 *
 * --graphismes : classic, hd ou hd_carre. --paquet : images HD. Ces deux choix passent avant le fichier de réglages. --images : s'arrête après N images. --mesures : écrit à la fin le rythme tenu, pour les essais.
 */
#include "preferences.h"

#include <SDL3/SDL_main.h>
#include <stdlib.h>
#include <string.h>

enum { WINDOW_SCALE = 3 };

typedef struct {
    settings settings;
    session game;
} app;

/* --- Départ */

static bool fail(app *a, const char *text)
{
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hyper Dimension HD", text, a->game.window);
    return false;
}

static bool rom_open(app *a, const char *path)
{
    const char *problem = *path ? session_load(&a->game, path)
        : "Aucune ROM indiquée.\n\nLancez le programme avec le chemin de votre ROM japonaise, ou écrivez-le dans le fichier de réglages.";
    return !problem || fail(a, problem);
}

static bool window_open(app *a)
{
    int width = PPU_WIDTH * WINDOW_SCALE, height = PPU_HEIGHT * WINDOW_SCALE;
    if (a->settings.shape == SHAPE_TV)
        width = (int)((float)height * TV_RATIO(PPU_WIDTH));
    if (a->settings.wide && a->settings.graphics != GRAPHICS_CLASSIC)
        width = width * PPU_WIDE / PPU_WIDTH;
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (a->settings.fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    if (!session_window(&a->game, width, height, flags, a->settings.vsync))
        return fail(a, SDL_GetError());
    a->game.shape = a->settings.shape;
    const char *problem = *a->settings.pack ? session_pack(&a->game, a->settings.pack) : NULL;
    if (problem)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Images HD refusées : %s", problem);
    a->game.wide = a->settings.wide;
    a->game.forms = a->settings.forms;
    if (!session_graphics(&a->game, a->settings.graphics))
        return fail(a, SDL_GetError());
    a->game.controls = &a->settings.controls;
    if (a->settings.fullscreen)
        SDL_HideCursor();
    return true;
}

/* --- Commandes du programme */

static void pause_set(app *a, bool paused)
{
    session_pause(&a->game, paused);
    SDL_SetWindowTitle(a->game.window, paused ? "Hyper Dimension HD (pause)" : "Hyper Dimension HD");
}

static void fullscreen_set(app *a, bool fullscreen)
{
    a->settings.fullscreen = fullscreen;
    SDL_SetWindowFullscreen(a->game.window, fullscreen);
    (fullscreen ? SDL_HideCursor : SDL_ShowCursor)();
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
        a->game.shape = a->game.shape == SHAPE_TV ? SHAPE_SQUARE : SHAPE_TV;
    else if (key->key == SDLK_F7)
        session_graphics(&a->game, (a->game.graphics + 1) % GRAPHICS_COUNT);
    else if (key->key == SDLK_F6)
        session_wide(&a->game, !a->game.wide);
    else if (key->key == SDLK_P || key->key == SDLK_PAUSE)
        pause_set(a, !a->game.paused);
    else if (key->key == SDLK_R && control)
        session_restart(&a->game);
    else if (key->key == SDLK_Q && control)
        a->game.quit = true;
    else
        return false;
    return true;
}

static void event_handle(void *owner, const SDL_Event *event)
{
    app *a = owner;
    if (event->type == SDL_EVENT_QUIT)
        a->game.quit = true;
    else if (event->type != SDL_EVENT_KEY_DOWN || event->key.repeat || !key_handle(a, &event->key))
        controls_event(&a->settings.controls, event);
}

/* --- Marche */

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
    const char *rom = NULL, *path = NULL, *graphics = NULL, *pack = NULL;
    char buffer[1024];
    bool measure = false, wrong = false;
    for (int i = 1; i < argc; i++) {
        bool more = i + 1 < argc;
        if (!strcmp(argv[i], "--reglages") && more)
            path = argv[++i];
        else if (!strcmp(argv[i], "--images") && more)
            a.game.last = strtoull(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--mesures"))
            measure = true;
        else if (!strcmp(argv[i], "--graphismes") && more && graphics_named(argv[i + 1]) != GRAPHICS_COUNT)
            graphics = argv[++i];
        else if (!strcmp(argv[i], "--paquet") && more)
            pack = argv[++i];
        else if (argv[i][0] != '-' && !rom)
            rom = argv[i];
        else
            wrong = true;
    }
    if (wrong) {
        SDL_Log("usage : hyper_dimension [ROM] [--reglages FICHIER] [--images N] [--mesures] [--graphismes MODE] [--paquet FICHIER]");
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
    if (graphics)
        a.settings.graphics = graphics_named(graphics);
    if (pack)
        SDL_strlcpy(a.settings.pack, pack, sizeof a.settings.pack);
    rom = rom ? rom : *a.settings.rom ? a.settings.rom : SDL_getenv("HDHD_ROM");
    bool ready = rom_open(&a, rom ? rom : "") && window_open(&a);
    if (ready) {
        /* Sans carte son, le jeu marche quand même. */
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !speaker_open(&a.game.speaker, SOUND_RATE, a.settings.volume))
            SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Pas de son : %s", SDL_GetError());
        Uint64 start = SDL_GetTicksNS();
        session_run(&a.game, event_handle, NULL, &a);
        double seconds = (double)(SDL_GetTicksNS() - start) / 1e9;
        if (measure)
            SDL_Log("images %u, par seconde %.3f, affichages %u, répétés %u, sautées %u, synchro %d, coupures du son %u, réserve %.0f sur %d, moteur %.2f ms",
                    a.game.played, a.game.played / seconds, a.game.shown, a.game.doubled, a.game.skipped, a.game.vsync, a.game.speaker.gaps,
                    (double)a.game.speaker.held, a.game.speaker.target,
                    (double)a.game.working / 1e6 / SDL_max(1, a.game.played));
    }
    controls_close(&a.settings.controls);
    session_close(&a.game);
    SDL_Quit();
    return ready ? 0 : 1;
}
