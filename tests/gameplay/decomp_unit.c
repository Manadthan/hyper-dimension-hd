/* Essais du code reconstruit qui ne demandent pas la ROM : règles pures, sur des mémoires construites ici. */
#include "commands.h"
#include "compression.h"
#include "display.h"
#include "fighter.h"
#include "game.h"
#include "frame.h"
#include "hud.h"
#include "menu.h"
#include "objects.h"
#include "options.h"
#include "palettes.h"
#include "settings.h"
#include "sound.h"
#include "stage_change.h"
#include "story.h"
#include "test_menu.h"
#include "text_map.h"
#include "tournament.h"
#include "walk.h"
#include "zoom.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition) \
    do { if (!(condition)) { failures++; printf("%s:%d : %s\n", __FILE__, __LINE__, #condition); } } while (0)

static hd_machine m;
static uint8_t rom[0x8000];

static void reset(void)
{
    memset(&m, 0, sizeof m);
    m.rom = rom;
    m.rom_size = sizeof rom;
}

static void test_memory(void)
{
    reset();
    hd_w16(&m, 0x3123, 0x12C8);
    CHECK(m.iram[0x123] == 0xC8 && m.iram[0x124] == 0x12);
    hd_w8(&m, 0x7E0010, 0xAB);
    CHECK(hd_r8(&m, 0x000010) == 0xAB);            /* les 8 premiers Kio de WRAM sont aussi en banque 0 */
    hd_w16(&m, 0x600C, 0xFFFE);
    CHECK(hd_rs16(&m, 0x600C) == -2);
}

static void test_fighter(void)
{
    reset();
    CHECK(fighter_opponent(PLAYER_1) == PLAYER_2 && fighter_opponent(PLAYER_2) == PLAYER_1);
    hd_w8(&m, PLAYER_1 + FT_FLAGS_25, 0x80);
    hd_w16(&m, PLAYER_1 + FT_STATE_TIME, 55);
    fighter_set_state(&m, PLAYER_1, 0x90);
    CHECK(hd_r8(&m, PLAYER_1 + FT_STATE) == 0x90 && !hd_r16(&m, PLAYER_1 + FT_STATE_TIME));
    CHECK(!(hd_r8(&m, PLAYER_1 + FT_FLAGS_25) & 0x80));
    hd_w16(&m, PLAYER_1 + FT_STUN, 19);
    stun_gauge_recover(&m, PLAYER_1);
    stun_gauge_recover(&m, PLAYER_1);
    CHECK(hd_r16(&m, PLAYER_1 + FT_STUN) == 20);   /* la jauge plafonne à 20 */
}

static void test_objects(void)
{
    reset();
    CHECK(object_free_slot(&m, PLAYER_1) == 0x3300 && object_free_slot(&m, PLAYER_2) == 0x3310);
    for (uint32_t at = 0x3310; at < OBJECTS_END; at += 2 * OBJECT_SIZE)
        hd_w8(&m, at, 0x80);
    CHECK(object_free_slot(&m, PLAYER_2) == 0 && object_free_slot(&m, PLAYER_1) == 0x3300);
}

static void test_sounds(void)
{
    reset();
    memset(m.wram + 0xC7, 0xFF, 8);
    for (uint8_t i = 1; i <= 5; i++)
        sound_effect_queue(&m, i);
    CHECK(!memcmp(m.wram + 0xCB, "\2\3\4\5", 4));  /* file pleine : la plus ancienne demande est perdue */
    memcpy(m.wram + 0xCB, "\xB6\1\2\3", 4);
    sound_effect_queue(&m, 4);
    CHECK(!memcmp(m.wram + 0xCB, "\xB6\2\3\4", 4));
}

static void test_pads(void)
{
    reset();
    hd_w16(&m, G_HELD_PADS, 0x0120);               /* droite et L */
    hd_w8(&m, PLAYER_1 + FT_FACING, 0x40);
    fighter_input_pad(&m, PLAYER_1, 0);
    CHECK(hd_r16(&m, PLAYER_1 + FT_HELD_RAW) == 0x0120 && hd_r16(&m, PLAYER_1 + FT_HELD) == 0x0210);
    CHECK(input_history_back(PLAYER_1, 0) == 0x1DE && input_history_back(PLAYER_2, 0x1E0) == 0x3BE);
    for (int i = 0; i < 241; i++)
        input_history_push(&m, PLAYER_2);
    CHECK(hd_r16(&m, G_HISTORY_2) == 2 && !hd_r16(&m, G_HISTORY_1));
}

static void test_guard(void)
{
    reset();
    hd_w16(&m, PLAYER_1 + FT_X_INT, 100);
    hd_w16(&m, PLAYER_2 + FT_X_INT, 140);
    hd_w8(&m, PLAYER_1 + FT_HELD_RAW + 1, 2);      /* gauche : s'éloigner du joueur 2 */
    CHECK(!fighter_try_guard(&m, PLAYER_1));       /* rien ne menace */
    hd_w8(&m, PLAYER_2 + FT_FLAGS_26, 0x20);
    CHECK(fighter_try_guard(&m, PLAYER_1) && hd_r8(&m, PLAYER_1 + FT_STATE) == 0x0D);
    hd_w8(&m, PLAYER_1 + FT_HELD_RAW + 1, 1);
    CHECK(!fighter_try_guard(&m, PLAYER_1));       /* avancer n'est pas se garder */
}

static void test_hud(void)
{
    reset();
    hd_w16(&m, PLAYER_1 + FT_KI, 398);
    hd_w16(&m, PLAYER_1 + FT_KI_SHOWN, 400);
    hud_ki_update(&m);
    CHECK(hd_r16(&m, PLAYER_1 + FT_KI_SHOWN) == 399);
    CHECK(hd_r8(&m, 0x7F7082) == 0x3E + 2 * 3 && hd_r8(&m, 0x7F7086 + 0x40) == 0x3F + 2 * 9);
    hud_ki_color(&m, 81, 0x14);
    CHECK(hd_r16(&m, G_PALETTES + 0x14) == 0x37FF);
}

static void test_stages(void)
{
    reset();
    hd_w16(&m, PLAYER_1 + FT_X_INT, 0xFF);
    CHECK(stage_next(&m, LEAVE_UP, PLAYER_1) && hd_r8(&m, G_NEXT_STAGE) == 3);
    hd_w16(&m, PLAYER_1 + FT_X_INT, 0x100);
    CHECK(stage_next(&m, LEAVE_UP, PLAYER_1) && hd_r8(&m, G_NEXT_STAGE) == 6);
    CHECK(!stage_next(&m, LEAVE_DOWN, PLAYER_1));    /* rien sous le décor 0 */
    hd_w8(&m, G_DEMO, 1);
    CHECK(!stage_next(&m, LEAVE_UP, PLAYER_1));      /* les décors 6 à 8 sont fermés à la démonstration */
}

/* Processeur sonore muet : chaque lecture rend zéro. */
static void mute_write(hd_machine *machine, uint16_t reg, uint8_t value) { (void)machine; (void)reg; (void)value; }
static uint8_t mute_read(hd_machine *machine, uint16_t reg) { (void)machine; (void)reg; return 0; }
static void no_sa1(hd_machine *machine, uint8_t command) { (void)machine; (void)command; }

static void test_devices(void)
{
    static const hd_hardware MUTE = { .write = mute_write, .read = mute_read, .sa1 = no_sa1 };
    reset();
    m.hardware = &MUTE;
    for (uint32_t i = 0; i < 0x20; i += 2)
        hd_w16(&m, 0x300 + i, 0x7FFF);
    hd_w8(&m, G_FADE_LEVEL, 15);
    const palette_fade fade = { .from = 0, .to = 0x20, .target = 6, .down = 1, .step = 1 };
    int steps = 1;
    while (!palette_fade_step(&m, &fade) && steps < 50)
        steps++;
    CHECK(steps == 10);                            /* de 15 à 6, puis l'arrivée constatée */
    CHECK(hd_r16(&m, 0x100) < 0x7FFF && hd_r16(&m, 0x11E) == hd_r16(&m, 0x100) && !hd_r16(&m, 0x120));

    hd_w8(&m, 0x0671, 6);
    hd_w8(&m, 0x067A, 75);
    voice_refill(&m);
    CHECK(hd_r16(&m, 0x067D) == 75);
    hd_w16(&m, 0x0672, 100);
    hd_w16(&m, 0xD7, 0x8000);
    voice_step(&m);
    CHECK(hd_r8(&m, 0x0671) == 0xFF && hd_r8(&m, 0x0680) == 1);     /* sans réponse, la voix est abandonnée */
}

static uint16_t pad_held;
static uint8_t pad_read(hd_machine *machine, uint16_t reg)
{
    (void)machine;
    return reg == 0x4218 ? (uint8_t)pad_held : reg == 0x4219 ? (uint8_t)(pad_held >> 8) : 0;
}

static void test_menus(void)
{
    static const hd_hardware PAD = { .write = mute_write, .read = pad_read, .sa1 = no_sa1 };
    reset();
    m.hardware = &PAD;
    pad_held = BUTTON_RIGHT;
    pads_read(&m);
    CHECK(pressed(&m, 0, BUTTON_RIGHT) && !pressed(&m, 1, BUTTON_RIGHT));
    option_stage_color(&m);
    CHECK(hd_r8(&m, O_STAGE_COLOR) == 1);
    pads_read(&m);
    CHECK(!pressed(&m, 0, BUTTON_RIGHT));          /* tenu, donc plus un nouvel appui */
    option_stage_color(&m);
    CHECK(hd_r8(&m, O_STAGE_COLOR) == 1);

    hd_w8(&m, G_REPEAT_1, 6);
    hd_w16(&m, M_KI_1, 890);
    setting_ki(&m);
    CHECK(hd_r16(&m, M_KI_1) == 890);
    hd_w8(&m, G_REPEAT_TIMES_1, 6);
    setting_ki(&m);                                /* tenu depuis six trames : répété */
    CHECK(hd_r16(&m, M_KI_1) == 900);
    hd_w8(&m, G_REPEAT_TIMES_1, 6);
    setting_ki(&m);
    CHECK(hd_r16(&m, M_KI_1) == 900);
    hd_w16(&m, G_NEW_PADS, BUTTON_RIGHT);
    hd_w16(&m, M_MUSIC, 10);
    setting_music(&m);
    CHECK(!hd_r16(&m, M_MUSIC));                   /* en boucle */

    hd_w16(&m, 0x300, 0x7FFF);
    palettes_scale(&m, 0, 2, 8);
    CHECK(hd_r16(&m, G_PALETTES) == (15 | 15 << 5 | 15 << 10));
    CHECK(!hd_r16(&m, G_PALETTES + 2));
    tile16_write(&m, 0, 0x4000);                   /* retournée de gauche à droite */
    CHECK(hd_r16(&m, 0x7E6002) + 1 == hd_r16(&m, 0x7E6000));
    decimal_split(&m, 907);
    CHECK(hd_r8(&m, G_DIGITS) == 7 && !hd_r8(&m, G_DIGITS + 1) && hd_r8(&m, G_DIGITS + 2) == 9);
}

static void new_pads(uint16_t first, uint16_t second)
{
    hd_w16(&m, G_NEW_PADS, first);
    hd_w16(&m, G_NEW_PADS + 2, second);
}

static void test_tournament_and_story(void)
{
    static const hd_hardware PAD = { .write = mute_write, .read = pad_read, .sa1 = no_sa1 };
    reset();
    rom[0x1CC] = rom[0x1CD] = 0xFF;                /* fin du texte $06:81CC, vide ici */
    m.hardware = &PAD;
    new_pads(0, BUTTON_SELECT);                    /* les deux manettes commandent le tableau */
    match_wait(&m);
    CHECK(hd_r8(&m, T_SWAPPED) == 1);
    match_wait(&m);
    CHECK(!hd_r8(&m, T_SWAPPED) && !hd_r8(&m, M_STEP));
    new_pads(BUTTON_A, 0);
    match_wait(&m);
    CHECK(hd_r8(&m, M_STEP) == 1);

    reset();
    m.hardware = &PAD;
    hd_w16(&m, T_MATCH, 4);                        /* quatrième quart de finale joué, le joueur 2 l'a perdu */
    hd_w16(&m, PLAYER_1 + FT_KI, 1);
    hd_w8(&m, T_BRACKET + 6, 5);
    hd_w8(&m, T_BRACKET + 7, 2);
    match_prepare(&m);
    CHECK(hd_r8(&m, T_WINNERS + 3) == 5 && hd_r8(&m, PLAYER_2 + FT_LEVEL) == 2);
    hd_w16(&m, T_SWAPPED, 1);                      /* manettes échangées : le ki lu est celui de l'autre */
    match_prepare(&m);
    CHECK(hd_r8(&m, T_WINNERS + 3) == 2 && !hd_r16(&m, T_SWAPPED));

    reset();
    m.hardware = &PAD;
    new_pads(0, BUTTON_A);
    story_continue_wait(&m);
    CHECK(!hd_r8(&m, M_STEP));                     /* l'histoire n'écoute que le joueur 1 */
    new_pads(BUTTON_A, 0);
    story_continue_wait(&m);
    CHECK(hd_r8(&m, M_STEP) == 1);
    rom[0x1CC] = rom[0x1CD] = 0;
}

static void test_test_menu(void)
{
    reset();
    new_pads(BUTTON_RIGHT, 0);
    CHECK(value_choose(&m, 3, 9) == 4 && value_choose(&m, 9, 9) == 0 && switch_choose(&m, 1) == 0);
    new_pads(BUTTON_LEFT, 0);
    CHECK(value_choose(&m, 3, 9) == 2 && value_choose(&m, 0, 9) == 9 && switch_choose(&m, 0) == 1);
    new_pads(0, 0);
    CHECK(value_choose(&m, 3, 9) == 3);
}

/* Une image inventée de 128 × 128, où chaque point vaut la somme de sa ligne et de sa colonne. */
static void test_zoom(void)
{
    enum { IMAGES = 7 * 0x8000, BITMAP = 0x600000, STEPS = 0x304A };
    static uint8_t images[IMAGES + 0x8000];
    for (uint32_t i = 0; i < 0x8000; i++)
        images[IMAGES + i] = (uint8_t)((i >> 8) + (i & 0xFF));
    reset();
    m.rom = images;
    m.rom_size = sizeof images;
    for (uint32_t i = 0; i < 7; i++)
        hd_w16(&m, STEPS + i * 2, i ? 0x1680 : 0x100);
    sa1_command_09_bitmap(&m);
    for (uint32_t row = 1; row < 32; row++) {
        for (uint32_t i = 0; i < 64; i++) {
            if (hd_r8(&m, BITMAP + row * 64 + i) != ((row + 0x20 + i + 1 + 0x20) & 15)) {
                CHECK(!"zoom : point faux");
                return;
            }
        }
    }
    CHECK(hd_r8(&m, BITMAP + 64 * 32) == 0 && hd_r16(&m, 0x3046) == 1);
}

int main(void)
{
    test_memory();
    test_fighter();
    test_objects();
    test_sounds();
    test_pads();
    test_guard();
    test_hud();
    test_stages();
    test_devices();
    test_menus();
    test_tournament_and_story();
    test_test_menu();
    test_zoom();
    printf("%d échec(s)\n", failures);
    return failures != 0;
}
