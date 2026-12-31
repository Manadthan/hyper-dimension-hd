#include "select.h"
#include "animation.h"
#include "compression.h"
#include "display.h"
#include "fight.h"
#include "fight_start.h"
#include "fighter.h"
#include "graphics.h"
#include "menu.h"
#include "menus.h"
#include "object_tools.h"
#include "palettes.h"
#include "settings.h"
#include "sound.h"
#include "states.h"
#include "text_map.h"

enum { /* étapes */
    STEP_START = 0, STEP_LIGHT, STEP_FIGHTERS, STEP_CHOSEN, STEP_PORTRAITS_OUT, STEP_PORTRAITS_DARK, STEP_HOURGLASS_DOWN, STEP_LIGHT_1,
    STEP_POSE_1, STEP_LIGHT_2, STEP_POSE_2, STEP_REST, STEP_STAGES_IN, STEP_STAGES, STEP_STAGES_OUT, STEP_SETTINGS_IN,
    STEP_SETTINGS, STEP_LEAVE, STEP_TO_TITLE
};
enum { ROWS_OF = 5, PLACES = 10 };                     /* deux rangées de cinq personnages */
enum { STAGE_MAP = 0x7E6800, MUSIC = 0x0D, TIME = 0x0BF4 };
enum { WINDOWS = 0x7E2000, WINDOW_BANDS = 0x7E2400 };

static uint32_t of(unsigned player, uint32_t variable) { return variable + player * 4; }
static uint16_t cursor(const hd_machine *m, unsigned player) { return hd_r16(m, of(player, S_CURSOR)); }
static uint16_t fighter_of(unsigned player) { return player ? PLAYER_2 : PLAYER_1; }
static uint32_t alone(unsigned player) { return player ? M_ALONE_2 : M_ALONE_1; }

/* Les numéros des personnages ne suivent pas leur ordre à l'écran. */
uint16_t character_at(const hd_machine *m, unsigned place) { return hd_r16(m, 0x02AF74 + (place & 15u) * 2); }

static uint16_t character_chosen(const hd_machine *m, unsigned player) { return character_at(m, cursor(m, player)); }

/* --- Préparation */

/* Les dix portraits, dans le tampon en $7F:4000. */
void portraits_tiles_load(hd_machine *m)
{
    tiles_load(m, 0x058000, 0x2000);
    tiles_load(m, 0x05ACBC, 0x4000);
    tiles_load(m, 0x05D42C, 0x6000);
}

/* $02:9D56 — S-CPU. L'original finit par une boucle sans fin, en $02:A0BF, qui tire des nombres au hasard. */
void select_setup(hd_machine *m)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 9 }, { P_TS, 0 }, { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x50 }, { P_BG2SC, 0x56 }, { P_BG3SC, 0x5C },
        { P_OBJSEL, 3 }
    };
    static const uint16_t CLEARED[] = {
        M_TIME, M_STEP, S_CURSOR_2_FRONT, S_PRESENTED, S_CURSOR, 0x1A93, S_WAITING, 0x1AD9, 0x1ADB, 0x1ADD, S_HOURGLASS_IMAGE, 0x1AE1,
        S_BLINK, S_BLINK + 2, S_BLINK_TIME, S_BLINK_TIME + 2, S_SAND_IMAGE, S_POSE_TIME, S_POSE_TIME + 2, 0x1AF1, 0x1AF3,
        S_CURSOR_AGE, S_CURSOR_AGE + 2, G_PALETTES, G_TEXT_FLIP, S_HURRIED, S_ROULETTE, S_ROULETTE_TIME, S_ROULETTE + 4,
        S_ROULETTE_TIME + 4, I_CAMERA_Y_INT, G_CAMERA_Y_INT, I_CAMERA_X_INT, G_CAMERA_X_INT, I_FREEZE, G_FLIGHT, I_FLIGHT, G_STAGE
    };
    static const palette_place PALETTES[] = {
        { 0x33, 0x80 }, { 0x34, 0xC0 }, { 0x35, 0x140 }, { 0x36, 0x1C0 }, { 0x37, 0x1E0 }, { 0x39, 0 }, { 0x39, 0x20 }
    };

    music_stop(m);
    for (unsigned player = 0; player < 2; player++) {  /* les bruitages du personnage 0 des deux côtés */
        hd_w8(m, fighter_of(player), 0);
        fighter_sounds_load(m, fighter_of(player));
    }
    music_begin(m, MUSIC);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    for (uint32_t i = 0; i < 6; i++)
        hd_w16(m, G_SCROLLS + i * 2, 0);
    display_set(m, P_SETINI, 0);
    display_set(m, P_HDMA, 0);
    display_set(m, P_MOSAIC, 0);
    hd_copy(m, WINDOW_BANDS, 0x02BDD6, 13);
    for (uint32_t i = 0; i < 0x0400; i++)
        hd_w8(m, WINDOWS + i, i & 1 ? 0 : 0xFF);
    for (uint32_t i = OBJECTS; i < OBJECTS_END; i++)
        hd_w8(m, i, 0);
    hd_w16(m, 0x1A23, 4);                              /* jamais relus */
    hd_w16(m, 0x1A25, 4);
    hd_w16(m, S_RADIUS, 0);
    hd_w16(m, S_SAND_Y, 0x77);
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_w8(m, S_SETTING_SHOWN, 1);
    hd_w16(m, S_CURSOR_SHOWN, 4);
    hd_w16(m, S_TIME_LEFT, TIME);
    hd_w16(m, S_STAGE, 2);
    hd_w16(m, S_STAGE_SHOWN, 2);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    hd_w16(m, G_TEXT_COLOR, 0x1400);
    hd_w8(m, G_REPEAT_1, 6);
    hd_w8(m, G_REPEAT_2, 6);

    for (uint32_t i = 0; i < 0x1000; i++) {
        hd_w8(m, G_DECODED + i, 0);
        hd_w8(m, TEXT_MAP + i, 0);
        hd_w8(m, 0x006000 + i, 0);
    }
    hd_w16(m, G_DECODED_SIZE, 0x1000);
    vram_upload_7e8000(m, 0x5000);
    vram_upload_7e8000(m, 0x5800);
    text_draw(m, 0x0680AA, 0x00C0);                    /* page des réglages */
    map_upload(m, 0x5C00, 0x0400);
    hd_copy(m, LINE_MAP, TEXT_MAP, 0x0400);
    for (uint32_t i = 0; i < 0x0100; i += 2)
        hd_w16(m, G_DECODED + i, 0x02A0);
    hd_w16(m, G_DECODED_SIZE, 0x0100);
    vram_upload_7e8000(m, 0x5EE0);
    tiles_load(m, 0x03B5EA, 0x1000);
    tiles_load(m, 0x03E363, 0x6500);
    tiles_load(m, 0x03E6E3, 0x5000);
    hd_add8(m, G_UPLOAD_LATER, 1);                     /* gardés dans le tampon : la carte des portraits et ses variantes */
    vram_upload_7e8000(m, 0x0400);
    tiles_load(m, 0x03EB17, 0x0C00);
    hd_w8(m, G_UPLOAD_LATER, 0);
    tiles_load(m, 0x03E940, 0x5600);
    tiles_load(m, 0x03EDE4, 0x5800);
    hd_copy(m, STAGE_MAP, G_DECODED, 0x0400);
    stage_block_add(m, hd_r16(m, S_STAGE), -0x0800);
    tiles_load(m, 0x07877D, 0x3000);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    hd_copy(m, 0x7F0000, 0x038140, 0x0280);            /* palettes des dix portraits, puis leurs tuiles */
    hd_add8(m, G_UPLOAD_LATER, 1);
    portraits_tiles_load(m);
    hd_copy(m, TEXT_MAP, 0x7F0800, 0x0800);
    hd_w8(m, G_UPLOAD_LATER, 0);
    portraits_update(m);
    mode_ready(m);
}

/* Effets de l'écran : couleur du fond, bandes et fenêtres des ronds de lumière. */
static void effects_start(hd_machine *m)
{
    backdrop_start(m);
    hdma_set_from(m, 2, 0x2C00, WINDOW_BANDS, 2);
    hdma_set_from(m, 3, 0x2E40, 0x02BDF3, 0);
    hdma_set_from(m, 0, 0x2644, 0x02BDEC, 0x7E);
    hd_w8(m, P_HDMA, 0x0F);
    hd_w16(m, of(1, S_CURSOR), 4);
    portraits_update(m);
    palette_script_start(m, 0, SCRIPT_ON, 0x02B9DD);
    palette_script_start(m, 1, SCRIPT_ON, 0x02B9E9);
    step_next(m);
    transfer_ask(m, SECOND_MAP, STAGE_MAP + 0x80, 0x5840, 0x0340);
    hd_w8(m, PLAYER_2 + FT_FLAGS_28, 0x80);
}

/* --- Curseurs */

static void choose(hd_machine *m, unsigned player)
{
    hd_w16(m, of(player, S_CURSOR), cursor(m, player) | CHOSEN);
    sound_effect_queue(m, SOUND_CHOOSE);
    if (cursor(m, !player) & CHOSEN) {
        step_next(m);
        hd_add16(m, S_WAITING, 1);
    }
}

/* Un arrêt au hasard : une place toutes les quatre trames, table $02:AA0B, puis le choix est validé. */
static void roulette_step(hd_machine *m, unsigned player)
{
    uint32_t left = of(player, S_ROULETTE_TIME);
    hd_add16(m, left, -1);
    if (!hd_r16(m, left)) {
        hd_w16(m, of(player, S_ROULETTE), 0);
        choose(m, player);
    } else if (!(hd_r16(m, left) & 3)) {
        uint16_t at = cursor(m, player);
        hd_w16(m, of(player, S_CURSOR), at + hd_r16(m, 0x02AA0B + at * 2u));
        sound_effect_queue(m, SOUND_CURSOR);
    }
}

/* B : reprend son choix, ou quitte l'écran quand rien n'est choisi. À deux, seul le joueur 1 peut quitter. */
static void choice_cancel(hd_machine *m, unsigned player)
{
    bool nothing = !((cursor(m, 0) | cursor(m, 1)) & CHOSEN);
    if (nothing && (!player || hd_r16(m, M_ALONE_2)))
        hd_w16(m, M_STEP, STEP_TO_TITLE);
    else
        hd_w16(m, of(player, S_CURSOR), cursor(m, player) & ~CHOSEN);
    sound_effect_queue(m, SOUND_CURSOR);
}

/* Droite ou gauche s'arrêtent au bord d'une rangée, haut ou bas changent de rangée. */
static int cursor_moved(const hd_machine *m, unsigned pad, int at)
{
    if (pressed(m, pad, BUTTON_RIGHT) && at != 4 && at != 9)
        return at + 1;
    if (pressed(m, pad, BUTTON_LEFT))
        return at == 0 || at == 5 ? at : at - 1;
    if (pressed(m, pad, BUTTON_DOWN))
        return at >= ROWS_OF ? at : at + ROWS_OF;
    if (pressed(m, pad, BUTTON_UP))
        return at < ROWS_OF ? at : at - ROWS_OF;
    return at;
}

/* $02:AA21 (joueur 1) et $02:ABFE (joueur 2) — S-CPU. Contre l'ordinateur, le joueur choisit d'abord son personnage, puis avec la
 * même manette celui de l'ordinateur. X laisse le hasard choisir. */
void cursor_step(hd_machine *m, unsigned player)
{
    unsigned other = !player;
    bool for_computer = hd_r16(m, alone(other));
    unsigned pad = for_computer ? other : player;
    if (cursor(m, other) != hd_r16(m, of(other, S_CURSOR_SHOWN)))
        return;                                        /* un portrait par trame */
    if (hd_r16(m, of(player, S_ROULETTE))) {
        roulette_step(m, player);
        return;
    }
    bool other_rolls = hd_r16(m, of(other, S_ROULETTE));
    if (!other_rolls) {
        if (for_computer && !(cursor(m, other) & CHOSEN))
            return;
        if (pressed(m, pad, BUTTON_B)) {
            choice_cancel(m, player);
            return;
        }
    }
    if ((cursor(m, player) & CHOSEN) || (for_computer && other_rolls))
        return;
    if (pressed(m, pad, BUTTON_A)) {
        choose(m, player);
        return;
    }
    if (pressed(m, pad, BUTTON_X)) {
        hd_w16(m, of(player, S_ROULETTE), (hd_r16(m, G_RANDOM) & 63) + 67);
        random_step(m);
        hd_w16(m, of(player, S_ROULETTE_TIME), (hd_r16(m, G_RANDOM) & 63) + 71);
        return;
    }
    if (pressed(m, pad, BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT))
        hd_w16(m, S_CURSOR_2_FRONT, player ? hd_r16(m, S_CURSOR_2_FRONT) + 1 : 0);
    int at = cursor(m, player), to = cursor_moved(m, pad, at);
    if (to == at)
        return;
    hd_w16(m, of(player, S_CURSOR), to);
    hd_w16(m, S_CURSOR_AGE + player * 2, 0);
    sound_effect_queue(m, SOUND_CURSOR);
}

/* $02:AE3C (joueur 1) et $02:AED3 (joueur 2) — S-CPU. Grandit en s'ouvrant après chaque mouvement, clignote une fois validé. */
void cursor_draw(hd_machine *m, unsigned player)
{
    static const uint16_t IMAGES[2][2] = { { 0xBA48, 0xBA72 }, { 0xBA56, 0xBA64 } }; /* joueur, puis ordinateur */
    uint32_t image, two = player * 2;
    if (cursor(m, player) & CHOSEN) {
        hd_add16(m, S_BLINK_TIME + two, 1);
        if (hd_r16(m, S_BLINK_TIME + two) == 5) {
            hd_add16(m, S_BLINK + two, 1);
            hd_w16(m, S_BLINK_TIME + two, 0);
        }
        image = (hd_r16(m, S_BLINK + two) & 1u) + 5;
    } else {
        uint16_t age = hd_r16(m, S_CURSOR_AGE + two);
        if (age < 14)
            hd_add16(m, S_CURSOR_AGE + two, 1);
        image = hd_r16(m, 0x02AEB5 + age * 2u) & 7u;
    }
    uint32_t images = 0x020000u | IMAGES[player][hd_r16(m, alone(!player)) != 0];
    uint32_t place = 0x02AF4C + (cursor(m, player) & 15u) * 4;
    const hd_sprite sprite = {
        .image = 0x020000u | hd_r16(m, images + image * 2), .flags = 0x34, .tiles = 0, .x = hd_r16(m, place), .y = hd_r16(m, place + 2)
    };
    sprite_draw(m, &sprite);
}

/* $02:AE20 — S-CPU. Celui qui a bougé le dernier passe devant. */
void cursors_draw(hd_machine *m)
{
    if (hd_r8(m, S_PRESENTED))
        return;
    unsigned first = hd_r8(m, S_CURSOR_2_FRONT) != 0;
    cursor_draw(m, first);
    cursor_draw(m, !first);
}

/* --- Portraits */

static void portraits_map_send(hd_machine *m) { transfer_ask(m, FIRST_MAP, TEXT_MAP, 0x5000, 0x0400); }

/* $02:B084 (joueur 1) et $02:B0D7 (joueur 2) — S-CPU. Nom du personnage montré. */
void portrait_name_draw(hd_machine *m, unsigned player)
{
    uint16_t name = (uint16_t)(hd_r16(m, 0x02AFD4 + (cursor(m, player) & 15u) * 2) + 0x0800);
    map_block_draw(m, name, player ? 0x63AA : 0x6384, 9, 2, 0x2E);
    portraits_map_send(m);
}

void portrait_ask(hd_machine *m, unsigned side, uint16_t character)
{
    uint32_t transfer = side ? 0x94 : 0x8D;
    hd_w16(m, transfer, side ? 0x0800 : 0);
    hd_w16(m, transfer + 2, hd_r16(m, 0x02AFAC + character * 2u) + 0x4000);
    hd_w8(m, transfer + 4, 0x7F);
    hd_w16(m, transfer + 5, 0x0C80);
    hd_set8(m, G_TRANSFERS, side ? 2 : 1);
}

/* $02:B164 (joueur 1) et $02:B195 (joueur 2) — S-CPU. */
void portrait_tiles_send(hd_machine *m, unsigned player) { portrait_ask(m, player, character_chosen(m, player)); }

/* $02:B1F5 (joueur 1) et $02:B224 (joueur 2) — S-CPU. */
void portrait_palette_load(hd_machine *m, unsigned player)
{
    uint32_t from = 0x7F0000u | hd_r16(m, 0x02AFC0 + character_chosen(m, player) * 2u);
    hd_copy(m, G_PALETTES + (player ? 0x60 : 0x40), from, 0x20);
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $02:B1C6 — S-CPU. Portrait et nom de chaque curseur qui a bougé. */
void portraits_update(hd_machine *m)
{
    for (unsigned player = 0; player < 2; player++) {
        uint16_t at = cursor(m, player);
        if (at == hd_r16(m, of(player, S_CURSOR_SHOWN)))
            continue;
        hd_w16(m, of(player, S_CURSOR_SHOWN), at);
        portrait_name_draw(m, player);
        portrait_tiles_send(m, player);
        portrait_palette_load(m, player);
    }
}

/* $02:B253 — S-CPU. Efface les portraits ; les couleurs de la carte des décors attendent leur fondu. */
void portraits_clear(hd_machine *m)
{
    for (unsigned player = 0; player < 2; player++) {
        map_block_size(m, 10, 14, 0x2C);
        map_block_copy(m, 0x1820, player ? 0x60AA : 0x6082);
    }
    hd_copy(m, 0x0340, 0x03B56A, 0x80);
    hd_w16(m, G_SCROLL_Y_2, 0x0100);
    portraits_map_send(m);
}

/* --- Sablier : le temps qui reste */

/* $02:A9EF — S-CPU. Le combat commence quand il n'en reste plus. */
void select_time_step(hd_machine *m)
{
    if (hd_r8(m, M_STEP) < STEP_FIGHTERS)
        return;
    if (hd_r16(m, S_TIME_LEFT))
        hd_add16(m, S_TIME_LEFT, -1);
    else
        hd_w8(m, M_STEP, STEP_LEAVE);
}

/* $02:B002 — S-CPU. Le personnage assis à côté du sablier : deux images, plus vite à partir de 720 trames ; une troisième à 119, qui
 * reste. */
void hourglass_step(hd_machine *m)
{
    enum { HURRY = 0x02D0, LAST = 0x77, LAST_IMAGE = 0x1010 };
    uint16_t left = hd_r16(m, S_TIME_LEFT), image = LAST_IMAGE;
    if (left < LAST)
        return;
    if (left != LAST) {
        if (hd_r8(m, G_FRAME) & (left < HURRY ? 3 : 15))
            return;
        hd_add16(m, S_HOURGLASS_IMAGE, 1);
        image = hd_r16(m, 0x02AFE8 + (hd_r16(m, S_HOURGLASS_IMAGE) & 1u) * 2);
    }
    map_block_draw(m, (uint16_t)(image + 0x0800), 0x60DA, 8, 12, 0x30);
    transfer_ask(m, FIRST_MAP, TEXT_MAP + 0xC0, 0x5060, 0x0340);
}

/* $02:ADE0 — S-CPU. Image qui suit le sablier. Rôle supposé : le sable qui coule. */
void hourglass_sand_draw(hd_machine *m)
{
    if (!(hd_r8(m, G_FRAME) & 3)) {
        hd_add16(m, S_SAND_IMAGE, 1);
        if (hd_r16(m, S_SAND_IMAGE) >= 3)
            hd_w16(m, S_SAND_IMAGE, 0);
    }
    const hd_sprite sand = {
        .image = 0x020000u | hd_r16(m, 0x02BA40 + hd_r16(m, S_SAND_IMAGE) * 2u), .flags = 0x30, .tiles = 0, .x = 0x70,
        .y = hd_r16(m, S_SAND_Y)
    };
    sprite_draw(m, &sand);
}

/* --- Choix du décor */

/* $02:A8F4 — S-CPU. Donne au combat tout ce qui a été choisi. */
void choices_apply(hd_machine *m)
{
    static const uint16_t KI[2] = { M_KI_1, M_KI_2 }, ATTACK[2] = { M_ATTACK_1, M_ATTACK_2 }, DEFENSE[2] = { M_DEFENSE_1, M_DEFENSE_2 };
    enum { COMPUTER = 0x10, PRACTICE = 3 };
    for (unsigned player = 0; player < 2; player++) {
        uint16_t fighter = fighter_of(player), character = character_chosen(m, player);
        hd_w16(m, fighter, character);
        hd_w16(m, S_POSE_TIME + player * 2, hd_r16(m, 0x02AFEE + character * 2u));
        hd_w16(m, fighter + FT_KI, hd_r16(m, KI[player]));
        hd_w8(m, fighter + FT_ATTACK_BONUS, hd_r8(m, ATTACK[player]));
        hd_w8(m, fighter + FT_DEFENSE_BONUS, hd_r8(m, DEFENSE[player]));
        hd_w8(m, fighter + FT_LEVEL, hd_r8(m, M_LEVEL) - 1);
    }
    if (hd_r16(m, M_ALONE_1))
        hd_w8(m, PLAYER_2 + FT_FLAGS_26, COMPUTER);
    else if (hd_r16(m, M_ALONE_2))
        hd_w8(m, PLAYER_1 + FT_FLAGS_26, COMPUTER);

    uint32_t stage = hd_r16(m, S_STAGE);
    int color = hd_r8(m, O_STAGE_COLOR), random = hd_r8(m, G_RANDOM) & 3;
    if (!hd_r8(m, O_KNOCK_AWAY)) {                     /* suites de décors : trois par lieu */
        color = color & 3 ? color & 3 : random ? random : 1;
        hd_w8(m, G_CIRCUIT, hd_r8(m, 0x02A9D1 + (uint32_t)(color - 1) * 5 + stage));
    } else {                                           /* décor unique : certains n'ont qu'une couleur */
        int number = hd_r8(m, 0x02A9E0 + stage);
        color = color ? color - 1 : random ? random - 1 : 0;
        hd_w8(m, G_CIRCUIT, number >= 16 || number == 12 ? number : number + color);
    }
    if (hd_r8(m, G_GAME_TYPE) == PRACTICE)
        hd_w8(m, PLAYER_2 + FT_FLAGS_26, 0);
}

/* Palette d'un lieu sur la carte : cinq lieux, ou quatorze décors si l'on n'en change pas pendant le combat. */
void stage_block_add(hd_machine *m, uint16_t stage, int amount)
{
    uint32_t two = stage * 2u;
    if (hd_r8(m, O_KNOCK_AWAY)) {
        map_block_size(m, 4, 4, 0x38);
        map_block_add(m, hd_r16(m, 0x02B405 + two), amount);
        return;
    }
    map_block_size(m, (uint16_t)(hd_r16(m, 0x02B3DD + two) + 1), (uint16_t)(hd_r16(m, 0x02B3E7 + two) + 1), hd_r16(m, 0x02B3FB + two));
    map_block_add(m, hd_r16(m, 0x02B3F1 + two), amount);
}

/* $02:B421 (lieux) et $02:B493 (décors) — S-CPU. Éclaire le nouveau choix, éteint le précédent. */
void stage_cursor_show(hd_machine *m)
{
    uint16_t stage = hd_r16(m, S_STAGE), shown = hd_r16(m, S_STAGE_SHOWN);
    if (stage == shown)
        return;
    stage_block_add(m, stage, -0x0800);
    stage_block_add(m, shown, 0x0800);
    hd_w16(m, S_STAGE_SHOWN, stage);
    transfer_ask(m, SECOND_MAP, STAGE_MAP + 0x80, 0x5840, 0x0340);
}

/* $02:A844 — S-CPU. Une table de voisins par direction ; bit 7 : pas de voisin. */
void stage_choose(hd_machine *m)
{
    static const struct { uint16_t button; uint32_t places, stages; } WAYS[] = {
        { BUTTON_LEFT, 0x02A7FD, 0x02A81A }, { BUTTON_RIGHT, 0x02A7F8, 0x02A80C },
        { BUTTON_DOWN, 0x02A807, 0x02A836 }, { BUTTON_UP, 0x02A802, 0x02A828 }
    };
    if (pressed_any(m, BUTTON_A)) {
        step_next(m);
        hd_add8(m, S_WAITING, 1);
        sound_effect_queue(m, SOUND_CHOOSE);
        return;
    }
    for (int i = 0; i < 4; i++) {
        if (!pressed_any(m, WAYS[i].button))
            continue;
        uint8_t next = hd_r8(m, (hd_r8(m, O_KNOCK_AWAY) ? WAYS[i].stages : WAYS[i].places) + hd_r16(m, S_STAGE));
        if (next & 0x80)
            continue;
        hd_w8(m, S_STAGE, next);
        sound_effect_queue(m, SOUND_CURSOR);
        stage_cursor_show(m);
        return;
    }
}

/* --- Présentation des deux combattants */

/* $02:9373 — S-CPU. Demi-largeur d'un rond de rayon `radius` à la hauteur `row` : table d'un quart de cercle $02:94B5. */
static uint8_t half_width(hd_machine *m, uint8_t row, uint8_t radius)
{
    uint8_t part = hd_r8(m, 0x0294B5 + ((uint32_t)row << 8) / radius / 2);
    return (uint8_t)(part * radius >> 8);
}

/* $02:B2CA (joueur 1) et $02:B328 (joueur 2) — S-CPU. Rond de lumière aux pieds d'un combattant, une ligne sur quatre en hauteur :
 * il est écrasé. */
void spotlight_draw(hd_machine *m, unsigned player)
{
    enum { TOP = 0x02F4, BOTTOM = 0x0330, CENTER = 0x28, SECOND = 0xB0 };
    uint8_t radius = hd_r8(m, S_RADIUS), away = player ? SECOND : 0;
    uint32_t windows = WINDOWS + player * 2;
    for (uint32_t row = 0x20, line = 0; row; row -= 4, line += 4) {
        uint8_t width = row < radius ? half_width(m, (uint8_t)row, radius) : 0;
        hd_w16(m, S_HALF_WIDTH, width);
        for (int side = 0; side < 2; side++) {
            uint32_t at = windows + (side ? BOTTOM - line : TOP + line);
            hd_w8(m, at, CENTER + 1 - width + away);
            hd_w8(m, at + 1, CENTER + width + away);
        }
    }
    hd_w8(m, S_ROUND, 0);
}

static void fighter_pose(hd_machine *m, uint16_t fighter)
{
    uint16_t place = animation_step(m, fighter);
    fighter_run_state(m, fighter, place);
    fighter_graphics_update(m, fighter);
}

static void fighters_show(hd_machine *m)
{
    objects_update(m);
    fighters_draw(m);
}

/* $02:A7C5 — S-CPU. Le joueur 1 attend quand une carte part à la prochaine trame. */
void presentation_step(hd_machine *m)
{
    if (!(hd_r8(m, G_TRANSFERS) & 0x14))
        fighter_pose(m, PLAYER_1);
    fighter_pose(m, PLAYER_2);
    fighters_show(m);
}

static void first_presentation_step(hd_machine *m)
{
    fighter_pose(m, PLAYER_1);
    fighters_show(m);
}

static bool time_passed(hd_machine *m, int limit)
{
    hd_add8(m, M_TIME, 1);
    return hd_r8(m, M_TIME) >= limit;
}

static void fighters_chosen(hd_machine *m)
{
    if (!time_passed(m, 60))
        return;
    hd_w8(m, M_TIME, 0);
    step_next(m);
    hd_add8(m, S_PRESENTED, 1);
    hd_w16(m, M_FADE, FADE_FULL);
    palettes_keep(m, 0x20, 0x80);
    choices_apply(m);
    fighter_extra_restore(m, PLAYER_1);
}

/* Les dix visages s'en vont vers le bas, les fenêtres avec eux ; puis les combattants prennent leur place, celui du joueur 2 hors
 * de l'image. */
static void portraits_leave(hd_machine *m)
{
    static const struct { uint16_t at, value; } PLACES_OF[] = {
        { PLAYER_1 + FT_SCREEN_X + 1, 0x28 }, { PLAYER_2 + FT_SCREEN_X + 1, 0xD8 }, { PLAYER_1 + FT_SCREEN_Y + 1, 0xC8 },
        { PLAYER_2 + FT_SCREEN_Y + 1, 0x0180 }, { I_FLAGS, 0 }, { PLAYER_1 + FT_NEW_RAW, 0 }, { PLAYER_1 + FT_HELD_RAW, 0 },
        { PLAYER_2 + FT_NEW_RAW, 0 }, { PLAYER_2 + FT_HELD_RAW, 0 }, { PLAYER_1 + FT_X_INT, 0xC0 }, { PLAYER_2 + FT_X_INT, 0x0140 }
    };
    enum { STATE_POSE = 0x3C };
    if (hd_r8(m, G_FRAME) & 3)
        return;
    if (hd_r8(m, G_SCROLL_Y_2) != 0x20) {
        hd_add8(m, G_SCROLL_Y_2, 1);
        for (uint32_t i = 4; i <= 10; i += 2)
            hd_add8(m, WINDOW_BANDS + i, i & 2 ? 1 : -1);
        return;
    }
    step_next(m);
    for (unsigned player = 0; player < 2; player++) {
        uint16_t fighter = fighter_of(player);
        fighter_init(m, fighter, hd_r8(m, fighter));
        fighter_set_state(m, fighter, STATE_POSE);
    }
    for (unsigned i = 0; i < sizeof PLACES_OF / sizeof *PLACES_OF; i++)
        hd_w16(m, PLACES_OF[i].at, PLACES_OF[i].value);
}

static void hourglass_descend(hd_machine *m)
{
    enum { BOTTOM = 0xA8 };
    if (!hd_r8(m, S_HURRIED) && pressed_any(m, BUTTON_A))
        hd_add8(m, S_HURRIED, 1);
    hd_add8(m, G_SCROLL_Y, -2);
    if (hd_r8(m, G_SCROLL_Y) != BOTTOM) {
        hd_add8(m, S_SAND_Y, 2);
        return;
    }
    step_next(m);
    hd_w8(m, P_TM, 0x17);
    m->hardware->write(m, 0x2123, 0x0F);
    m->hardware->write(m, 0x2124, 0x0F);
    hd_w8(m, P_WOBJSEL, 0);
    m->hardware->write(m, 0x212A, 0xFF);
    hd_w8(m, P_HDMA, 0x0B);
    fighter_graphics_load(m, PLAYER_2);
}

static void first_light(hd_machine *m)
{
    if (hd_r8(m, S_RADIUS) < 0x21) {
        hd_add8(m, S_RADIUS, 1);
        spotlight_draw(m, 0);
        return;
    }
    step_next(m);
    fighters_palettes_load(m);
    hd_w8(m, PLAYER_1 + FT_SPRITE_PALETTE, 0);
    hd_w8(m, PLAYER_2 + FT_SPRITE_PALETTE, 2);
    hd_w8(m, S_RADIUS, 0);
    fighter_extra_restore(m, PLAYER_2);
}

/* Au bout de sa présentation, le combattant se met en garde. Table $02:A3DE : seul Gotenks passe par un autre état. */
static void pose_end(hd_machine *m, unsigned player)
{
    if (!hd_r8(m, S_HURRIED) && !time_passed(m, hd_r8(m, S_POSE_TIME + player * 2)))
        return;
    fighter_set_state(m, fighter_of(player), hd_r8(m, 0x02A3DE + hd_r8(m, fighter_of(player)) * 2u));
    step_next(m);
    hd_w8(m, M_TIME, 0);
}

static void second_light(hd_machine *m)
{
    if (hd_r8(m, S_RADIUS) >= 0x20) {
        step_next(m);
        hd_w8(m, PLAYER_2 + FT_FLAGS_28, 0);
    }
    hd_add8(m, S_RADIUS, 1);
    spotlight_draw(m, 1);
}

/* --- Trame */

typedef bool fade(hd_machine *m, uint16_t from, uint16_t to);

/* Un cran de fondu une trame sur deux ; vrai quand il est fini. */
static bool faded(hd_machine *m, fade *way, uint16_t from, uint16_t to)
{
    if ((hd_r8(m, G_FRAME) & 1) || !way(m, from, to))
        return false;
    step_next(m);
    return true;
}

/* $02:A0C6 — S-CPU. Une trame du choix des combattants, du décor et des réglages. */
int select_frame(hd_machine *m)
{
    if (!hd_r8(m, S_WAITING)) {
        select_time_step(m);
        palette_scripts_step(m);
    }
    hourglass_sand_draw(m);
    cursors_draw(m);
    hourglass_step(m);

    int step = hd_r8(m, M_STEP);
    switch (step) {
    case STEP_START: effects_start(m); return NO_MODE;
    case STEP_LIGHT: light_up_every(m, 2); return NO_MODE;
    case STEP_FIGHTERS:
        cursor_step(m, 0);
        cursor_step(m, 1);
        portraits_update(m);
        return NO_MODE;
    case STEP_CHOSEN: fighters_chosen(m); return NO_MODE;
    case STEP_PORTRAITS_OUT: portraits_leave(m); return NO_MODE;
    case STEP_PORTRAITS_DARK:
        if (faded(m, palettes_fade_out, 0x20, 0xC0)) {
            portraits_clear(m);
            fighter_graphics_load(m, PLAYER_1);
            hd_add8(m, S_SAND_Y, 2);
        }
        return NO_MODE;
    case STEP_HOURGLASS_DOWN: hourglass_descend(m); return NO_MODE;
    case STEP_LIGHT_1: first_light(m); return NO_MODE;
    case STEP_POSE_1:
        pose_end(m, 0);
        first_presentation_step(m);
        return NO_MODE;
    case STEP_LIGHT_2:
        second_light(m);
        first_presentation_step(m);
        return NO_MODE;
    case STEP_POSE_2:
        pose_end(m, 1);
        hd_w16(m, PLAYER_2 + FT_SCREEN_Y + 1, 0xC8);
        break;
    case STEP_REST:
        if (time_passed(m, 8)) {
            step_next(m);
            hd_w8(m, M_TIME, 0);
        }
        break;
    case STEP_STAGES_IN:
        if (faded(m, palettes_fade_in, 0x40, 0xC0)) {
            hd_w8(m, S_WAITING, 0);
            hd_w16(m, M_FADE, FADE_FULL);
        }
        break;
    case STEP_STAGES: stage_choose(m); break;
    case STEP_STAGES_OUT:
        if (faded(m, palettes_fade_out, 0x40, 0xC0)) {
            settings_page_draw(m);
            settings_line_show(m);
            hd_w8(m, P_TM, 0x15);
            hd_w16(m, 0x1A23, 2);
        }
        break;
    case STEP_SETTINGS_IN:
        if (faded(m, palettes_fade_in, 0x20, 0x40))
            hd_w8(m, S_WAITING, 0);
        break;
    case STEP_SETTINGS:
        if (settings_step(m))
            step_next(m);
        presentation_step(m);
        settings_draw(m);
        settings_line_show(m);
        return NO_MODE;
    case STEP_LEAVE: {
        int mode = leave_to(m, MODE_FIGHT);
        if (mode != NO_MODE) {                         /* aussi quand le temps est écoulé avant les choix */
            choices_apply(m);
            return mode;
        }
        if (!hd_r8(m, S_PRESENTED))
            return NO_MODE;
        break;
    }
    case STEP_TO_TITLE: return leave_to(m, MODE_TITLE);
    default: return NO_MODE;
    }
    presentation_step(m);
    return NO_MODE;
}
