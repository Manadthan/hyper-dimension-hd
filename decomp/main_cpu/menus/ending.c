#include "story.h"
#include "compression.h"
#include "dialogue.h"
#include "display.h"
#include "menu.h"
#include "menus.h"
#include "object_tools.h"
#include "palettes.h"
#include "sound.h"
#include "text_map.h"

typedef struct { uint16_t copy; uint8_t value; } display_value;

static void display_values(hd_machine *m, const display_value *values, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        display_set(m, values[i].copy, values[i].value);
}

static void words_clear(hd_machine *m, const uint16_t *places, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        hd_w16(m, places[i], 0);
}
#define WORDS_CLEAR(m, places) words_clear(m, places, sizeof places / sizeof *places)
#define DISPLAY_VALUES(m, values) display_values(m, values, sizeof values / sizeof *values)

static void maps_clear(hd_machine *m, uint32_t also)
{
    enum { SIZE = 0x2000 };
    for (uint32_t i = 0; i <= SIZE; i++) {         /* un octet de trop dans l'original */
        hd_w8(m, G_DECODED + i, 0);
        hd_w8(m, TEXT_MAP + i, 0);
        if (also)
            hd_w8(m, also + i, 0);
    }
    hd_w16(m, G_DECODED_SIZE, SIZE);
}

static bool dark(hd_machine *m)
{
    if (!(hd_r8(m, P_INIDISP) & 15))
        return true;
    hd_add8(m, P_INIDISP, -1);
    return false;
}

/* --- Fin : le disque de pierre de l'introduction, et les boules qui repartent */

/* $02:EF42 — S-CPU. L'original finit par une boucle vide, en $02:F089. */
void ending_setup(hd_machine *m)
{
    static const display_value FIRST[] = {
        { P_BGMODE, 9 }, { P_TM, 0x15 }, { P_TS, 2 }, { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x54 }, { P_BG2SC, 0x50 },
        { P_BG3SC, 0x58 }, { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_MOSAIC, 0 }, { P_HDMA, 0 }
    };
    static const uint16_t CLEARED[] = { M_TIME, M_FADE_PERIOD, M_STEP, 0x1A10, 0x1A16, ST_TIME };
    static const palette_place PALETTES[] = { { 0x39, 0 }, { 0x32, 0x100 } };
    enum { DISC = 0x03EFDA, DISC_SECOND = 0x03F5DA, LAST_SHADE = 0x05E0 }; /* couleurs de l'éclairage du disque, au plus clair */
    music_stop(m);
    DISPLAY_VALUES(m, FIRST);
    for (uint32_t i = 0; i < 6; i++)
        hd_w16(m, G_SCROLLS + i * 2, i >= 2);
    WORDS_CLEAR(m, CLEARED);
    hd_w8(m, G_UPLOAD_LATER, 0);
    for (uint32_t i = 0; i < 0x2000; i++)
        hd_w8(m, 0x6000 + i, 0);
    maps_clear(m, 0);
    vram_upload_7e8000(m, 0x3000);
    vram_upload_7e8000(m, 0x5000);
    tiles_load(m, 0x0383C0, 0x6000);
    tiles_load(m, 0x03909A, 0x0000);
    tiles_load(m, 0x03AC53, 0x5000);
    hd_copy(m, 0x7E2400, 0x00900D, 0x01C0);
    hd_copy(m, G_PALETTES + 0x20, DISC + LAST_SHADE, 0x20);
    hd_copy(m, G_PALETTES + 0x40, DISC_SECOND + LAST_SHADE, 0x20);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    dialogue_font_load(m);
    mode_ready(m);
}

/* $02:FD18, $02:FD35, $02:FD52, $02:FD6F, $02:FD8C, $02:FDA9, $02:FDC6 — S-CPU. Chaque boule refait à l'envers son chemin de
 * l'introduction, une fois la suivante assez loin. L'original l'affiche deux fois. */
void ball_return_step(hd_machine *m, unsigned number)
{
    static const uint8_t FOLLOWS[7] = { 0x80, 0x90, 0x90, 0x90, 0xA0, 0x80, 0 };
    uint32_t age = INTRO_BALL_AGES + number * 2;
    if ((number == 6 || hd_r16(m, age + 2) < FOLLOWS[number]) && hd_r16(m, age))
        hd_add16(m, age, -1);
    intro_ball_draw(m, number);
    intro_ball_draw(m, number);
}

/* $02:FCE1 — S-CPU. */
void balls_return(hd_machine *m)
{
    enum { SOUND_TIME = 0x1AE9, QUIET = 0x01C0 };
    for (unsigned number = 7; number-- > 0;)
        ball_return_step(m, number);
    if (hd_r16(m, M_TIME) < QUIET)
        return;
    hd_add8(m, SOUND_TIME, 1);
    if (!(hd_r8(m, SOUND_TIME) & 63))
        sound_effect_queue(m, SOUND_INTRO);
}

/* $02:F0A3 — S-CPU. */
static void ending_start(hd_machine *m)
{
    enum { BOX = 8, TEXT = 0x4A };
    intro_disc_window(m);
    dialogue_box_draw(m, BOX);
    dialogue_page_clear(m);
    hd_w16(m, D_TEXT, TEXT);
    step_next(m);
}

/* $02:F0FA — S-CPU. Le texte défile seul ; puis il s'efface, et le disque s'éteint. */
static void ending_text(hd_machine *m)
{
    static const uint8_t AGES[7] = { 0xD0, 0xC0, 0xD0, 0xD0, 0xD0, 0xE0, 0xC0 };
    enum { REST = 120 };
    dialogue_play(m);
    if (hd_r8(m, D_STATE) != DIALOGUE_DONE)
        return;
    hd_add8(m, ST_TIME, 1);
    if (hd_r8(m, ST_TIME) < REST)
        return;
    hd_w8(m, P_TM, 0x11);
    step_next(m);
    palette_script_start(m, 0, SCRIPT_ON | SCRIPT_BACK, 0x02FDDB);
    palette_script_start(m, 1, SCRIPT_ON | SCRIPT_BACK, 0x02FDE7);
    hd_w16(m, M_TIME, 0x90);
    for (uint32_t i = 0; i < 7; i++)
        hd_w16(m, INTRO_BALL_AGES + i * 2, AGES[i]);
}

/* $02:F161 — S-CPU. */
static void ending_balls(hd_machine *m)
{
    hd_add16(m, M_TIME, -1);
    if (hd_r16(m, M_TIME)) {
        balls_return(m);
        return;
    }
    hd_w16(m, M_TIME, 0x010B);
    hd_add16(m, M_STEP, 1);
}

/* $02:F08C — S-CPU. */
int ending_frame(hd_machine *m)
{
    palette_scripts_step(m);
    switch (hd_r8(m, M_STEP)) {
    case 0: ending_start(m); break;
    case 1: light_up_every(m, 2); break;
    case 2: ending_text(m); break;
    case 3: intro_balls_wait(m); break;
    case 4: ending_balls(m); break;
    case 5: return dark(m) ? MODE_CREDITS : NO_MODE;
    default: break;
    }
    return NO_MODE;
}

/* --- Dernier écran */

enum {
    E_IMAGE = 0x1A9F,          /* animation principale, une image toutes les deux trames */
    E_STAR_TIME = 0x1AD9,      /* apparition du premier motif, puis des deux autres */
    E_OTHERS_TIME = 0x1ADB,
    E_CLOCKS = 0x1ADD,         /* pour chacun des trois motifs, deux mots : ses deux animations */
    E_PLACE = 0x1A2C,          /* X et Y de l'image principale, 3 octets d'écart ; puis ceux des trois motifs */
    E_WAVE = 0x1AF5,
    X_TO_Y = 3, PLACE_SIZE = 6,
    IMAGE_LAST = 0x86, IMAGE_STARS = 0x74, STAR_DONE = 0x4C, OTHERS_DONE = 0xC0
};

/* $02:F18B — S-CPU. L'original finit par une boucle, en $02:F2EC, qui tire des nombres au hasard. */
void epilogue_setup(hd_machine *m)
{
    static const display_value FIRST[] = {
        { P_BGMODE, 9 }, { P_TM, 0x10 }, { P_TS, 2 }, { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x50 }, { P_BG2SC, 0x54 },
        { P_BG3SC, 0x58 }, { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_MOSAIC, 0 }, { P_HDMA, 0 }
    };
    static const uint16_t CLEARED[] = {
        G_SCROLLS, G_SCROLLS + 2, G_SCROLLS + 4, G_SCROLLS + 6, G_SCROLLS + 8, G_SCROLLS + 10, M_TIME, M_FADE_PERIOD, M_STEP, 0x1A10,
        0x1A16, E_IMAGE, E_STAR_TIME, E_OTHERS_TIME, E_CLOCKS, E_CLOCKS + 2, E_WAVE
    };
    static const uint8_t CLOCKS[4] = { 30, 30, 50, 50 };
    static const palette_place PALETTES[] = { { 0x2C, 0 } };
    enum { MUSIC = 0x12, WAVES = 0x7E2000 };
    music_change(m, MUSIC);
    DISPLAY_VALUES(m, FIRST);
    WORDS_CLEAR(m, CLEARED);
    hd_w8(m, G_UPLOAD_LATER, 0);
    for (uint32_t i = 0; i < 4; i++)
        hd_w16(m, E_CLOCKS + 4 + i * 2, CLOCKS[i]);
    maps_clear(m, WAVES);
    vram_upload_7e8000(m, 0x5000);
    tiles_load(m, 0x04B311, 0x0000);
    tiles_load(m, 0x05FDC3, 0x3000);
    tiles_load(m, 0x078000, 0x6000);
    tiles_load(m, 0x05F800, 0x5000);
    vram_upload_7e8000(m, 0x5400);
    tiles_load(m, 0x04FDDA, 0x5800);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    mode_ready(m);
}

/* $02:F48F — S-CPU. Ondulation, ligne par ligne, table $02:FEBE ; elle avance d'une ligne toutes les huit trames. */
void epilogue_wave(hd_machine *m)
{
    enum { LINES = 0x7E7600, COUNT = 0xE0 };
    uint32_t phase = hd_r16(m, E_WAVE);
    for (uint32_t i = 0; i < COUNT; i++)
        hd_w16(m, LINES + i * 2, hd_r16(m, 0x02FEBE + ((phase + i) & 0x3E)));
    if (!(hd_r8(m, G_FRAME) & 7))
        hd_add16(m, E_WAVE, 1);
}

static uint32_t place_at(unsigned pattern) { return E_PLACE + (pattern + 1) * PLACE_SIZE; }

/* Départ d'un motif : huit suites de trois places dans la table $02:FE24, toutes à la même adresse. */
static void place_pick(hd_machine *m, unsigned pattern, unsigned path, unsigned which)
{
    uint32_t from = 0x020000u | (uint16_t)(hd_r16(m, 0x02FE24 + path * 2) + which * 4);
    hd_w16(m, place_at(pattern), hd_r16(m, from));
    hd_w16(m, place_at(pattern) + X_TO_Y, hd_r16(m, from + 2));
}

/* $02:F4C4 — S-CPU. Les motifs descendent vers la gauche, et repartent d'ailleurs une fois sortis. */
void epilogue_stars_move(hd_machine *m)
{
    enum { BOTTOM = 0xF8, LEFT_EDGE = 0xFFF0 };
    static const uint8_t PERIODS[2] = { 0x54, 0xC8 };
    for (uint32_t i = 0; i < 6; i++) {
        uint32_t clock = E_CLOCKS + i * 2;
        hd_add16(m, clock, 1);
        if (hd_r16(m, clock) >= PERIODS[i & 1])
            hd_w16(m, clock, 0);
    }
    if (hd_r8(m, G_FRAME) & 7)
        return;
    for (unsigned pattern = 0; pattern < 3; pattern++) {
        hd_add16(m, place_at(pattern) + X_TO_Y, 1);
        hd_add16(m, place_at(pattern), -1);
    }
    for (unsigned pattern = 0; pattern < 3; pattern++) {
        if (hd_r16(m, place_at(pattern) + X_TO_Y) == BOTTOM || hd_r16(m, place_at(pattern)) == LEFT_EDGE)
            place_pick(m, pattern, hd_r8(m, G_RANDOM) & 7, 2 - pattern);
    }
}

typedef void (*sprite_drawer)(hd_machine *, const hd_sprite *);

static void image_draw(hd_machine *m, sprite_drawer draw, uint16_t image, uint32_t place)
{
    const hd_sprite sprite = {
        .image = 0x060000u | image, .flags = 0x30, .tiles = 0, .x = hd_r16(m, place), .y = hd_r16(m, place + X_TO_Y)
    };
    draw(m, &sprite);
}

static uint16_t image_of(const hd_machine *m, uint16_t images, uint32_t index)
{
    return hd_r16(m, 0x060000u | (uint16_t)(images + index * 2));
}

/* $02:F5E1 — S-CPU. */
void epilogue_draw(hd_machine *m)
{
    enum { STILL = 0xE794, IMAGES = 0xD76A, STAR = 0xD7F6, SECOND = 0xD81E, TURN = 0xD82A, SHINE = 0xD892 };
    uint16_t image = hd_r16(m, E_IMAGE), star = hd_r16(m, E_STAR_TIME), others = hd_r16(m, E_OTHERS_TIME);
    int step = hd_r8(m, M_STEP);
    if (hd_r16(m, E_PLACE + X_TO_Y))
        image_draw(m, sprite_draw_top, hd_r16(m, M_STEP) < 3 ? STILL : image_of(m, IMAGES, image / 2), E_PLACE);
    if (image < IMAGE_STARS)
        return;
    if (star != STAR_DONE)
        image_draw(m, sprite_draw, image_of(m, STAR, star / 4), place_at(0));
    if (step < 5 && star >= STAR_DONE) {
        image_draw(m, sprite_draw, image_of(m, SECOND, others / 4), place_at(1));
        image_draw(m, sprite_draw, image_of(m, TURN, others / 4), place_at(2));
    }
    for (unsigned pattern = 0; step >= 7 && pattern < 3; pattern++) {
        uint32_t clocks = E_CLOCKS + pattern * 4;
        image_draw(m, sprite_draw_top, image_of(m, SHINE, hd_r16(m, clocks) / 2u), place_at(pattern));
        image_draw(m, sprite_draw_top, image_of(m, TURN, hd_r16(m, clocks + 2) / 4u), place_at(pattern));
    }
}

/* $02:F324 — S-CPU. */
static void epilogue_start(hd_machine *m)
{
    static const uint8_t HEIGHTS[4] = { 0x50, 0x5F, 0x7F, 0x7F };
    for (uint32_t i = 0; i < 4; i++) {
        hd_w16(m, E_PLACE + i * PLACE_SIZE, 0x80);
        hd_w16(m, E_PLACE + i * PLACE_SIZE + X_TO_Y, HEIGHTS[i]);
    }
    step_next(m);
}

/* $02:F364 — S-CPU. */
static void epilogue_rise(hd_machine *m)
{
    enum { STAR_LOW = 0x7F };
    uint32_t star_y = place_at(0) + X_TO_Y;
    if (hd_r8(m, E_IMAGE) < IMAGE_LAST) {
        hd_add8(m, E_IMAGE, 1);
        if (hd_r8(m, star_y) < STAR_LOW)
            hd_add8(m, star_y, 2);
        return;
    }
    if (hd_r8(m, E_PLACE + X_TO_Y))
        hd_add8(m, E_PLACE + X_TO_Y, -2);
    if (hd_r8(m, E_STAR_TIME) < STAR_DONE) {
        hd_add8(m, E_STAR_TIME, 1);
    } else if (hd_r8(m, E_OTHERS_TIME) < OTHERS_DONE) {
        hd_add8(m, E_OTHERS_TIME, 1);
    } else {
        hd_w8(m, P_INIDISP, 0);
        step_next(m);
    }
}

/* $02:F3A6 — S-CPU. Le décor final : une image ondulée par HDMA, en transparence. */
static void epilogue_picture(hd_machine *m)
{
    hdma_set_from(m, 1, 0x0F02, 0x06E5CF, 0x02);
    hdma_set_from(m, 2, 0x0D42, 0x02FEB0, 0x7E);
    hd_w8(m, P_HDMA, 6);
    display_set(m, P_CGWSEL, 2);
    display_set(m, P_CGADSUB, 0x30);
    hd_w8(m, P_TM, 0x15);
    m->hardware->write(m, 0x212D, 2);
    step_next(m);
    for (unsigned pattern = 0; pattern < 3; pattern++)
        place_pick(m, pattern, hd_r8(m, G_RANDOM) & 1, pattern);
}

/* $02:F445 — S-CPU. Rien ne fait passer à l'étape suivante : cet écran reste jusqu'à ce que la console soit éteinte. */
static void epilogue_stay(hd_machine *m)
{
    enum { SHINES_AT = 300, MOVES_AT = 120, COUNT_LAST = 2000 };
    int time = hd_r16(m, M_FADE_PERIOD);
    if (time < COUNT_LAST) {
        hd_add16(m, M_FADE_PERIOD, 1);
        if (time < MOVES_AT)
            return;
        if (time == SHINES_AT) {
            palette_script_start(m, 0, SCRIPT_ON, 0x02FE94);
            hd_w8(m, 0x1A16, 0);
        }
    }
    epilogue_stars_move(m);
}

/* $02:F2F3 — S-CPU. */
int epilogue_frame(hd_machine *m)
{
    palette_scripts_step(m);
    epilogue_draw(m);
    epilogue_wave(m);
    switch (hd_r8(m, M_STEP)) {
    case 0: epilogue_start(m); break;
    case 1: light_up_every(m, 2); break;
    case 2:
    case 6: step_after(m, 300); break;
    case 3:
        if (hd_r8(m, E_IMAGE) >= IMAGE_STARS)
            step_next(m);
        hd_add8(m, E_IMAGE, 1);
        break;
    case 4: epilogue_rise(m); break;
    case 5: epilogue_picture(m); break;
    case 7: light_up_every(m, 8); break;
    case 8: epilogue_stay(m); break;
    case 9:                                        /* jamais atteint */
        if (!dark(m))
            break;
        music_fade(m);
        return MODE_TITLE;
    default: break;
    }
    return NO_MODE;
}

/* --- Générique */

enum { /* variables */
    K_TIME = 0x1AD9,
    K_FIGURE = 0x1AE3,         /* image du personnage, une pour deux unités */
    K_CURTAIN = 0x1AF5,        /* octets des lignes déjà grisées */
    K_WINDOW = 0x1AF7          /* bords gauche et droit de la fenêtre qui découvre le texte */
};

/* $02:F762 — S-CPU. L'original finit par une boucle vide, en $02:F908. */
void credits_setup(hd_machine *m)
{
    static const display_value FIRST[] = {
        { P_BGMODE, 9 }, { P_TM, 0x17 }, { P_TS, 0 }, { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x5C }, { P_BG2SC, 0x51 },
        { P_BG3SC, 0x58 }, { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_MOSAIC, 0 }, { P_HDMA, 0 }, { P_CGWSEL, 0 }, { P_CGADSUB, 0 },
        { P_W34SEL, 3 }, { P_TMW, 4 }
    };
    static const uint16_t CLEARED[] = {
        G_SCROLLS, G_SCROLLS + 2, G_SCROLLS + 4, G_SCROLLS + 6, G_SCROLLS + 8, G_SCROLLS + 10, M_TIME, M_FADE_PERIOD, M_STEP, 0x1A10,
        0x1A16, D_TEXT, 0x1A9F, K_TIME, 0x1ADB, 0x1ADD, 0x1ADF, 0x1AE1, K_FIGURE, 0x1AE5, 0x1AE7, 0x1AE9, K_CURTAIN, G_TEXT_FLIP
    };
    static const palette_place PALETTES[] = { { 0x0E, 0 }, { 0x08, 0x40 }, { 0x09, 0x100 } };
    enum { MUSIC = 0x11 };
    music_change(m, MUSIC);
    DISPLAY_VALUES(m, FIRST);
    for (uint32_t i = 0; i < 3; i++)
        hd_w8(m, P_COLDATA + i, 0);
    WORDS_CLEAR(m, CLEARED);
    hd_w16(m, G_TEXT_COLOR, 0x2000);
    hd_w8(m, G_UPLOAD_LATER, 0);
    maps_clear(m, 0);
    vram_upload_7e8000(m, 0x5000);
    tiles_load(m, 0x07877D, 0x3000);
    tiles_load(m, 0x07CB16, 0x0000);
    tiles_load(m, 0x07E574, 0x6000);
    tiles_load(m, 0x05EDA2, 0x5000);
    tiles_load(m, 0x05EF23, 0x5400);
    hd_add16(m, G_UPLOAD_LATER, 1);
    tiles_load(m, 0x03FC9A, 0x1000);               /* les trois cartes suivantes, gardées en $7F:2000 */
    hd_w16(m, G_UPLOAD_LATER, 0);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    mode_ready(m);
}

/* $02:FCAB — S-CPU. */
void credits_draw(hd_machine *m)
{
    if (hd_r8(m, M_STEP) < 3)
        return;
    const hd_sprite figure = {
        .image = 0x060000u | hd_r16(m, 0x06D8EC + (hd_r16(m, K_FIGURE) >> 1) * 2u), .flags = 0x20, .tiles = 0, .x = 0x80, .y = 0xAF
    };
    sprite_draw_top(m, &figure);
}

typedef enum {
    START, LIGHT, WAIT_LONG, WAIT_LONGER, WAIT_SHORT, CURTAIN_CLOSE, CURTAIN_OPEN, WRITE, WINDOW_OPEN, PAGE_END, PICTURE, FIGURE_NEXT,
    PICTURE_NEXT, FIGURE_TURN, COLORS_1, COLORS_2, LEAVE
} credits_action;

typedef struct {
    uint8_t action, value;     /* numéro du carton ou de la suite de pages */
} credits_step;

/* Déroulement, table $02:F916. Un rideau gris passe devant l'image entre deux parties du générique. */
#define PAGES(group) { WRITE, 0 }, { WINDOW_OPEN, 0 }, { WAIT_LONGER, 0 }, { PAGE_END, group }
static const credits_step CREDITS[] = {
    /*  0 */ { START, 0 }, { LIGHT, 0 }, { WAIT_LONG, 0 }, { WAIT_LONG, 0 }, { CURTAIN_CLOSE, 0 }, PAGES(0), { CURTAIN_OPEN, 0 },
    /* 10 */ { PICTURE, 0 }, { WAIT_LONG, 0 },
    /* 12 */ { CURTAIN_CLOSE, 0 }, { WRITE, 0 }, { WINDOW_OPEN, 0 }, { WAIT_LONG, 0 }, { PAGE_END, 1 }, { CURTAIN_OPEN, 0 },
    /* 18 */ { FIGURE_NEXT, 0 }, { WAIT_LONG, 0 },
    /* 20 */ { CURTAIN_CLOSE, 0 }, { WRITE, 0 }, { WINDOW_OPEN, 0 }, { WAIT_LONG, 0 }, { PAGE_END, 2 }, { CURTAIN_OPEN, 0 },
    /* 26 */ { PICTURE_NEXT, 0 }, { WAIT_LONG, 0 },
    /* 28 */ { CURTAIN_CLOSE, 0 }, PAGES(3), { CURTAIN_OPEN, 0 }, { PICTURE, 1 }, { WAIT_LONG, 0 },
    /* 36 */ { CURTAIN_CLOSE, 0 }, PAGES(4), { CURTAIN_OPEN, 0 }, { PICTURE, 2 }, { WAIT_LONG, 0 },
    /* 44 */ { CURTAIN_CLOSE, 0 }, PAGES(5), { CURTAIN_OPEN, 0 },
    /* 50 */ { FIGURE_TURN, 0 }, { WAIT_LONG, 0 }, { COLORS_2, 0 }, { WAIT_SHORT, 0 }, { COLORS_1, 0 }, { WAIT_LONG, 0 }, { LEAVE, 0 }
};

/* $02:FB14, $02:FB25, $02:FC78 — S-CPU. */
static void credits_wait(hd_machine *m, uint8_t frames)
{
    hd_add8(m, K_TIME, 1);
    if (hd_r8(m, K_TIME) < frames)
        return;
    hd_w8(m, K_TIME, 0);
    step_next(m);
}

/* $02:F988 — S-CPU. Deux HDMA : la fenêtre du texte, et le gris ajouté à chaque ligne. */
static void credits_start(hd_machine *m)
{
    hdma_set_from(m, 1, 0x2641, 0x02EECB, 0x7E);
    hdma_set_from(m, 2, 0x3140, 0x02FEB7, 0x7E);
    hd_w8(m, P_HDMA, 6);
    step_next(m);
    hd_w16(m, K_WINDOW, 0x7F80);
}

/* $02:FB63 (ferme) et $02:FB36 (ouvre) — S-CPU. Quatre lignes par trame. */
static void curtain_step(hd_machine *m, bool close)
{
    enum { LINES = 0x7E7800, HEIGHT = 0xE0, GREY = 0x73 };
    uint32_t at = hd_r16(m, K_CURTAIN);
    if (close ? at >= HEIGHT : !at)
        step_next(m);
    else
        hd_add8(m, K_CURTAIN, close ? 4 : -4);
    for (uint32_t i = 0; i < 4; i++)
        hd_w8(m, LINES + at + i, close ? GREY : 0);
    hd_w8(m, P_COLDATA + 2, close ? 4 : 0);
}

/* $02:F9DC — S-CPU. */
static void credits_write(hd_machine *m)
{
    map_clear(m, 0, 0x0800);
    text_draw(m, 0x060000u | hd_r16(m, 0x06BDC4 + hd_r16(m, D_TEXT) * 2u), 0);
    map_upload(m, 0x5800, 0x0800);
    hd_add16(m, M_STEP, 1);
}

/* $02:F9CB — S-CPU. */
static void window_step(hd_machine *m, int amount)
{
    hd_add8(m, K_WINDOW, -amount);
    hd_add8(m, K_WINDOW + 1, amount);
}

/* $02:FA0F, $02:FA2F, $02:FA51, $02:FA71, $02:FAA4, $02:FAD9 — S-CPU. La fenêtre se referme, puis vient la page suivante, ou la
 * partie suivante. Le texte est le même pour tous ; les trois dernières images ne sont montrées qu'à partir d'une certaine fin. */
static void credits_page_end(hd_machine *m, unsigned group)
{
    static const struct { uint8_t closed, pages, back, ending, skipped; } GROUPS[6] = {
        { 0x9F, 0x05, 5, 0, 0 }, { 0x9F, 0x0B, 13, 0, 0 }, { 0x9F, 0x11, 21, 0, 0 }, { 0x9F, 0x16, 29, 1, 4 }, { 0x9F, 0x1C, 37, 2, 4 },
        { 0xAF, 0x21, 45, 3, 6 }
    };
    uint8_t left = hd_r8(m, K_WINDOW), closed = GROUPS[group].closed;
    if (group == 5 ? left == closed : left >= closed) {
        hd_add8(m, D_TEXT, 1);
        if (hd_r8(m, D_TEXT) < GROUPS[group].pages)
            hd_w8(m, M_STEP, GROUPS[group].back);
        else
            hd_add8(m, M_STEP, 1 + (hd_r8(m, ST_ENDING) < GROUPS[group].ending ? GROUPS[group].skipped : 0));
    }
    window_step(m, -1);
}

/* $02:FBBD, $02:FBC7, $02:FBD1 — S-CPU. Pose un élément de plus sur la carte du premier plan. */
static void credits_picture(hd_machine *m, unsigned number)
{
    uint32_t two = number * 2;
    uint16_t place = hd_r16(m, 0x02FBA5 + two);
    hd_w16(m, 0x1AD9, number == 1 ? 0x2000 : 0);
    hd_w16(m, 0x1ADB, hd_r16(m, 0x02FBAB + two));
    hd_w16(m, 0x1ADD, hd_r16(m, 0x02FBB1 + two));
    hd_w16(m, 0x1AE1, hd_r16(m, 0x02FBB7 + two));
    map_block_copy(m, (uint16_t)(place + 0x2000), (uint16_t)(place + 0x7000));
    transfer_ask(m, FIRST_MAP, LINE_MAP, 0x5C00, 0x0700);
    step_next(m);
}

/* $02:FC56 et $02:FC89 — S-CPU. */
static void credits_colors(hd_machine *m, uint16_t backdrop, uint16_t palette)
{
    const palette_place places[] = { { palette, 0x40 }, { (uint16_t)(palette + 1), 0x180 } };
    hd_w16(m, G_PALETTES, backdrop);
    palettes_ask(m, places, 2);
    step_next(m);
}

/* $02:F90B — S-CPU. */
int credits_frame(hd_machine *m)
{
    credits_draw(m);
    int step = hd_r8(m, M_STEP);
    if (step >= (int)(sizeof CREDITS / sizeof *CREDITS))
        return NO_MODE;
    unsigned value = CREDITS[step].value;
    switch ((credits_action)CREDITS[step].action) {
    case START: credits_start(m); break;
    case LIGHT: light_up_every(m, 2); break;
    case WAIT_LONG: credits_wait(m, 192); break;
    case WAIT_LONGER: credits_wait(m, 233); break;
    case WAIT_SHORT: credits_wait(m, 9); break;
    case CURTAIN_CLOSE: curtain_step(m, true); break;
    case CURTAIN_OPEN: curtain_step(m, false); break;
    case WRITE: credits_write(m); break;
    case WINDOW_OPEN:
        if (hd_r8(m, K_WINDOW) == 4)
            step_next(m);
        window_step(m, 1);
        break;
    case PAGE_END: credits_page_end(m, value); break;
    case PICTURE: credits_picture(m, value); break;
    case FIGURE_NEXT:
        hd_add8(m, K_FIGURE, 2);
        step_next(m);
        break;
    case PICTURE_NEXT:
        hd_add8(m, G_SCROLLS + 5, 1);
        step_next(m);
        break;
    case FIGURE_TURN:
        if (hd_r8(m, K_FIGURE) >= 0x50)
            step_next(m);
        hd_add8(m, K_FIGURE, 1);
        break;
    case COLORS_1: credits_colors(m, 0x0021, 0x0A); break;
    case COLORS_2: credits_colors(m, 0x0042, 0x0C); break;
    case LEAVE: return leave_to(m, MODE_EPILOGUE);
    }
    return NO_MODE;
}
