/* Hyper Dimension HD sur Android : la partie, lancée par GameActivity, et ce que son menu lui demande.
 *
 * Arguments, dans l'ordre : ROM, image (tele ou carre), volume, boutons (ce qu'écrit controls_write, `echange`, ou rien), graphismes
 * (GRAPHICS_NAMES), format (large ou 4/3), transformations (oui ou non).
 */
#include "session.h"

#include <SDL3/SDL_main.h>
#include <jni.h>
#include <stdlib.h>
#include <string.h>

/* Demandes du menu, dans l'ordre de GameActivity.kt. Le menu est dans un autre fil : elles passent par la file d'événements. */
enum { ASK_PAUSE, ASK_RESTART, ASK_SHAPE, ASK_VOLUME, ASK_SWAP, ASK_QUIT, ASK_TOUCH, ASK_CAPTURE, ASK_DEFAULT, ASK_GRAPHICS, ASK_WIDE, ASK_FORMS };

typedef struct {
    session game;
    controls controls;
    int capture;                                   /* commande dont on choisit le bouton, place dans PAD_NAMES ; -1 : aucune */
    /* Dernier passage du rythme, et compteurs à cet instant. */
    uint64_t from;
    unsigned played, doubled, skipped, gaps;
    uint64_t working;
} app;

static SDL_Mutex *report_lock;
static char report[512], buttons[96];              /* ce que lit le menu, sous ce verrou */
static int captures;                               /* boutons choisis depuis le lancement */

static void buttons_tell(app *a, bool captured)
{
    SDL_LockMutex(report_lock);
    controls_write(&a->controls, buttons, sizeof buttons);
    captures += captured;
    SDL_UnlockMutex(report_lock);
}

/* `places` : un bit par commande touchée à l'écran, dans l'ordre de PAD_NAMES. */
static void touch_set(app *a, int places)
{
    int state = 0;
    for (int i = 0; i < PAD_BUTTONS; i++)
        state |= places >> i & 1 ? PAD_BITS[i] : 0;
    controls_touch(&a->controls, (uint16_t)state);
}

static void pause_set(app *a, bool paused)
{
    controls_forget(&a->controls);                 /* les appuis faits dans le menu ne sont pas pour le jeu */
    session_pause(&a->game, paused);
}

/* La croix reste la croix : ses quatre directions ne se choisissent pas. */
static bool capture_step(app *a, const SDL_Event *event)
{
    int input = controls_input(&a->controls, event);
    if (a->capture < 0 || input < 0 || (input >= SDL_GAMEPAD_BUTTON_DPAD_UP && input <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT))
        return false;
    controls_assign(&a->controls, a->capture, input);
    a->capture = -1;
    buttons_tell(a, true);
    return true;
}

static void ask_handle(app *a, int what, int value)
{
    switch (what) {
    case ASK_PAUSE: pause_set(a, value); break;
    case ASK_RESTART: session_restart(&a->game); break;
    case ASK_SHAPE: a->game.shape = value ? SHAPE_SQUARE : SHAPE_TV; break;
    case ASK_VOLUME: speaker_volume(&a->game.speaker, value); break;
    case ASK_SWAP: controls_swap(&a->controls); buttons_tell(a, false); break;
    case ASK_TOUCH: touch_set(a, value); break;
    case ASK_CAPTURE: a->capture = value; break;
    case ASK_DEFAULT: controls_default(&a->controls); buttons_tell(a, false); break;
    case ASK_GRAPHICS: session_graphics(&a->game, (graphics_mode)value); break;
    case ASK_WIDE: session_wide(&a->game, value); break;
    case ASK_FORMS: session_forms(&a->game, value); break;
    case ASK_QUIT: a->game.quit = true; break;
    default: break;
    }
}

static void report_start(app *a)
{
    a->from = SDL_GetTicksNS();
    a->played = a->game.played;
    a->doubled = a->game.doubled;
    a->skipped = a->game.skipped;
    a->gaps = a->game.speaker.gaps;
    a->working = a->game.working;
    a->game.longest = 0;
}

/* Le rythme des dernières secondes, que le menu affiche. */
static void report_step(void *owner)
{
    app *a = owner;
    enum { PERIOD = 5 };
    uint64_t spent = SDL_GetTicksNS() - a->from;
    unsigned played = a->game.played - a->played;
    if (spent < PERIOD * SDL_NS_PER_SECOND || !played)
        return;
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(a->game.window));
    SDL_LockMutex(report_lock);
    SDL_snprintf(report, sizeof report,
                 "%.2f images par seconde, %u répétées, %u sautées\nmoteur : %.2f ms par image, %.2f au plus\n"
                 "son : %u coupures, réserve %.0f ms\nécran : %d × %d, %.1f Hz, %s\ngraphismes : %s%s\nmanettes : %s ; %s",
                 (double)played * 1e9 / (double)spent, a->game.doubled - a->doubled, a->game.skipped - a->skipped,
                 (double)(a->game.working - a->working) / 1e6 / played, (double)a->game.longest / 1e6, a->game.speaker.gaps - a->gaps,
                 (double)a->game.speaker.held * 1000 / (double)SOUND_RATE, mode ? mode->w : 0, mode ? mode->h : 0,
                 mode ? (double)mode->refresh_rate : 0, SDL_GetRendererName(a->game.renderer), GRAPHICS_NAMES[a->game.graphics], session_width(&a->game) > PPU_WIDTH ? ", 16/9" : "",
                 a->controls.pads[0] ? SDL_GetGamepadName(a->controls.pads[0]) : "aucune",
                 a->controls.pads[1] ? SDL_GetGamepadName(a->controls.pads[1]) : "aucune");
    SDL_UnlockMutex(report_lock);
    SDL_Log("%s", report);
    report_start(a);
}

static void event_handle(void *owner, const SDL_Event *event)
{
    app *a = owner;
    if (event->type == SDL_EVENT_QUIT)
        a->game.quit = true;
    else if (event->type == SDL_EVENT_USER)
        ask_handle(a, event->user.code, (int)(intptr_t)event->user.data1);
    else if (!capture_step(a, event))
        controls_event(&a->controls, event);
    if ((event->type == SDL_EVENT_USER && event->user.code != ASK_TOUCH) || event->type == SDL_EVENT_DID_ENTER_FOREGROUND)
        report_start(a);                           /* le temps passé en pause ne compte pas */
}

static const char *start(app *a, char **argv)
{
    const char *problem = session_load(&a->game, argv[1]);
    if (problem)
        return problem;
    a->game.controls = &a->controls;
    a->game.shape = strcmp(argv[2], "carre") ? SHAPE_TV : SHAPE_SQUARE;
    if (!session_window(&a->game, 1280, 720, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY, true))
        return SDL_GetError();
    problem = session_pack(&a->game, "dessins.hdpack");            /* dans l'APK */
    if (problem)
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Dessins HD refusés : %s", problem);
    a->game.wide = !strcmp(argv[6], "large");
    a->game.forms = !strcmp(argv[7], "oui");
    graphics_mode graphics = graphics_named(argv[5]);
    if (graphics != GRAPHICS_COUNT && !session_graphics(&a->game, graphics))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Pas de mode HD : %s", SDL_GetError());
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !speaker_open(&a->game.speaker, SOUND_RATE, atoi(argv[3])))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Pas de son : %s", SDL_GetError());
    return NULL;
}

int main(int argc, char **argv)
{
    app a = { .capture = -1 };
    /* Plusieurs parties dans un même processus : sinon SDL l'arrête au lancement de la suivante. Rien ne doit donc rester ici dans une variable statique. */
    SDL_SetHint(SDL_HINT_ANDROID_ALLOW_RECREATE_ACTIVITY, "1");
    /* La manette est aussi lue pendant que le menu est devant : un bouton relâché là ne doit pas rester appuyé dans le jeu. */
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    if (argc != 8 || !SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
        return 1;
    if (!report_lock)
        report_lock = SDL_CreateMutex();
    report[0] = '\0';
    controls_init(&a.controls);
    controls_android(&a.controls);
    if (!strcmp(argv[4], "echange"))               /* réglage de la version 0.1 */
        controls_swap(&a.controls);
    else if (*argv[4] && !controls_restore(&a.controls, argv[4]))
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Boutons illisibles : %s", argv[4]);
    buttons_tell(&a, false);
    const char *problem = start(&a, argv);
    if (problem)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hyper Dimension HD", problem, a.game.window);
    else {
        report_start(&a);
        session_run(&a.game, event_handle, report_step, &a);
    }
    controls_close(&a.controls);
    session_close(&a.game);
    SDL_Quit();
    return 0;
}

/* --- Appels de Kotlin */

JNIEXPORT void JNICALL Java_org_hyperdimension_hd_Native_ask(JNIEnv *env, jobject self, jint what, jint value)
{
    (void)env;
    (void)self;
    SDL_Event event = { .user = { .type = SDL_EVENT_USER, .code = what, .data1 = (void *)(intptr_t)value } };
    SDL_PushEvent(&event);
}

static jstring text_give(JNIEnv *env, const char *text)
{
    char copy[sizeof report];
    SDL_LockMutex(report_lock);
    SDL_strlcpy(copy, text, sizeof copy);
    SDL_UnlockMutex(report_lock);
    return (*env)->NewStringUTF(env, copy);
}

JNIEXPORT jstring JNICALL Java_org_hyperdimension_hd_Native_report(JNIEnv *env, jobject self)
{
    (void)self;
    return text_give(env, report);
}

JNIEXPORT jstring JNICALL Java_org_hyperdimension_hd_Native_buttons(JNIEnv *env, jobject self)
{
    (void)self;
    return text_give(env, buttons);
}

JNIEXPORT jint JNICALL Java_org_hyperdimension_hd_Native_captures(JNIEnv *env, jobject self)
{
    (void)env;
    (void)self;
    SDL_LockMutex(report_lock);
    int count = captures;
    SDL_UnlockMutex(report_lock);
    return count;
}

/* Place de la ROM dans le contenu d'un fichier, ou -1 si ce n'est pas celle qu'il faut. */
JNIEXPORT jint JNICALL Java_org_hyperdimension_hd_Native_romHeader(JNIEnv *env, jobject self, jbyteArray file)
{
    (void)self;
    size_t size = (size_t)(*env)->GetArrayLength(env, file), header = rom_header(size);
    jbyte *data = (*env)->GetByteArrayElements(env, file, NULL);
    bool known = data && engine_knows((const uint8_t *)data + header, (uint32_t)(size - header));
    if (data)
        (*env)->ReleaseByteArrayElements(env, file, data, JNI_ABORT);
    return known ? (jint)header : -1;
}
