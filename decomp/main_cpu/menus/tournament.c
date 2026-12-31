#include "tournament.h"
#include "compression.h"
#include "dialogue.h"
#include "display.h"
#include "entries.h"
#include "fight_start.h"
#include "fighter.h"
#include "menu.h"
#include "menus.h"
#include "palettes.h"
#include "quote.h"
#include "select.h"
#include "sound.h"
#include "text_map.h"

enum { MUSIC = 0x0E, TILES = 0x2000, FACES_AT = 0x02AF9C, HIDDEN_FACE = 0x1020 };
enum { VOICE_WON = 0x32, VOICE_LOST = 0x31 };

static uint32_t entrant_at(unsigned entrant) { return T_ENTRANT + (entrant & 7) * 2; }
static uint32_t current(const hd_machine *m) { return entrant_at(hd_r8(m, T_CURRENT)); }
static unsigned current_place(const hd_machine *m) { return hd_r16(m, current(m)) & 15u; }
static bool computer(const hd_machine *m, unsigned entrant) { return hd_r16(m, entrant_at(entrant)) & T_COMPUTER; }

/* L'un des deux concurrents du combat `match`, `second` valant 0 ou 1. */
static unsigned opponent(const hd_machine *m, unsigned match, unsigned second)
{
    return hd_r8(m, T_BRACKET + match * 2u + second) & 7u;
}

/* --- Portraits */

/* $02:CE5F — S-CPU. Cadre du grand portrait. */
void entrant_frame_draw(hd_machine *m, uint16_t frame, uint16_t at)
{
    map_block_place(m, TILES, frame, (uint16_t)(0x6000 + at), 9, 11, 0x2E);
}

/* $02:CECF — S-CPU. */
void entrants_map_send(hd_machine *m) { transfer_ask(m, FIRST_MAP, TEXT_MAP, 0x5000, 0x0700); }

/* $02:CE88 — S-CPU. */
void entrant_name_draw(hd_machine *m, uint16_t at)
{
    uint16_t name = (uint16_t)(hd_r16(m, 0x02AFD4 + current_place(m) * 2) + 0x0800);
    map_block_place(m, TILES, name, (uint16_t)(0x6000 + at), 9, 2, 0x2E);
    entrants_map_send(m);
}

/* $02:D000 — S-CPU. */
void entrant_tiles_send(hd_machine *m) { portrait_ask(m, 0, character_at(m, current_place(m))); }

/* $02:D039 — S-CPU. Une seule palette est envoyée. */
void entrant_palette_load(hd_machine *m)
{
    uint32_t from = 0x7F0000u | hd_r16(m, 0x02AFC0 + character_at(m, current_place(m)) * 2u);
    hd_copy(m, G_PALETTES + 0x40, from, 0x20);
    hd_w16(m, 0x9D, G_PALETTES + 0x40);
    hd_w16(m, 0x9B, 0x20);
    hd_w16(m, 0x9F, 0x20);
    hd_set8(m, G_TRANSFERS, 0x40);
}

static void face_draw(hd_machine *m, unsigned entrant, bool hidden)
{
    uint32_t place = hd_r16(m, entrant_at(entrant)) & 15u;
    uint16_t face = hidden ? HIDDEN_FACE : hd_r16(m, 0x02AF88 + place * 2);
    map_block_place(m, TILES, (uint16_t)(face + 0x0800), (uint16_t)(0x6000 + hd_r16(m, FACES_AT + (entrant & 7) * 2)), 4, 4, 0x38);
}

/* $02:CEE9 — S-CPU. Petit visage du concurrent, à sa place dans le tableau. */
void entrant_face_draw(hd_machine *m, unsigned entrant) { face_draw(m, entrant, false); }

/* $02:D40E — S-CPU. Tuiles et palettes des dix portraits, dans le tampon en $7F. */
void portraits_load(hd_machine *m)
{
    tiles_load(m, 0x03B5EA, 0x1000);
    hd_copy(m, 0x7F0000, 0x038140, 0x0280);
    hd_add16(m, G_UPLOAD_LATER, 1);
    tiles_load(m, 0x03E6E3, 0x1000);
    tiles_load(m, 0x03E940, 0x0400);
    tiles_load(m, 0x03EB17, 0x0C00);
    portraits_tiles_load(m);
    hd_w16(m, G_UPLOAD_LATER, 0);
}

/* --- Préparations communes */

/* Le deuxième plan ne sert qu'au tableau : il en porte les traits. */
static void screen_setup(hd_machine *m, bool lines)
{
    const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 9 }, { P_TM, lines ? 0x17 : 0x15 }, { P_TS, 0 }, { P_BG12NBA, 0x20 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x50 }, { P_BG2SC, 0x54 },
        { P_BG3SC, 0x58 }, { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_MOSAIC, 0 }, { P_HDMA, 0 }
    };
    music_change(m, MUSIC);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++) {
        if (lines || DISPLAY[i].copy != P_BG2SC)
            display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    }
    for (uint32_t i = 0; i < 12; i += lines ? 4 : 8) {
        hd_w16(m, G_SCROLLS + i, 0);
        hd_w16(m, G_SCROLLS + i + 2, 4);
    }
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_w16(m, G_TEXT_FLIP, 0);
    hd_w16(m, G_TEXT_COLOR, TILES);
    for (uint32_t i = 0; i < 0x1800; i++) {
        hd_w8(m, G_DECODED + i, 0);
        hd_w8(m, TEXT_MAP + i, 0);
    }
    hd_w16(m, G_DECODED_SIZE, 0x1000);
    vram_upload_7e8000(m, 0x5000);
}

static void faces_draw(hd_machine *m)
{
    for (unsigned entrant = 0; entrant < ENTRANTS; entrant++)
        entrant_face_draw(m, entrant);
}

/* --- Inscription */

/* $02:BE74 — S-CPU. L'original finit par une boucle sans fin, en $02:C01A, qui tire des nombres au hasard. */
void entry_setup(hd_machine *m)
{
    static const uint16_t CLEARED[] = {
        M_TIME, M_STEP, T_ROULETTE, T_CURRENT, T_ENTRANT, T_ENTRANT + 2, T_ENTRANT + 4, T_ENTRANT + 6, T_ENTRANT + 8, T_ENTRANT + 10,
        T_ENTRANT + 12, T_ENTRANT + 14, T_MATCH, 0x1AD9, 0x1ADB, 0x1ADD, T_LINE_TIME, 0x1AE1, T_ROULETTE_TIME, T_CURSOR_AGE, T_BLINK_TIME,
        T_BLINK, T_AUTO_TIME, T_AUTO, T_COUNT
    };
    static const palette_place PALETTES[] = { { 0x33, 0x80 }, { 0x39, 0 }, { 0x35, 0x140 } };
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    screen_setup(m, false);
    text_draw(m, 0x06816A, 0x0280);
    map_upload(m, 0x5800, 0x0800);
    tiles_load(m, 0x03E363, 0x6500);
    tiles_load(m, 0x07877D, 0x3000);
    palettes_setup(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    portraits_load(m);
    map_clear(m, 0, 0x0800);
    entrant_frame_draw(m, FRAME_LEFT, 0x0244);
    entrant_name_draw(m, 0x0504);
    entrant_tiles_send(m);
    entrant_palette_load(m);
    faces_draw(m);
    hd_w8(m, T_CURRENT, 0);
    mode_ready(m);
}

/* Start : les inscriptions se font toutes seules, chacune confiée à l'ordinateur puis tirée au hasard. */
static void entries_automatic(hd_machine *m)
{
    if (!hd_r8(m, T_AUTO))
        return;
    hd_add8(m, T_AUTO_TIME, 1);
    uint8_t time = hd_r8(m, T_AUTO_TIME);
    if (time == 1 || time == 16) {
        uint32_t pads = time == 1 ? G_NEW_PADS + 1 : G_NEW_PADS;   /* Y, puis X, enfoncés sur les deux manettes */
        hd_w8(m, pads, 0x40);
        hd_w8(m, pads + 2, 0x40);
    } else if (time >= 0xE0) {
        hd_w8(m, T_AUTO_TIME, 0);
    }
}

static void place_change(hd_machine *m, int by)
{
    uint8_t place = hd_r8(m, current(m));
    hd_w8(m, current(m), by < 0 ? (place ? place - 1 : 9) : place < 9 ? place + 1 : 0);
}

/* $02:D101 — S-CPU. Inscription d'un concurrent, avec l'une ou l'autre manette. */
void entrant_step(hd_machine *m)
{
    enum { NEXT_AFTER = 0x40 };
    entries_automatic(m);
    if (hd_r8(m, T_COUNT)) {
        hd_add8(m, T_COUNT, -1);
        if (hd_r8(m, T_COUNT))
            return;
        if (hd_r8(m, T_CURRENT) >= ENTRANTS - 1) {
            step_next(m);
        } else {
            hd_add8(m, T_CURRENT, 1);
            hd_w8(m, T_CURSOR_AGE, 0);
        }
        return;
    }
    if (hd_r8(m, T_ROULETTE)) {
        if (hd_r8(m, G_FRAME) & 1)
            return;
        hd_add8(m, T_ROULETTE_TIME, -1);
        if (hd_r8(m, T_ROULETTE_TIME)) {
            place_change(m, 1);
        } else {
            hd_w8(m, T_ROULETTE, 0);
            hd_w16(m, T_COUNT, NEXT_AFTER);
        }
        return;
    }
    if (pressed_any(m, BUTTON_START)) {
        sound_effect_queue(m, SOUND_CHOOSE);
        hd_w16(m, T_AUTO, 1);
    } else if (pressed_any(m, BUTTON_A)) {
        sound_effect_queue(m, SOUND_CHOOSE);
        hd_w16(m, T_COUNT, NEXT_AFTER);
    } else if (pressed_any(m, BUTTON_B)) {
        sound_effect_queue(m, SOUND_MENU_CHOOSE);
        music_fade(m);
        hd_w8(m, M_STEP, 4);
    } else if (pressed_any(m, BUTTON_UP)) {
        sound_effect_queue(m, SOUND_CURSOR);
        place_change(m, -1);
    } else if (pressed_any(m, BUTTON_DOWN)) {
        sound_effect_queue(m, SOUND_CURSOR);
        place_change(m, 1);
    } else if (pressed_any(m, BUTTON_X)) {
        sound_effect_queue(m, SOUND_CHOOSE);
        int time = hd_r8(m, 0x02D635 + (hd_r8(m, G_RANDOM) & 15u)) + 0x29;
        hd_w8(m, T_ROULETTE_TIME, time);
        hd_w8(m, T_ROULETTE, time);
    } else if (pressed_any(m, BUTTON_Y)) {
        sound_effect_queue(m, SOUND_CHOOSE);
        hd_w8(m, current(m) + 1, hd_r8(m, current(m) + 1) ^ 0x80);
        hd_w8(m, T_CURSOR_AGE, 0);
    }
}

/* $02:D07F — S-CPU. Curseur du concurrent qui s'inscrit : s'ouvre, puis clignote une fois le choix fait. */
void entrant_cursor_draw(hd_machine *m)
{
    uint32_t entrant = hd_r8(m, T_CURRENT) & 7u, image;
    uint16_t count = hd_r16(m, T_COUNT), age = hd_r16(m, T_CURSOR_AGE);
    if (count && (count & 7) < 4)
        return;
    if (!count && age < 14) {
        hd_add16(m, T_CURSOR_AGE, 1);
        image = (hd_r8(m, T_CURRENT) & 1 ? 0x02BA56 : 0x02BA48) + hd_r16(m, 0x02AEB5 + age * 2u) * 2u;
    } else {
        image = (computer(m, entrant) ? 0x02D676 : 0x02D666) + entrant * 2;
    }
    uint32_t place = 0x02D646 + entrant * 4;
    const hd_sprite sprite = {
        .image = 0x020000u | hd_r16(m, image), .flags = 0x34, .tiles = 0, .x = hd_r16(m, place), .y = hd_r16(m, place + 2)
    };
    sprite_draw(m, &sprite);
}

/* $02:D3D5 — S-CPU. « 1 » à « 8 », ou l'ordinateur, sur le visage d'un inscrit. */
void entrant_label_draw(hd_machine *m, unsigned entrant, bool is_computer)
{
    uint32_t two = (entrant & 15) * 2;
    const hd_sprite label = {
        .image = 0x020000u | hd_r16(m, (is_computer ? 0x02D696 : 0x02D686) + two), .flags = 0x34, .tiles = 0,
        .x = hd_r16(m, 0x02D6A6 + two), .y = hd_r16(m, 0x02D6B6 + two)
    };
    sprite_draw(m, &label);
}

/* $02:D354 — S-CPU. */
void entrants_labels_draw(hd_machine *m)
{
    unsigned count = hd_r8(m, T_CURRENT);
    if (hd_r8(m, M_STEP) >= 8 || count > ENTRANTS)
        return;
    while (count-- > 0)
        entrant_label_draw(m, count, computer(m, count));
}

/* $02:C021 — S-CPU. Une trame de l'inscription. */
int entry_frame(hd_machine *m)
{
    enum { STEP_START, STEP_LIGHT, STEP_ENTRIES, STEP_LEAVE, STEP_DARK, STEP_TO_TITLE };
    entrants_labels_draw(m);
    switch (hd_r8(m, M_STEP) & 15) {
    case STEP_START:
        backdrop_start(m);
        hd_w8(m, P_HDMA, 2);
        step_next(m);
        break;
    case STEP_LIGHT: light_up_every(m, 2); break;
    case STEP_ENTRIES:
        entrant_step(m);
        entrant_cursor_draw(m);
        entrant_name_draw(m, 0x0504);
        entrant_tiles_send(m);
        entrant_palette_load(m);
        entrant_face_draw(m, hd_r8(m, T_CURRENT));
        break;
    case STEP_LEAVE:
        if (hd_r8(m, G_FRAME) & 1)
            break;
        if (hd_r8(m, P_INIDISP) & 15) {
            hd_add8(m, P_INIDISP, -1);
            break;
        }
        music_fade(m);
        return MODE_TABLE;
    case STEP_DARK: light_down_every(m, 6); break;
    case STEP_TO_TITLE: return MODE_TITLE;
    default: break;
    }
    return NO_MODE;
}

/* --- Traits du tableau. Celui du combat `match` part du concurrent, ou du côté, qui l'a gagné. */

typedef struct {
    uint32_t tiles, path;      /* huit images par case, puis les cases */
    unsigned cells;
} line_way;

/* Deux chemins par combat, selon le vainqueur. Les tables se suivent en ROM et débordent l'une sur l'autre, exprès : un chemin de huit
 * cases lit la fin de ses images dans la table suivante. */
static line_way line_of(const hd_machine *m, unsigned match)
{
    static const struct { line_way ways[2]; uint8_t second_from; } LINES[MATCHES] = {
        { { { 0x02C3B1, 0x02C7C5, 8 }, { 0x02C411, 0x02C7D5, 7 } }, 1 }, { { { 0x02C461, 0x02C7E3, 7 }, { 0x02C4B1, 0x02C7F1, 8 } }, 3 },
        { { { 0x02C531, 0x02C801, 8 }, { 0x02C591, 0x02C811, 7 } }, 5 }, { { { 0x02C5E1, 0x02C81F, 7 }, { 0x02C631, 0x02C82D, 8 } }, 7 },
        { { { 0x02C6B1, 0x02C83D, 8 }, { 0x02C72B, 0x02C84D, 8 } }, 2 }, { { { 0x02C6B1, 0x02C85D, 8 }, { 0x02C72B, 0x02C86D, 8 } }, 6 },
        { { { 0x02C7A5, 0, 1 }, { 0x02C7B5, 0, 1 } }, 4 }
    };
    unsigned winner = hd_r8(m, T_WINNERS - 1u + match) & 7u;
    return LINES[match - 1].ways[winner >= LINES[match - 1].second_from];
}

/* $02:C87D, $02:C8BC, $02:C8FB, $02:C93A, $02:C979, $02:C9B8 (combats 1 à 6) et $02:C9F7 (finale) — S-CPU. Case atteinte par le trait
 * qui avance, et son image. */
line_point match_line_at(const hd_machine *m, unsigned match, uint16_t at)
{
    line_way way = line_of(m, match);
    if (match == MATCHES)
        return (line_point){ .tile = hd_r16(m, way.tiles + (at & 7u) * 2), .cell = way.tiles == 0x02C7A5 ? 0x02E0 : 0x04A0 };
    return (line_point){ .tile = hd_r16(m, way.tiles + (at & 63u) * 2), .cell = hd_r16(m, way.path + (at >> 3) * 2u) };
}

static void lines_send(hd_machine *m) { transfer_ask(m, SECOND_MAP, LINE_MAP, 0x5400, 0x0600); }

/* $02:CA1F, $02:CA74, $02:CACC, $02:CB21, $02:CB76 et $02:CBD2 — S-CPU. Trait entier d'un des combats 1 à 6. À la dernière case des
 * demi-finales, l'original pose l'image qui précède celle où s'arrête l'animation. */
void match_line_draw(hd_machine *m, unsigned match)
{
    enum { HALF_FINALS = 5, LAST_CELL = 7, BEFORE_LAST_IMAGE = 59 };
    unsigned cells = line_of(m, match).cells;
    for (unsigned cell = 0; cell < cells; cell++) {
        unsigned at = match >= HALF_FINALS && cell == LAST_CELL ? BEFORE_LAST_IMAGE : cell * 8 + 7;
        line_point point = match_line_at(m, match, (uint16_t)at);
        hd_w16(m, LINE_MAP + (uint32_t)point.cell, point.tile);
    }
}

/* $02:CC2E — S-CPU. Traits des combats d'avant le dernier. */
void match_lines_draw(hd_machine *m)
{
    unsigned match = hd_r16(m, T_MATCH);
    if (match < 2 || match > MATCHES)
        return;
    while (--match > 0)
        match_line_draw(m, match);
    lines_send(m);
}

/* $02:CC82 — S-CPU. Un huitième de case toutes les quatre trames. La finale allume les deux moitiés d'une même rangée. */
void match_line_step(hd_machine *m)
{
    if (hd_r8(m, T_COUNT) >= hd_r8(m, T_LINE_END)) {
        step_next(m);
        return;
    }
    hd_add16(m, T_LINE_TIME, 1);
    if (hd_r16(m, T_LINE_TIME) == 4) {
        hd_w16(m, T_LINE_TIME, 0);
        hd_add16(m, T_LINE, 1);
        hd_add16(m, T_COUNT, 1);
    }
    unsigned match = hd_r16(m, T_MATCH);
    if (match < 1 || match > MATCHES)
        return;
    line_point point = match_line_at(m, match, hd_r16(m, T_LINE));
    hd_w16(m, LINE_MAP + (uint32_t)point.cell, point.tile);
    if (match == MATCHES)
        hd_w16(m, LINE_MAP + (uint32_t)point.cell - 2, point.tile | 0x4000);
    lines_send(m);
}

/* --- Combats */

/* $02:D323 — S-CPU. Numéro d'un concurrent, ou l'ordinateur. */
void number_place(hd_machine *m, uint16_t at, unsigned number, bool is_computer)
{
    tile16_place(m, (uint16_t)(0x0800 + at), is_computer ? TILE_COMPUTER : hd_r16(m, 0x02D311 + number * 2));
}

/* $02:D254 — S-CPU. Annonce du combat, avec ses deux adversaires, ou de la victoire. Règle aussi la suite de décors. */
void match_text_draw(hd_machine *m)
{
    enum { FIRST = 0x1AD9, MATCH = 0x1ADB, SECOND = 0x1ADD, LEFT = 0x03D0, RIGHT = 0x03E8 };
    unsigned match = hd_r8(m, T_MATCH), first = hd_r8(m, T_BRACKET + match * 2), second = hd_r8(m, T_BRACKET + 1 + match * 2);
    int computers[2] = { hd_r8(m, T_ENTRANT + 1 + first * 2) & 0x80, hd_r8(m, T_ENTRANT + 1 + second * 2) & 0x80 };
    hd_w8(m, FIRST, computers[0]);
    hd_w8(m, SECOND, computers[1]);
    hd_w8(m, MATCH, (int)match);
    if (match >= MATCHES) {
        text_draw(m, 0x06823E, 0x0B40);
    } else {
        bool swapped = hd_r8(m, T_SWAPPED), final = match == MATCHES - 1;
        hd_w8(m, G_CIRCUIT, final ? 0x18 : 0x17);
        text_draw(m, final ? 0x068204 : 0x0681CC, 0x0B40);
        if (!final)
            number_place(m, 0x035C, match, false);
        number_place(m, swapped ? RIGHT : LEFT, first, computers[0]);
        number_place(m, swapped ? LEFT : RIGHT, second, computers[1]);
    }
    transfer_ask(m, SECOND_MAP, TEXT_MAP + 0x0800, 0x5800, 0x0600);
}

/* $02:C2F6 — S-CPU. Inscrit le vainqueur du combat qui vient de finir : celui dont l'adversaire n'a plus de ki. L'ordinateur joue mieux à
 * chaque tour. */
void match_prepare(hd_machine *m)
{
    unsigned match = hd_r8(m, T_MATCH);
    if (match) {
        bool first_lost = !hd_r16(m, (hd_r8(m, T_SWAPPED) ? PLAYER_2 : PLAYER_1) + FT_KI);
        uint8_t winner = hd_r8(m, T_BRACKET + (match - 1) * 2 + first_lost);
        hd_w8(m, T_WINNERS - 1 + match, winner);
        hd_w16(m, T_LINE_END, hd_r16(m, 0x020000u | (uint32_t)(hd_r16(m, 0x02C36F + match * 2) + winner * 2)));
    }
    int level = match < 4 ? 1 : match < 6 ? 2 : 3;
    hd_w8(m, PLAYER_1 + FT_LEVEL, level);
    hd_w8(m, PLAYER_2 + FT_LEVEL, level);
    hd_w8(m, T_SWAPPED, 0);
    hd_w8(m, T_SWAPPED + 1, 0);
    match_text_draw(m);
}

/* $02:CF2B — S-CPU. Attend A en faisant clignoter les deux adversaires ; Select échange leurs manettes. */
void match_wait(hd_machine *m)
{
    if (pressed_any(m, BUTTON_SELECT)) {
        hd_w8(m, T_SWAPPED, hd_r8(m, T_SWAPPED) ^ 1);
        sound_effect_queue(m, SOUND_CHOOSE);
    } else if (pressed_any(m, BUTTON_A)) {
        sound_effect_queue(m, SOUND_CHOOSE);
        step_next(m);
        music_fade(m);
        return;
    }
    hd_add16(m, T_BLINK_TIME, 1);
    if (hd_r16(m, T_BLINK_TIME) >= 15) {
        hd_add16(m, T_BLINK, 1);
        hd_w16(m, T_BLINK_TIME, 0);
    }
    unsigned match = hd_r8(m, T_MATCH) & 7u;
    for (unsigned second = 0; second < 2; second++)
        face_draw(m, opponent(m, match, second), hd_r8(m, T_BLINK) & 1);
    entrants_map_send(m);
    match_text_draw(m);
}

/* $02:CD51 — S-CPU. Écran éteint, donne ses adversaires au combat et le lance. Entre deux ordinateurs, il n'est pas joué : le sort en
 * décide, et l'on n'entend que la voix du vainqueur, puis celle du perdant. */
int match_start(hd_machine *m)
{
    enum { STEP_DECIDED = 12, FREEZER = 6, FREEZER_LAUGH = 0x2A, LIFE = 400 };
    if (hd_r8(m, G_FRAME) & 3)
        return NO_MODE;
    if (hd_r8(m, P_INIDISP) & 15) {
        hd_add8(m, P_INIDISP, -1);
        return NO_MODE;
    }
    unsigned match = hd_r8(m, T_MATCH) & 7u, swapped = hd_r8(m, T_SWAPPED) != 0;
    if (match == MATCHES) {
        step_next(m);
        return NO_MODE;
    }
    int computers = 0xFF;
    for (unsigned second = 0; second < 2; second++) {
        uint16_t fighter = second != swapped ? PLAYER_2 : PLAYER_1;
        uint32_t entrant = entrant_at(opponent(m, match, second));
        int controlled = hd_r8(m, entrant + 1) >> 3;
        hd_w8(m, fighter, character_at(m, hd_r8(m, entrant)));
        hd_w8(m, fighter + FT_FLAGS_26, controlled);
        computers &= controlled;
    }
    hd_add8(m, T_MATCH, 1);
    if (!computers)
        return MODE_FIGHT;
    hd_w8(m, T_WINNER, hd_r8(m, G_RANDOM) & 1);
    uint16_t winner = hd_r8(m, T_WINNER) ? PLAYER_2 : PLAYER_1;
    uint8_t character = hd_r8(m, winner);
    if (character == FREEZER) {
        voice_play(m, winner, FREEZER_LAUGH);
    } else {
        fighter_init(m, winner, character);
        fighter_sounds_load(m, winner);
        voice_stop(m);
        fighter_sound(m, winner, VOICE_WON);
    }
    hd_w16(m, PLAYER_1 + FT_KI, LIFE);
    hd_w16(m, PLAYER_2 + FT_KI, LIFE);
    hd_w8(m, M_STEP, STEP_DECIDED);
    return NO_MODE;
}

/* $02:CE2F — S-CPU. */
void match_decide(hd_machine *m)
{
    uint16_t loser = hd_r8(m, T_WINNER) ? PLAYER_1 : PLAYER_2;
    fighter_init(m, loser, hd_r8(m, loser));
    hd_w16(m, loser + FT_KI, 0);
    fighter_sounds_load(m, loser);
    voice_stop(m);
    fighter_sound(m, loser, VOICE_LOST);
    step_next(m);
}

/* --- Tableau */

/* $02:C08E — S-CPU. L'original finit par une boucle sans fin, en $02:C2C2, qui tire des nombres au hasard. */
void table_setup(hd_machine *m)
{
    static const palette_place PALETTES[] = { { 0x33, 0x80 }, { 0x39, 0 }, { 0x3B, 0xC0 }, { 0x35, 0x140 } };
    static const uint16_t CLEARED[] = { M_TIME, M_STEP, T_ROULETTE, M_FADE, T_COUNT };
    screen_setup(m, true);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    for (uint32_t at = 0x1AD9; at <= T_AUTO; at += 2)
        hd_w16(m, at, 0);
    for (unsigned entrant = 0; entrant < ENTRANTS; entrant++)
        hd_w8(m, T_BRACKET + entrant, (int)entrant);
    vram_upload_7e8000(m, 0x5800);
    vram_upload_7e8000(m, 0x0000);
    match_prepare(m);
    tiles_load(m, 0x03B5EA, 0x1000);
    tiles_load(m, 0x03E363, 0x6500);
    tiles_load(m, 0x048152, 0x2000);
    tiles_load(m, 0x048000, 0x5400);
    hd_copy(m, LINE_MAP, G_DECODED, 0x0800);
    tiles_load(m, 0x07877D, 0x3000);
    for (unsigned i = 0; i < sizeof PALETTES / sizeof *PALETTES; i++)
        palette_load(m, PALETTES[i].palette, PALETTES[i].to);
    palettes_keep(m, 0, 0x10);
    for (uint32_t i = 0; i < 8; i += 2)
        hd_w16(m, G_PALETTES + i, 0);                  /* le texte viendra en fondu */
    hd_set8(m, G_TRANSFERS, 0x80);
    vram_queue_flush(m);
    hd_add16(m, G_UPLOAD_LATER, 1);
    tiles_load(m, 0x03E940, 0x0400);
    tiles_load(m, 0x03EB17, 0x0C00);
    hd_w16(m, G_UPLOAD_LATER, 0);
    hd_w16(m, T_CURRENT, ENTRANTS);
    map_clear(m, 0x0B40, 0x0C40);
    faces_draw(m);
    map_upload(m, 0x5000, 0x0800);
    match_lines_draw(m);
    backdrop_start(m);
    hd_w8(m, P_HDMA, 2);
    mode_ready(m);
}

/* $02:D49E — S-CPU. Le vainqueur du tournoi et ce qu'il dit. */
static void champion_setup(hd_machine *m)
{
    enum { TEXTS = 0x70 };
    screen_off(m);
    quote_screen_setup(m, false);
    backdrop_start(m);
    hd_w8(m, P_HDMA, 2);
    quote_text_setup(m);
    uint8_t place = hd_r8(m, entrant_at(hd_r8(m, T_WINNERS + MATCHES - 1))) & 15;
    hd_w8(m, T_ENTRANT, place);
    hd_w8(m, D_TEXT, character_at(m, place) + TEXTS);
    quote_portrait_draw(m);
    hd_w8(m, P_INIDISP, 0);
    step_next(m);
    nmi_enable(m);
}

/* $02:C2C9 — S-CPU. Une trame du tableau. */
int table_frame(hd_machine *m)
{
    enum {
        STEP_LIGHT, STEP_LINE, STEP_TEXT, STEP_WAIT, STEP_LEAVE, STEP_CHAMPION_WAIT, STEP_CHAMPION_DARK, STEP_CHAMPION, STEP_QUOTE_LIGHT,
        STEP_QUOTE, STEP_QUOTE_DARK, STEP_TO_ENTRY, STEP_VOICE, STEP_DECIDE, STEP_LAST_VOICE, STEP_AGAIN
    };
    enum { VOICE_TIME = 100 };
    entrants_labels_draw(m);
    switch (hd_r8(m, M_STEP) & 15) {
    case STEP_LIGHT:
    case STEP_QUOTE_LIGHT: light_up_every(m, 2); break;
    case STEP_LINE: match_line_step(m); break;
    case STEP_TEXT:
        if ((hd_r8(m, G_FRAME) & 3) || !palettes_fade_in(m, 0, 0x10))
            break;
        step_next(m);
        if (hd_r8(m, T_MATCH) >= MATCHES) {
            hd_w8(m, M_STEP, STEP_CHAMPION_WAIT);
            hd_w8(m, 0x1AD9, 0);
        }
        break;
    case STEP_WAIT: match_wait(m); break;
    case STEP_LEAVE:
    case STEP_CHAMPION_DARK: return match_start(m);
    case STEP_CHAMPION_WAIT:
    case STEP_VOICE:
    case STEP_LAST_VOICE: step_after(m, VOICE_TIME); break;
    case STEP_CHAMPION: champion_setup(m); break;
    case STEP_QUOTE: quote_step(m); break;
    case STEP_QUOTE_DARK: light_down_every(m, 6); break;
    case STEP_TO_ENTRY: return MODE_ENTRY;
    case STEP_DECIDE: match_decide(m); break;
    case STEP_AGAIN: return MODE_TABLE;
    default: break;
    }
    return NO_MODE;
}
