#include "compression.h"
#include "display.h"
#include "menu.h"
#include "menus.h"
#include "palettes.h"
#include "sound.h"
#include "text_map.h"

enum { /* étapes */
    STEP_LIGHT = 0, STEP_DISC, STEP_WAIT, STEP_BALLS, STEP_DRAGON, STEP_DARK, STEP_SKY, STEP_GOKU, STEP_END, STEP_SKIPPED
};
enum { /* variables de la seconde partie */
    M_SCROLL_TIME = 0x1ADF,
    M_WIND_1 = 0x1AE3, M_WIND_2 = 0x1AE7           /* deux mots chacune : trames, puis image de 0 à 6 */
};

/* $02:8D98 — S-CPU. Prépare la première partie : le disque de pierre. L'original finit par une boucle vide, en $02:8EC0. */
void intro_setup(hd_machine *m)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 1 }, { P_TM, 0x11 }, { P_TS, 2 }, { P_BG12NBA, 0 }, { P_BG34NBA, 0 }, { P_BG1SC, 0x44 }, { P_BG2SC, 0x40 },
        { P_OBJSEL, 3 }
    };
    static const palette_place PALETTES[] = { { 0x30, 0x20 }, { 0x31, 0x40 }, { 0x32, 0x100 } };

    music_stop(m);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    for (uint32_t i = 0; i < 4; i++)
        hd_w16(m, G_SCROLLS + i * 2, i >= 2);
    display_set(m, P_SETINI, 0);
    display_set(m, P_HDMA, 0);
    display_set(m, P_MOSAIC, 0);
    hd_w16(m, G_PALETTES, 0);
    variables_clear(m);
    for (uint32_t i = 0; i < 0x1FFF; i++) {
        hd_w8(m, 0x6000 + i, 0);
        hd_w8(m, G_DECODED + i, 0);
    }
    hd_w16(m, G_DECODED_SIZE, 0x1000);
    vram_upload_7e8000(m, 0x6000);
    hd_w8(m, G_UPLOAD_LATER, 0);
    tiles_load(m, 0x0383C0, 0x6000);
    tiles_load(m, 0x03909A, 0x0000);
    tiles_load(m, 0x03AC53, 0x4000);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    hd_copy(m, 0x7E2400, 0x00900D, 0x01C0);        /* fenêtre ronde, ligne par ligne */
    mode_ready(m);
}

/* $02:921F — S-CPU. Couleurs du disque, et fenêtre ronde qui n'en laisse voir que l'intérieur. */
void intro_disc_start(hd_machine *m)
{
    palette_script_start(m, 0, SCRIPT_ON, 0x02946A);
    palette_script_start(m, 1, SCRIPT_ON, 0x029476);
    hd_w16(m, M_TIME, 0x01B2);
    intro_disc_window(m);
}

/* Le deuxième plan, au second écran, n'est vu qu'à travers la fenêtre ronde. */
void intro_disc_window(hd_machine *m)
{
    hdma_set_from(m, 1, 0x2641, 0x0293AD, 0x7E);
    hd_w8(m, P_HDMA, 2);
    m->hardware->write(m, 0x2123, 0x33);
    display_set(m, P_WOBJSEL, 0);
    m->hardware->write(m, 0x212E, 1);
    display_set(m, P_CGWSEL, 2);
    display_set(m, P_CGADSUB, 1);
}

/* Les sept boules : l'âge de chacune est un mot en $1ADB. La suivante part quand la précédente atteint l'âge `leaves`. Images en
 * banque $06, une toutes les 16 trames ; positions en banque $02, une toutes les 4 trames. */
typedef struct { uint16_t leaves, last, images, x, y; } ball_path;

static const ball_path BALLS[7] = {
    { 0x00, 0xD0, 0xD93E, 0x978A, 0x97F6 }, { 0x50, 0xC0, 0xD95A, 0x9862, 0x98C4 }, { 0x40, 0xD0, 0xD974, 0x9926, 0x9992 },
    { 0x50, 0xD0, 0xD990, 0x99FE, 0x9A6A }, { 0x50, 0xD0, 0xD9AC, 0x9AD6, 0x9B42 }, { 0x40, 0xE0, 0xD9C8, 0x9BAE, 0x9C20 },
    { 0x70, 0xC0, 0xD9E6, 0x9C92, 0x9CF4 }
};

/* $02:9554, $02:9590, $02:95E0, $02:9630, $02:9680, $02:96D0, $02:9720 — S-CPU. Une routine par boule dans l'original, puis
 * $02:9770 pour l'affichage. */
void intro_ball_step(hd_machine *m, unsigned number)
{
    const ball_path *ball = &BALLS[number];
    uint32_t age_at = INTRO_BALL_AGES + number * 2;
    uint16_t age = hd_r16(m, age_at);
    bool gone = !number || hd_r16(m, age_at - 2) >= ball->leaves;
    if (number && hd_r16(m, age_at - 2) == ball->leaves)
        sound_effect_queue(m, SOUND_INTRO);
    if (gone && age < ball->last)
        hd_w16(m, age_at, age + 1);
    intro_ball_draw(m, number);
}

/* Image et place d'une boule selon son âge. */
void intro_ball_draw(hd_machine *m, unsigned number)
{
    const ball_path *ball = &BALLS[number];
    uint16_t age = hd_r16(m, INTRO_BALL_AGES + number * 2);
    uint32_t image = (age & 0xFFu) >> 4, place = (age & 0xFFu) >> 2;
    const hd_sprite sprite = {
        .image = 0x060000u | hd_r16(m, 0x060000u | (ball->images + image * 2)), .flags = 0x30, .tiles = 0,
        .x = hd_r16(m, 0x020000u | (ball->x + place * 2)), .y = hd_r16(m, 0x020000u | (ball->y + place * 2))
    };
    sprite_draw_top(m, &sprite);
}

static bool time_over(hd_machine *m)
{
    hd_add16(m, M_TIME, -1);
    return !hd_r16(m, M_TIME);
}

/* $02:8F1C — S-CPU. */
void intro_balls_wait(hd_machine *m)
{
    if (!time_over(m))
        return;
    step_next(m);
    hd_w16(m, M_TIME, 0x0360);
    sound_effect_queue(m, SOUND_INTRO);
}

/* Seconde partie, chargée pendant une trame, l'interruption et l'écran éteints : le ciel, puis Goku. */
static void sky_load(hd_machine *m)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x42 }, { P_BG2SC, 0x4A }, { P_BG3SC, 0x52 }
    };
    static const palette_place PALETTES[] = { { 0x3C, 0 }, { 0x3D, 0x40 } };
    static const uint16_t CLEARED[] = {
        G_PALETTES, M_TIME, M_FADE_PERIOD, 0x1A10, 0x1A16, M_SCROLL_TIME, M_WIND_1, M_WIND_1 + 2, M_WIND_2 + 2
    };
    nmi_disable(m);
    display_off(m);
    music_change(m, 0x13);
    display_set(m, P_TM, 7);
    m->hardware->write(m, 0x212E, 0);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    for (uint32_t i = 0; i < 6; i++)
        hd_w16(m, G_SCROLLS + i * 2, 0);
    display_set(m, P_SETINI, 0);
    display_set(m, P_MOSAIC, 0);
    display_set(m, P_HDMA, 0);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    hd_w16(m, M_WIND_2, 3);                        /* décalé, pour ne pas changer en même temps que l'autre */
    hd_w8(m, G_UPLOAD_LATER, 0);
    tiles_load(m, 0x04893F, 0x0000);
    tiles_load(m, 0x04A4FC, 0x3000);
    tiles_load(m, 0x048848, 0x4000);
    vram_upload_7e8000(m, 0x4800);
    tiles_load(m, 0x04823F, 0x4400);
    vram_upload_7e8000(m, 0x4C00);
    hd_copy(m, TEXT_MAP, G_DECODED, 0x0800);
    hd_copy(m, LINE_MAP, G_DECODED, 0x0800);
    tiles_load(m, 0x04A0C6, 0x5000);
    hd_w8(m, G_UPLOAD_LATER, 1);
    tiles_load(m, 0x0484D6, 0x1000);               /* gardé en $7F:2000 : les sept images du visage */
    hd_w8(m, G_UPLOAD_LATER, 0);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    hdma_set_from(m, 1, 0x3101, 0x06D6F5, 2);
    display_set(m, P_CGWSEL, 1);
    hd_w8(m, P_HDMA, 2);
    hd_w8(m, P_INIDISP, 0);
    step_next(m);
    nmi_enable(m);
}

/* La vue descend du ciel jusqu'à Goku, d'une ligne toutes les sept trames, puis s'arrête 43 fois sept trames. */
static void sky_step(hd_machine *m)
{
    enum { PERIOD = 7, BOTTOM = 0x100, REST = 0x2B };
    if (!(hd_r8(m, G_FRAME) & 31) && hd_r8(m, P_INIDISP) < 15)
        hd_add8(m, P_INIDISP, 1);
    hd_add16(m, M_SCROLL_TIME, 1);
    if (hd_r16(m, M_SCROLL_TIME) < PERIOD)
        return;
    hd_w16(m, M_SCROLL_TIME, 0);
    if (hd_r16(m, G_SCROLLS + 10) < BOTTOM) {
        for (uint32_t i = 2; i < 12; i += 4)
            hd_add16(m, G_SCROLLS + i, 1);
        return;
    }
    hd_add16(m, M_TIME, 1);
    if (hd_r16(m, M_TIME) >= REST)
        step_next(m);
}

static void wind_step(hd_machine *m, uint32_t counter, uint16_t to)
{
    enum { PERIOD = 12, IMAGES = 7 };
    hd_add16(m, counter, 1);
    if (hd_r16(m, counter) >= PERIOD) {
        hd_w16(m, counter, 0);
        hd_add16(m, counter + 2, 1);
        if (hd_r16(m, counter + 2) >= IMAGES)
            hd_w16(m, counter + 2, 0);
    }
    uint16_t image = (uint16_t)(hd_r16(m, 0x029211 + hd_r16(m, counter + 2) * 2u) + 0x2000);
    map_block_draw(m, image, to, 16, 14, 0x20);
}

/* $02:9150 — S-CPU. Le vent sur Goku : deux plans, chacun son rythme. */
void intro_wind_step(hd_machine *m)
{
    int step = hd_r8(m, M_STEP);
    if (step != STEP_GOKU && step != STEP_END)
        return;
    wind_step(m, M_WIND_1, 0x619C);
    wind_step(m, M_WIND_2, 0x719C);
    transfer_ask(m, FIRST_MAP, TEXT_MAP + 0x180, 0x44C0, 0x0400);
    transfer_ask(m, SECOND_MAP, LINE_MAP + 0x180, 0x4CC0, 0x0400);
}

/* $02:8EC3 — S-CPU. Une trame de l'introduction, que A ou START abrège. */
int intro_frame(hd_machine *m)
{
    intro_wind_step(m);
    if (hd_r8(m, M_STEP) < STEP_END && pressed(m, 0, BUTTON_A | BUTTON_START)) {
        hd_w8(m, M_STEP, STEP_SKIPPED);
        sound_effect_queue(m, SOUND_MENU_CHOOSE);
    }
    palette_scripts_step(m);
    switch (hd_r8(m, M_STEP) & 15) {
    case STEP_LIGHT: light_up_every(m, 3); break;
    case STEP_DISC:
        intro_disc_start(m);
        step_next(m);
        break;
    case STEP_WAIT: intro_balls_wait(m); break;
    case STEP_BALLS:
        if (time_over(m)) {
            hd_w16(m, M_TIME, 0x90);
            step_next(m);
            break;
        }
        for (unsigned i = 0; i < 7; i++)
            intro_ball_step(m, i);
        break;
    case STEP_DRAGON:
        if (time_over(m))
            step_next(m);
        break;
    case STEP_DARK: light_down_every(m, 6); break;
    case STEP_SKY: sky_load(m); break;
    case STEP_GOKU: sky_step(m); break;
    case STEP_END:
    case STEP_SKIPPED: return leave_to(m, MODE_TITLE);
    default: break;
    }
    return NO_MODE;
}
