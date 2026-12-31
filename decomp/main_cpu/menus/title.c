#include "title.h"
#include "display.h"
#include "menu.h"
#include "menus.h"
#include "object_tools.h"
#include "options.h"
#include "sound.h"
#include "text_map.h"

enum { M_DEMO_WAIT = 0x0582, DEMO_WAIT = 0x0960 };      /* trames avant la démonstration */
enum { TEXT_MENU = 0x068000, TEXT_SIDES = 0x06807A, TEXT_OPTIONS = 0x0682FC };
enum { GAME_STORY = 0, GAME_VERSUS, GAME_TOURNAMENT, GAME_PRACTICE, GAME_OPTIONS, GAME_COUNT };
enum { /* étapes */
    STEP_START = 0, STEP_LIGHT, STEP_PRESS, STEP_TO_MENU, STEP_MENU_SHARP, STEP_MENU, STEP_CHOSEN, STEP_SIDES_SHARP, STEP_SIDES,
    STEP_SIDES_DARK, STEP_TO_SELECT, STEP_BACK, STEP_OPTIONS_SHARP, STEP_OPTIONS, STEP_DEMO_DARK, STEP_DEMO, STEP_TO_TITLE
};

/* $02:87BC — S-CPU. Envoie les lignes du menu, de la quatorzième rangée à la dernière. */
void menu_lines_send(hd_machine *m) { transfer_ask(m, SECOND_MAP, LINE_MAP + 0x380, 0x3DC0, 0x0380); }

/* $02:8A5C — S-CPU. */
void menu_text_draw(hd_machine *m)
{
    text_draw(m, TEXT_MENU, 0x0440);
    map_upload(m, 0x3C00, 0x0800);
    hd_copy(m, LINE_MAP, TEXT_MAP, 0x0800);
}

/* $02:8004 — S-CPU. Prépare l'écran du titre. L'original finit par une boucle vide, en $02:818E. */
void title_setup(hd_machine *m)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 9 }, { P_TM, 0x15 }, { P_TS, 0 }, { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x34 }, { P_BG3SC, 0x38 },
        { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_HDMA, 0 }, { P_MOSAIC, 0 }
    };
    static const struct { uint32_t source; uint16_t to; } TILES[] = {
        { 0x04B311, 0x0000 }, { 0x04C3DD, 0x3000 }, { 0x04C9B8, 0x0C00 }, { 0x04D09C, 0x3400 }, { 0x04D82C, 0x3800 },
        { 0x05F1D3, 0x6000 }, { 0x07877D, 0x1000 }
    };
    static const palette_place PALETTES[] = { { 0x38, 0x20 }, { 0x39, 0 }, { 0x3E, 0x100 } };

    music_change(m, TITLE_MUSIC);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    hd_w16(m, M_DEMO_WAIT, DEMO_WAIT);
    variables_clear(m);
    for (uint32_t i = 0; i < 0x0800; i++)
        hd_w8(m, TEXT_MAP + i, 0);
    hd_w16(m, G_TEXT_FLIP, 0);
    hd_w16(m, G_TEXT_COLOR, 0x2400);
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_w8(m, G_REPEAT_1, 16);
    hd_w16(m, 0x1AFD, 3);
    hd_w8(m, O_LINE_SHOWN, 1);
    hd_w8(m, O_MUSIC, 1);
    hd_w16(m, M_KI_1, 400);
    hd_w16(m, M_KI_2, 400);
    hd_w8(m, M_LEVEL, 2);
    hd_w16(m, M_FADE, FADE_FULL);
    hd_w8(m, PLAYER_2 + FT_FLAGS_26, 0);
    hd_w8(m, PLAYER_1 + FT_FLAGS_26, 0);
    for (unsigned i = 0; i < sizeof TILES / sizeof *TILES; i++)
        tiles_load(m, TILES[i].source, TILES[i].to);
    hd_copy(m, 0x430000, G_DECODED, 0x4000);                /* les caractères, gardés en BW-RAM */
    menu_text_draw(m);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    mode_ready(m);
}

/* $02:8AFB — S-CPU. Une image du titre est un sprite composé. */
void title_logo_draw(hd_machine *m)
{
    const hd_sprite logo = { .image = 0x06DA00, .flags = 0x30, .tiles = 0, .x = 0x80, .y = 0x80 };
    sprite_draw(m, &logo);
}

/* Personne n'a rien fait : deux combattants au hasard, tenus par l'ordinateur au plus haut niveau. */
static void demo_begin(hd_machine *m)
{
    hd_add8(m, G_DEMO, 1);
    hd_w8(m, PLAYER_1 + FT_FLAGS_26, 0x10);
    hd_w8(m, PLAYER_2 + FT_FLAGS_26, 0x10);
    hd_w8(m, PLAYER_1 + FT_LEVEL, 3);
    hd_w8(m, PLAYER_2 + FT_LEVEL, 3);
    for (uint16_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        random_step(m);
        hd_w8(m, fighter, hd_r8(m, 0x02D635 + (hd_r8(m, G_RANDOM) & 15u)));
    }
    music_fade(m);
    hd_w8(m, M_STEP, STEP_DEMO_DARK);
}

/* $02:8715 — S-CPU. Éclaire la ligne choisie, éteint la précédente. */
void menu_line_show(hd_machine *m)
{
    uint8_t line = hd_r8(m, G_GAME_TYPE), shown = hd_r8(m, M_GAME_TYPE_SHOWN);
    line_color(m, (uint8_t)(line * 2 + 17), TEXT_LIT);
    if (line != shown) {
        line_color(m, (uint8_t)(shown * 2 + 17), TEXT_DIM);
        hd_w8(m, M_GAME_TYPE_SHOWN, line);
    }
    menu_lines_send(m);
}

/* $02:874A — S-CPU. De même pour le choix de l'adversaire : l'autre joueur ou l'ordinateur. */
void sides_line_show(hd_machine *m)
{
    bool computer = hd_r8(m, M_PLAYERS);
    line_color(m, computer ? 20 : 18, TEXT_LIT);
    line_color(m, computer ? 18 : 20, TEXT_DIM);
    menu_lines_send(m);
}

static void press_wait(hd_machine *m)
{
    if (pressed(m, 0, BUTTON_A)) {
        step_next(m);
        sound_effect_queue(m, SOUND_MENU_CHOOSE);
    }
}

/* Une fois la mosaïque au plus gros, le menu remplace les mentions légales. */
static void menu_enter(hd_machine *m)
{
    mosaic_grow(m);
    if (hd_r8(m, M_STEP) < STEP_MENU_SHARP)
        return;
    display_set(m, P_BG34NBA, 1);
    hd_w8(m, M_GAME_TYPE_SHOWN, 1);
    display_set(m, P_BG3SC, 0x3C);
    hd_w8(m, P_TM, 5);
}

static void menu_choose(hd_machine *m)
{
    if (pressed(m, 0, BUTTON_A)) {
        step_next(m);
        sound_effect_queue(m, SOUND_MENU_CHOOSE);
        return;
    }
    if (pressed(m, 0, BUTTON_DOWN)) {
        int line = (hd_r8(m, G_GAME_TYPE) & 7) + 1;
        hd_w8(m, G_GAME_TYPE, line == GAME_COUNT ? 0 : line);
        sound_effect_queue(m, SOUND_MENU_CURSOR);
    }
    if (pressed(m, 0, BUTTON_UP)) {
        int line = hd_r8(m, G_GAME_TYPE) & 7;
        hd_w8(m, G_GAME_TYPE, (line ? line : GAME_COUNT) - 1);
        sound_effect_queue(m, SOUND_MENU_CURSOR);
    }
    if (pressed(m, 0, BUTTON_B)) {
        sound_effect_queue(m, SOUND_MENU_CHOOSE);
        music_fade(m);
        hd_w8(m, M_STEP, STEP_TO_TITLE);
        return;
    }
    menu_line_show(m);
}

/* Le combat à deux et les options ont leur propre page ; les autres lignes mènent à un autre mode. */
static int menu_chosen(hd_machine *m)
{
    int type = hd_r8(m, G_GAME_TYPE);
    if (type != GAME_VERSUS && type != GAME_OPTIONS) {
        int mode = leave_to(m, hd_r8(m, 0x02837C + ((uint32_t)type & 7)));
        if (mode == MODE_SELECT)
            hd_w16(m, M_ALONE_1, 1);
        return mode;
    }
    mosaic_grow(m);
    if (hd_r8(m, M_STEP) < STEP_SIDES_SHARP)
        return NO_MODE;
    map_clear(m, 0x0380, 0x0800);
    if (type == GAME_VERSUS) {
        text_draw(m, TEXT_SIDES, 0x0480);
    } else {
        text_draw(m, TEXT_OPTIONS, 0x0380);
        hd_add8(m, M_STEP, STEP_OPTIONS_SHARP - STEP_SIDES_SHARP);
        music_stop(m);
    }
    map_upload(m, 0x3C00, 0x0800);
    hd_copy(m, LINE_MAP + 0x380, TEXT_MAP + 0x380, 0x0480);
    if (type == GAME_OPTIONS) {
        options_draw(m);
        menu_lines_send(m);
    }
    return NO_MODE;
}

static void sides_choose(hd_machine *m)
{
    for (unsigned player = 0; player < 2; player++) {
        if (pressed(m, player, BUTTON_B)) {
            hd_w16(m, M_STEP, STEP_BACK);
            sound_effect_queue(m, SOUND_MENU_CURSOR);
            break;
        }
        if (pressed(m, player, BUTTON_A)) {                 /* celui qui valide tient le combattant de son côté */
            hd_w16(m, player ? M_ALONE_2 : M_ALONE_1, hd_r16(m, M_PLAYERS));
            step_next(m);
            music_fade(m);
            sound_effect_queue(m, SOUND_MENU_CHOOSE);
            break;
        }
        if (pressed(m, player, BUTTON_UP | BUTTON_DOWN)) {
            hd_w16(m, M_PLAYERS, hd_r16(m, M_PLAYERS) ^ 1);
            sound_effect_queue(m, SOUND_MENU_CURSOR);
            break;
        }
    }
    sides_line_show(m);
}

static void menu_back(hd_machine *m)
{
    mosaic_grow(m);
    if (hd_r8(m, M_STEP) < STEP_OPTIONS_SHARP)
        return;
    map_clear(m, 0x0380, 0x0800);
    menu_text_draw(m);
    hd_w8(m, M_GAME_TYPE_SHOWN, 0);
    menu_line_show(m);
    hd_w8(m, M_STEP, STEP_MENU_SHARP);
}

/* $02:8191 — S-CPU. Une trame du titre et de ses menus. */
int title_frame(hd_machine *m)
{
    title_logo_draw(m);
    if (hd_r8(m, M_STEP) < STEP_MENU) {
        hd_add16(m, M_DEMO_WAIT, -1);
        if (!hd_r16(m, M_DEMO_WAIT))
            demo_begin(m);
    }
    switch (hd_r8(m, M_STEP)) {
    case STEP_START: step_next(m); break;
    case STEP_LIGHT: light_up_every(m, 3); break;
    case STEP_PRESS: press_wait(m); break;
    case STEP_TO_MENU: menu_enter(m); break;
    case STEP_MENU_SHARP:
    case STEP_SIDES_SHARP:
    case STEP_OPTIONS_SHARP: mosaic_shrink(m); break;
    case STEP_MENU: menu_choose(m); break;
    case STEP_CHOSEN: return menu_chosen(m);
    case STEP_SIDES: sides_choose(m); break;
    case STEP_SIDES_DARK:
    case STEP_DEMO_DARK: light_down_every(m, 6); break;
    case STEP_TO_SELECT: return MODE_SELECT;
    case STEP_BACK: menu_back(m); break;
    case STEP_OPTIONS: options_step(m); break;
    case STEP_DEMO: return MODE_FIGHT;
    case STEP_TO_TITLE: return leave_to(m, MODE_TITLE);
    default: break;
    }
    return NO_MODE;
}
