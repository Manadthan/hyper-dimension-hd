/* Version de bureau, sans écran ni ROM : rythme, manettes virtuelles, réglages. */
#include "crew.h"
#include "engine.h"
#include "pace.h"
#include "preferences.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)

/* --- Rythme */

typedef struct { double rate; int doubled, skipped; } course;

/* Deux minutes devant un écran donné, dont les rafraîchissements tombent à `jitter` ns près. Les dix premières secondes ne comptent pas. */
static course watch(double refresh, int jitter, int follow)
{
    pace p;
    course c = { 0, 0, 0 };
    srand(1);
    pace_start(&p, 0);
    int64_t end = 120000000000, from = 10000000000;
    int images = 0;
    for (int i = 1;; i++) {
        int64_t now = (int64_t)(i * 1e9 / refresh) + (jitter ? rand() % (2 * jitter) - jitter : 0);
        if (now > end)
            break;
        int steps = pace_steps(&p, now, follow);
        if (now < from)
            continue;
        images += steps;
        c.doubled += !steps;
        c.skipped += steps > 1;
    }
    c.rate = images / ((double)(end - from) / 1e9);
    return c;
}

static bool near(double value, double wanted, double margin) { return value > wanted - margin && value < wanted + margin; }

static void test_pace(void)
{
    static const double CLOSE[] = { 59.94, 60, 60.1, 60.2 };
    for (int i = 0; i < 4; i++) {                  /* écrans de 60 Hz : une image par rafraîchissement */
        course c = watch(CLOSE[i], 2000000, 1);
        CHECK(!c.doubled && !c.skipped && near(c.rate, CLOSE[i], 0.02));
    }
    course c = watch(120, 1000000, 1);             /* une image tous les deux rafraîchissements, exactement */
    CHECK(near(c.rate, 60, 0.02) && !c.skipped && abs(c.doubled - 6600) <= 2);
    c = watch(144, 1000000, 1);
    CHECK(near(c.rate, 60.1, 0.1) && !c.skipped);
    c = watch(50, 0, 1);                           /* écran trop lent : des images sautent, le jeu garde sa vitesse */
    CHECK(near(c.rate, 60.1, 0.25) && c.skipped > 1000);
    c = watch(1000, 0, 0);                         /* sans écran : l'horloge de la console */
    CHECK(near(c.rate, 21477270.0 / 357366, 0.02));
}

static void test_stall(void)
{
    pace p;
    pace_start(&p, 0);
    CHECK(pace_steps(&p, 0, 0) == 1);
    CHECK(pace_steps(&p, 50000000, 0) == 3);       /* petit retard : rattrapé */
    CHECK(pace_steps(&p, 5000000000, 0) == 1);     /* ordinateur en veille : non */
}

/* --- Commandes */

static void events_pass(controls *c)
{
    SDL_Event event;
    SDL_UpdateGamepads();
    while (SDL_PollEvent(&event))
        controls_event(c, &event);
}

static SDL_JoystickID pad_attach(SDL_Joystick **joystick)
{
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
    *joystick = SDL_OpenJoystick(id);
    /* Au repos, une gâchette est à l'extrémité basse. */
    SDL_SetJoystickVirtualAxis(*joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    SDL_SetJoystickVirtualAxis(*joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    return id;
}

static void test_pads(void)
{
    controls c;
    controls_init(&c);
    SDL_Joystick *one, *two, *three;
    SDL_JoystickID first = pad_attach(&one);
    pad_attach(&two);
    SDL_JoystickID last = pad_attach(&three);
    events_pass(&c);
    CHECK(c.pads[0] && c.pads[1]);
    CHECK(!controls_read(&c, 0) && !controls_read(&c, 1));

    for (int i = 0; i < PAD_BUTTONS; i++) {        /* chaque bouton, seul, pour le premier joueur seulement */
        SDL_SetJoystickVirtualButton(one, c.buttons[i], true);
        events_pass(&c);
        CHECK(controls_read(&c, 0) == PAD_BITS[i] && !controls_read(&c, 1));
        SDL_SetJoystickVirtualButton(one, c.buttons[i], false);
        events_pass(&c);
        CHECK(!controls_read(&c, 0));
    }

    SDL_SetJoystickVirtualButton(two, SDL_GAMEPAD_BUTTON_SOUTH, true);     /* appui plus court qu'une image */
    SDL_UpdateGamepads();
    SDL_SetJoystickVirtualButton(two, SDL_GAMEPAD_BUTTON_SOUTH, false);
    events_pass(&c);
    CHECK(controls_read(&c, 1) == PAD_B);
    CHECK(!controls_read(&c, 1));

    controls_swap(&c);                             /* A et B échangés : le bouton du bas devient A */
    SDL_SetJoystickVirtualButton(one, SDL_GAMEPAD_BUTTON_SOUTH, true);
    SDL_SetJoystickVirtualButton(one, SDL_GAMEPAD_BUTTON_NORTH, true);
    events_pass(&c);
    CHECK(controls_read(&c, 0) == (PAD_A | PAD_Y));
    SDL_SetJoystickVirtualButton(one, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_SetJoystickVirtualButton(one, SDL_GAMEPAD_BUTTON_NORTH, false);
    events_pass(&c);
    controls_read(&c, 0);
    controls_swap(&c);

    SDL_SetJoystickVirtualAxis(one, SDL_GAMEPAD_AXIS_LEFTX, 30000);
    SDL_SetJoystickVirtualAxis(one, SDL_GAMEPAD_AXIS_LEFTY, -30000);
    SDL_SetJoystickVirtualAxis(one, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
    events_pass(&c);
    CHECK(controls_read(&c, 0) == (PAD_RIGHT | PAD_UP | PAD_R));
    SDL_SetJoystickVirtualButton(one, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);  /* gauche et droite ensemble */
    events_pass(&c);
    CHECK(controls_read(&c, 0) == (PAD_UP | PAD_R));
    SDL_SetJoystickVirtualButton(one, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
    events_pass(&c);
    CHECK(controls_read(&c, 0) == PAD_R);

    SDL_CloseJoystick(one);                        /* débranchée : la troisième, en attente, prend sa place */
    SDL_DetachVirtualJoystick(first);
    events_pass(&c);
    CHECK(c.pads[0] && SDL_GetGamepadID(c.pads[0]) == last);
    SDL_SetJoystickVirtualButton(three, SDL_GAMEPAD_BUTTON_START, true);
    events_pass(&c);
    CHECK(controls_read(&c, 0) == PAD_START);
    SDL_CloseJoystick(two);
    SDL_CloseJoystick(three);
    controls_close(&c);
}

/* Gâchettes sans course, choix des boutons et boutons à l'écran. */
static void test_choice(void)
{
    enum { A = 4, B, X, Y, L, R };
    controls c;
    char origin[96], text[96];
    SDL_Joystick *pad;
    controls_init(&c);
    controls_android(&c);
    SDL_JoystickID id = pad_attach(&pad);
    events_pass(&c);
    controls_read(&c, 0);
    controls_write(&c, origin, sizeof origin);

    SDL_Event raw = { .jbutton = { .type = SDL_EVENT_JOYSTICK_BUTTON_DOWN, .which = id, .button = 15 } };
    CHECK(controls_input(&c, &raw) == INPUT_TRIGGER);
    controls_event(&c, &raw);                      /* L2 sans course, appui plus court qu'une image */
    CHECK(controls_read(&c, 0) == PAD_L && !controls_read(&c, 0));
    SDL_SetJoystickVirtualButton(pad, 16, true);   /* R2 sans course, tenu */
    events_pass(&c);
    controls_read(&c, 0);
    CHECK(controls_read(&c, 0) == PAD_R);
    SDL_SetJoystickVirtualButton(pad, 16, false);
    events_pass(&c);
    CHECK(!controls_read(&c, 0));

    controls_assign(&c, A, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);              /* L1 devient A, et L prend le bouton de droite */
    controls_assign(&c, X, INPUT_TRIGGER + 1);                             /* R2 devient X ; R garde R1 */
    CHECK(c.buttons[A] == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER && c.buttons[L] == SDL_GAMEPAD_BUTTON_EAST);
    SDL_SetJoystickVirtualButton(pad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true);
    SDL_SetJoystickVirtualAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
    events_pass(&c);
    CHECK(controls_read(&c, 0) == (PAD_A | PAD_X));
    controls_write(&c, text, sizeof text);
    controls_default(&c);
    CHECK(controls_read(&c, 0) == (PAD_L | PAD_R));
    CHECK(controls_restore(&c, text) && c.buttons[A] == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER && c.triggers[1] == X);
    CHECK(!controls_restore(&c, "") && !controls_restore(&c, "1,2,3") && !controls_restore(&c, "99,1,2,3,4,5,6,7,8,9,10,11,8,9"));
    CHECK(!controls_restore(&c, "0,1,2,3,4,5,6,7,8,9,10,11,8,12") && !controls_restore(&c, "0,1,2,3,4,5,6,7,8,9,10,11,8,9,1"));
    CHECK(c.buttons[A] == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    controls_assign(&c, A, SDL_GAMEPAD_BUTTON_LEFT_STICK);                 /* un bouton libre : rien à échanger */
    CHECK(c.buttons[A] == SDL_GAMEPAD_BUTTON_LEFT_STICK && c.buttons[L] == SDL_GAMEPAD_BUTTON_EAST);
    CHECK(controls_restore(&c, origin));
    SDL_CloseJoystick(pad);
    SDL_DetachVirtualJoystick(id);
    events_pass(&c);
    controls_read(&c, 0);

    controls_touch(&c, PAD_B | PAD_LEFT);
    CHECK(controls_read(&c, 0) == (PAD_B | PAD_LEFT) && controls_read(&c, 0) == (PAD_B | PAD_LEFT) && !controls_read(&c, 1));
    controls_touch(&c, 0);
    CHECK(!controls_read(&c, 0));
    controls_touch(&c, PAD_START);                 /* touché et relâché dans la même image */
    controls_touch(&c, 0);
    CHECK(controls_read(&c, 0) == PAD_START && !controls_read(&c, 0));
    controls_touch(&c, PAD_START);
    controls_touch(&c, 0);
    controls_forget(&c);
    CHECK(!controls_read(&c, 0));
    controls_close(&c);
}

static void test_short_key(void)
{
    controls c;
    controls_init(&c);
    SDL_Event key = { .key = { .type = SDL_EVENT_KEY_DOWN, .scancode = SDL_SCANCODE_KP_2 } };
    controls_event(&c, &key);
    CHECK(controls_read(&c, 1) == PAD_B && !controls_read(&c, 1) && !controls_read(&c, 0));
    key.key.repeat = true;
    controls_event(&c, &key);
    CHECK(!controls_read(&c, 1));
}

/* --- Réglages */

static void file_put(const char *path, const char *text)
{
    FILE *f = fopen(path, "w");
    CHECK(f);
    if (f) {
        fputs(text, f);
        fclose(f);
    }
}

static void test_settings(const char *path)
{
    settings made, read;
    remove(path);
    settings_init(&made);
    strcpy(made.rom, "/un dossier/ma #1 rom.sfc");
    made.volume = 40;
    made.shape = SHAPE_SQUARE;
    made.graphics = GRAPHICS_HD_SHARP;
    made.wide = true;
    strcpy(made.pack, "/dossier/a b.hdpack");
    made.controls.keys[0][4] = SDL_SCANCODE_SPACE;
    made.controls.buttons[4] = SDL_GAMEPAD_BUTTON_NORTH;
    made.forms = false;                            /* oui sans réglage */
    CHECK(settings_load(&made, path) == 0);        /* absent : écrit */
    settings_init(&read);
    CHECK(settings_load(&read, path) == 0);
    CHECK(!strcmp(read.rom, made.rom) && read.volume == 40 && read.shape == SHAPE_SQUARE && !read.fullscreen && read.vsync);
    CHECK(read.graphics == GRAPHICS_HD_SHARP && read.wide && !read.forms && !strcmp(read.pack, made.pack));
    CHECK(!memcmp(read.controls.keys, made.controls.keys, sizeof made.controls.keys));
    CHECK(!memcmp(read.controls.buttons, made.controls.buttons, sizeof made.controls.buttons));

    file_put(path, "graphismes = 3d\nvolume = 250\nimage = ronde\nclavier3.A = X\nclavier1.A = Touche\nmanette.B = gros\nrien\n\n# volume = 1\nvolume = 7 # bas\n"
                   "plein_ecran = oui\r\nclavier2.start = F1\n");
    settings_init(&read);
    CHECK(settings_load(&read, path) == 7);
    CHECK(read.volume == 7 && read.fullscreen && read.shape == SHAPE_TV && read.forms && read.controls.keys[1][10] == SDL_SCANCODE_F1);
    CHECK(read.controls.keys[0][4] == SDL_SCANCODE_D);
    remove(path);
    CHECK(settings_load(&read, "/dossier/absent/reglages.txt") == -1);
}

/* --- Travail partagé */

enum { SHARES = 14 };
typedef struct { int seen[SHARES], round; SDL_AtomicInt strays; } shared_job;

static void share_mark(void *owner, int share)
{
    shared_job *j = owner;
    if (j->seen[share]++ != j->round)
        SDL_AddAtomicInt(&j->strays, 1);
}

/* Chaque part une fois par tour, et toutes finies au retour. */
static void test_crew(void)
{
    static shared_job j;
    crew c;
    crew_open(&c, SHARES, share_mark, &j);
    for (j.round = 0; j.round < 50000; j.round++) {
        crew_run(&c);
        for (int i = 0; i < SHARES; i++)
            if (j.seen[i] != j.round + 1)
                SDL_AddAtomicInt(&j.strays, 1);
    }
    CHECK(SDL_GetAtomicInt(&j.strays) == 0);
    CHECK(c.count == SDL_min(CREW_HELPERS, SDL_GetNumLogicalCPUCores() - 1));
    crew_close(&c);
    memset(&j, 0, sizeof j);
    crew_open(&c, SHARES, share_mark, &j);
    crew_close(&c);                                /* fermer sans avoir rien fait */
    crew_close(&c);
}

int main(void)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetLogPriorities(SDL_LOG_PRIORITY_CRITICAL);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        printf("%s\n", SDL_GetError());
        return 1;
    }
    test_pace();
    test_crew();
    test_stall();
    test_pads();
    test_choice();
    test_short_key();
    test_settings("desktop_unit_reglages.txt");
    SDL_Quit();
    printf(failures ? "%d échecs\n" : "version de bureau : tout est juste\n", failures);
    return failures != 0;
}
