#include "story.h"
#include "compression.h"
#include "display.h"
#include "entries.h"
#include "menu.h"
#include "menus.h"
#include "palettes.h"
#include "sound.h"
#include "text_map.h"

enum { MUSIC = 0x0C, PAUSE = 30 };
enum { /* variables */
    C_DECIDED = 0x1A89,        /* plus de curseur */
    C_TIME = 0x1AD9,           /* attente, puis image de l'animation finale */
    C_IMAGE_TIME = 0x1ADB,
    C_LAMPS = 0x1AD9           /* image de chaque essai, 2 octets par numéro à partir de 1 ; partage la place de l'attente */
};

static void game_over_write(hd_machine *m) { text_draw(m, 0x0682C2, 0x0400); }

/* $02:E665 — S-CPU. L'original finit par une boucle vide, en $02:E7FE. */
void continue_setup(hd_machine *m)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 1 }, { P_TM, 0x16 }, { P_TS, 0 }, { P_BG12NBA, 0x20 }, { P_BG34NBA, 3 }, { P_BG2SC, 0x50 }, { P_BG3SC, 0x54 },
        { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_MOSAIC, 0 }, { P_HDMA, 0 }
    };
    static const uint16_t CLEARED[] = { M_TIME, M_STEP, C_DECIDED, 0x1A9F, C_LAMPS, C_LAMPS + 2, C_LAMPS + 4, C_LAMPS + 6 };
    static const palette_place PALETTES[] = { { 0x39, 0 }, { 0x3F, 0x40 }, { 0x2F, 0x100 } };
    music_change(m, MUSIC);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    hd_w16(m, G_TEXT_FLIP, 0);
    hd_w16(m, G_TEXT_COLOR, 0x2000);
    hd_w8(m, G_UPLOAD_LATER, 0);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    hd_w16(m, 0x1AF7, 0xFF00);                     /* fenêtre fermée : bord gauche, bord droit */
    hd_w16(m, M_FADE, FADE_FULL);
    display_set(m, P_W12SEL, 0x30);
    display_set(m, P_TMW, 2);
    palette_script_start(m, 0, 0xA0, 0x02EED2);
    hd_w8(m, 0x1A16, 0);                           /* pas de seconde suite de couleurs */
    tiles_load(m, 0x04E566, 0x2000);
    tiles_load(m, 0x04F062, 0x6000);
    tiles_load(m, 0x04F65A, 0x5000);
    tiles_load(m, 0x07877D, 0x3000);
    map_clear(m, 0, 0x0800);
    if (hd_r8(m, ST_CONTINUES)) {
        text_draw(m, 0x068276, 0x03C0);
        text_draw(m, 0x068296, 0x0480);
    } else {
        game_over_write(m);
        hd_add8(m, C_DECIDED, 1);
        hd_w8(m, C_TIME, PAUSE);
    }
    map_upload(m, 0x5400, 0x0800);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    mode_ready(m);
}

/* $02:EB0A — S-CPU. Curseur, puis une image par essai restant. */
void continue_draw(hd_machine *m)
{
    static const uint8_t PLACES[3] = { 0xE3, 0xBB, 0x93 };
    if (!hd_r16(m, C_DECIDED)) {
        const hd_sprite cursor = { .image = 0x02EF31, .flags = 0x30, .tiles = 0, .x = 0x60, .y = hd_r16(m, ST_ANSWER) ? 0xB0 : 0xA0 };
        sprite_draw(m, &cursor);
    }
    int left = hd_r16(m, ST_CONTINUES);
    for (int number = left > 3 ? 3 : left; number > 0; number--) {
        uint32_t image = hd_r16(m, C_LAMPS + (uint32_t)number * 2);
        const hd_sprite lamp = {
            .image = 0x020000u | hd_r16(m, 0x020000u | (uint16_t)(0xEEF6 + image * 2)), .flags = 0x30, .tiles = 0, .x = PLACES[number - 1],
            .y = 0xC9
        };
        sprite_draw(m, &lamp);
    }
}

/* Comme dans l'histoire : une trame sur deux, et l'étape suivante à la dernière. */
static bool faded(hd_machine *m, bool (*fade)(hd_machine *, uint16_t, uint16_t), uint16_t from, uint16_t to)
{
    if ((hd_r8(m, G_FRAME) & 1) || !fade(m, from, to))
        return false;
    step_next(m);
    return true;
}

static bool time_over(hd_machine *m)
{
    hd_add8(m, C_TIME, -1);
    return !hd_r8(m, C_TIME);
}

enum { /* étapes */
    STEP_START, STEP_LIGHT, STEP_CHOICE, STEP_LAMP, STEP_YES, STEP_TEXT_DARK, STEP_TEXT_LIGHT, STEP_REST, STEP_OVER, STEP_LAMPS_DARK,
    STEP_FLASH, STEP_WINDOW, STEP_LAST, STEP_LEAVE
};

/* $02:E82E — S-CPU. */
static void continue_start(hd_machine *m)
{
    hdma_set_from(m, 1, 0x2641, 0x02EECB, 0x7E);
    hd_w8(m, P_HDMA, 2);
    palettes_keep(m, 0, 0x120);
    step_next(m);
}

/* $02:E879 — S-CPU. */
static void continue_choose(hd_machine *m)
{
    if (pressed(m, 0, BUTTON_UP | BUTTON_DOWN)) {
        hd_w16(m, ST_ANSWER, hd_r16(m, ST_ANSWER) ^ 1);
        sound_effect_queue(m, SOUND_CURSOR);
        return;
    }
    if (!pressed(m, 0, BUTTON_A))
        return;
    if (hd_r16(m, ST_ANSWER)) {
        hd_w16(m, M_STEP, STEP_OVER);
        hd_add16(m, C_DECIDED, 1);
    } else if (hd_r16(m, ST_CONTINUES)) {
        hd_add16(m, M_STEP, 1);
    } else {
        hd_add16(m, C_DECIDED, 1);
        hd_add16(m, M_STEP, 3);
    }
    sound_effect_queue(m, 2);
}

/* $02:E8CA — S-CPU. Un essai de moins : son image clignote. */
static void lamp_blink(hd_machine *m)
{
    enum { BLINKS = 0x30 };
    hd_add8(m, C_TIME, 1);
    if (hd_r8(m, C_TIME) >= BLINKS) {
        hd_add8(m, ST_CONTINUES, -1);
        step_next(m);
    } else if (!(hd_r8(m, G_FRAME) & 3)) {
        uint32_t lamp = C_LAMPS + (uint32_t)(uint8_t)(hd_r8(m, ST_CONTINUES) * 2);
        hd_w8(m, lamp, hd_r8(m, lamp) ^ 1);
    }
}

static void figure_draw(hd_machine *m, uint16_t image)
{
    const hd_sprite figure = { .image = 0x060000u | image, .flags = 0x30, .tiles = 0, .x = 0x80, .y = 0x90 };
    sprite_draw(m, &figure);
}

enum { FIGURE_IMAGES = 13 };

/* $02:E9DA — S-CPU. */
static void figure_flash(hd_machine *m)
{
    if (hd_r16(m, C_TIME) >= FIGURE_IMAGES) {
        hd_add16(m, M_STEP, 1);
        hd_w16(m, C_IMAGE_TIME, 0x0261);
    } else {
        hd_add16(m, C_TIME, 1);
    }
    figure_draw(m, hd_r16(m, 0x06D732 + hd_r16(m, C_TIME) * 2u));
}

/* $02:EA1D — S-CPU. Les 128 dernières trames, la fenêtre s'ouvre d'un point de chaque côté. */
static void window_open(hd_machine *m)
{
    figure_draw(m, 0xDAA1);
    hd_add16(m, C_IMAGE_TIME, -1);
    int left = hd_r16(m, C_IMAGE_TIME);
    if (left > 0x80)
        return;
    if (left) {
        hd_add16(m, 0x1AF7, 1);
        hd_add16(m, 0x1AF8, -1);
        return;
    }
    step_next(m);
    hd_w16(m, C_TIME, 0);
    hd_w16(m, C_IMAGE_TIME, 0);
}

/* $02:EA63 — S-CPU. */
static void figure_leave(hd_machine *m)
{
    enum { PERIOD = 3 };
    if (hd_r16(m, C_TIME) >= FIGURE_IMAGES) {
        hd_add16(m, M_STEP, 1);
        return;
    }
    hd_add16(m, C_IMAGE_TIME, 1);
    if (hd_r16(m, C_IMAGE_TIME) >= PERIOD) {
        hd_add16(m, C_TIME, 1);
        hd_w16(m, C_IMAGE_TIME, 0);
    }
    figure_draw(m, hd_r16(m, 0x06D74E + hd_r16(m, C_TIME) * 2u));
}

/* $02:E801 — S-CPU. Une trame de « continuer » : le combat reprend, ou le jeu revient à l'introduction. */
int continue_frame(hd_machine *m)
{
    continue_draw(m);
    palette_scripts_step(m);
    switch (hd_r8(m, M_STEP)) {
    case STEP_START: continue_start(m); break;
    case STEP_LIGHT:
        light_up_every(m, 2);
        if (hd_r8(m, M_STEP) >= STEP_CHOICE && !hd_r8(m, ST_CONTINUES)) {
            hd_add8(m, C_DECIDED, 1);
            hd_w8(m, M_STEP, STEP_REST);
        }
        break;
    case STEP_CHOICE: continue_choose(m); break;
    case STEP_LAMP: lamp_blink(m); break;
    case STEP_YES:
        if (time_over(m))
            hd_w8(m, M_STEP, STEP_LEAVE);
        break;
    case STEP_TEXT_DARK:
        faded(m, palettes_fade_out, 0, 0x20);
        if (!(hd_r8(m, G_FRAME) & 1) && hd_r8(m, M_STEP) >= STEP_TEXT_LIGHT) {
            map_clear(m, 0x03C0, 0x0600);
            game_over_write(m);
            map_upload(m, 0x5400, 0x0600);
        }
        break;
    case STEP_TEXT_LIGHT:
        if (faded(m, palettes_fade_in, 0, 0x20)) {
            hd_w16(m, M_FADE, FADE_FULL);
            hd_w8(m, C_TIME, PAUSE);
        }
        break;
    case STEP_REST:
        if (time_over(m))
            step_next(m);
        break;
    case STEP_OVER:
        if (faded(m, palettes_fade_out, 0, 0x20)) {
            hd_w16(m, M_FADE, FADE_FULL);
            palette_script_start(m, 0, SCRIPT_ON, 0x02EEDE);
        }
        break;
    case STEP_LAMPS_DARK:
        if (faded(m, palettes_fade_out, 0x60, 0x120)) {
            palette_script_start(m, 0, 0xA0, 0x02EEEA);
            hd_w8(m, C_TIME, 0);
            palette_load(m, 0x2E, 0x100);
        }
        if (hd_r16(m, M_FADE) == 0x0100)
            hd_w8(m, ST_CONTINUES, 0);
        break;
    case STEP_FLASH: figure_flash(m); break;
    case STEP_WINDOW: window_open(m); break;
    case STEP_LAST: figure_leave(m); break;
    case STEP_LEAVE:
        if (hd_r8(m, P_INIDISP) & 15) {
            hd_add8(m, P_INIDISP, -1);
            break;
        }
        music_fade(m);
        return hd_r8(m, C_TIME) ? MODE_INTRO : MODE_FIGHT;
    default: break;
    }
    return NO_MODE;
}
