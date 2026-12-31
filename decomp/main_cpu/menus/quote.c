#include "quote.h"
#include "compression.h"
#include "dialogue.h"
#include "display.h"
#include "menu.h"
#include "menus.h"
#include "select.h"
#include "sound.h"
#include "text_map.h"
#include "tournament.h"

enum { MUSIC = 0x10, SOUND_NEXT = 2, WINNER = 0x1AFF, LOSER = 0x1B01, MOST = 99 };

void quote_screen_setup(hd_machine *m, bool stop_hdma)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 9 }, { P_TM, 0x15 }, { P_BG12NBA, 0 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x50 }, { P_BG3SC, 0x58 }, { P_OBJSEL, 3 }, { P_SETINI, 0 }
    };
    music_change(m, MUSIC);
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    if (stop_hdma)
        display_set(m, P_HDMA, 0);
    display_set(m, P_MOSAIC, 0);
    for (uint32_t i = 0; i < 12; i += 2) {
        if (i != 4 && i != 6)
            hd_w16(m, G_SCROLLS + i, 0);
    }
}

void quote_text_setup(hd_machine *m)
{
    static const palette_place PALETTES[] = { { 0x35, 0x140 }, { 0x39, 0 }, { 0x39, 0x28 } };
    static const uint16_t CLEARED[] = { M_TIME, 0x1A9F, 0x1AD9, 0x1ADB, 0x1ADD, 0x1ADF, 0x1AE1, G_TEXT_COLOR };
    enum { BOX = 15 };
    hd_w8(m, G_UPLOAD_LATER, 0);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    hd_w8(m, G_REPEAT_1, 6);
    hd_w8(m, G_REPEAT_2, 6);
    text_layers_clear(m, 0x0C00);
    hd_w16(m, G_DECODED_SIZE, 0x0C00);
    vram_upload_7e8000(m, 0x3000);
    vram_upload_7e8000(m, 0x3600);
    vram_upload_7e8000(m, 0x5000);
    vram_upload_7e8000(m, 0x5800);
    tiles_load(m, 0x03E363, 0x6500);
    portraits_load(m);
    palettes_ask(m, PALETTES, sizeof PALETTES / sizeof *PALETTES);
    dialogue_box_draw(m, BOX);
    dialogue_font_load(m);
    dialogue_page_clear(m);
    vram_queue_flush(m);
}

void quote_portrait_draw(hd_machine *m)
{
    hd_w8(m, T_CURRENT, 0);
    entrant_frame_draw(m, FRAME_LEFT, 0x00D6);
    entrant_name_draw(m, 0x0396);
    entrant_tiles_send(m);
    entrant_palette_load(m);
}

/* $02:A503 — S-CPU. L'original finit par une boucle sans fin, en $02:A61C. */
void quote_setup(hd_machine *m)
{
    quote_screen_setup(m, true);
    hd_w16(m, M_STEP, 0);
    quote_text_setup(m);
    mode_ready(m);
}

/* Un combat de plus, sauf si le premier des deux comptes est plein. */
static void count_add(hd_machine *m, uint32_t first, uint32_t second)
{
    if (hd_r8(m, first) >= MOST)
        return;
    hd_add8(m, first, 1);
    hd_add8(m, second, 1);
}

/* $02:A64F — S-CPU. À égalité, personne ne parle. */
static void winner_find(hd_machine *m)
{
    enum { STEP_RESULTS = 4 };
    backdrop_start(m);
    hd_w8(m, P_HDMA, 2);
    step_next(m);
    uint16_t first = hd_r16(m, PLAYER_1 + FT_KI);
    if (first == hd_r16(m, PLAYER_2 + FT_KI)) {
        count_add(m, Q_DRAWS_1, Q_DRAWS_2);
        hd_w8(m, M_STEP, STEP_RESULTS);
        return;
    }
    if (first)
        count_add(m, Q_WINS_1, Q_LOSSES_2);
    else
        count_add(m, Q_WINS_2, Q_LOSSES_1);
    uint8_t winner = hd_r8(m, first ? PLAYER_1 : PLAYER_2);
    hd_w8(m, LOSER, hd_r8(m, first ? PLAYER_2 : PLAYER_1));
    hd_w8(m, WINNER, winner);
    hd_w8(m, T_ENTRANT, character_at(m, winner));      /* la table sert dans les deux sens : personnage vers place, et retour */
    quote_portrait_draw(m);
}

/* $02:D60A — S-CPU. Une fois le texte fini, attend A de l'un des deux joueurs. */
void quote_step(hd_machine *m)
{
    dialogue_step(m);
    if (hd_r8(m, D_STATE) != DIALOGUE_DONE)
        return;
    if (pressed_any(m, BUTTON_A)) {
        hd_w8(m, D_STATE, DIALOGUE_WRITES);
        step_next(m);
        sound_effect_queue(m, SOUND_NEXT);
    }
    dialogue_arrow_draw(m);
}

/* $02:A6DF — S-CPU. Table $02:BDFA : une réplique par vainqueur et perdant. */
static void winner_speaks(hd_machine *m)
{
    enum { TEXTS = 0x4E };
    uint32_t pair = (uint8_t)(hd_r8(m, WINNER) * 10 + (hd_r8(m, LOSER) & 15));
    hd_w8(m, D_TEXT, hd_r8(m, 0x02BDFA + pair) + TEXTS);
    quote_step(m);
}

/* $02:B8DC — S-CPU. Colonne de chaque joueur, ou de l'ordinateur : victoires, défaites, égalités. */
void results_draw(hd_machine *m)
{
    static const struct { uint16_t at, tile; } WORDS[] = {
        { 0x144E, 0x0322 }, { 0x1474, 0x0322 }, { 0x150E, 0x03AA }, { 0x1534, 0x03AA }, { 0x158E, 0x02A8 }, { 0x15B4, 0x02A8 },
        { 0x160E, 0x0382 }, { 0x1634, 0x0382 }
    };
    static const struct { uint16_t at, count; } COUNTS[] = {
        { 0x0506, Q_WINS_1 }, { 0x052C, Q_WINS_2 }, { 0x0586, Q_LOSSES_1 }, { 0x05AC, Q_LOSSES_2 }, { 0x0606, Q_DRAWS_1 }, { 0x062C, Q_DRAWS_2 }
    };
    tile16_place(m, 0x1446, hd_r16(m, M_ALONE_2) ? TILE_COMPUTER : TILE_PLAYER_1);
    tile16_place(m, 0x146C, hd_r16(m, M_ALONE_1) ? TILE_COMPUTER : TILE_PLAYER_2);
    for (unsigned i = 0; i < sizeof WORDS / sizeof *WORDS; i++)
        tile16_place(m, WORDS[i].at, WORDS[i].tile);
    for (unsigned i = 0; i < sizeof COUNTS / sizeof *COUNTS; i++)
        number_draw(m, COUNTS[i].at, hd_r8(m, COUNTS[i].count), 2);
    line_map_send(m);
}

/* $02:A723 — S-CPU. Deuxième écran : les deux portraits et le compte des combats. */
static void results_setup(hd_machine *m)
{
    screen_off(m);
    hd_w8(m, G_UPLOAD_LATER, 0);
    display_set(m, P_HDMA, 0);
    text_layers_clear(m, 0x0800);
    hd_w16(m, G_DECODED_SIZE, 0x0800);
    vram_upload_7e8000(m, 0x5000);
    vram_upload_7e8000(m, 0x5800);
    tiles_load(m, 0x07877D, 0x3000);
    lzss_decode(m, 0x03E6E3);
    hd_copy(m, TEXT_MAP, G_DECODED, 0x0400);
    for (unsigned player = 0; player < 2; player++) {
        portrait_name_draw(m, player);
        portrait_tiles_send(m, player);
        portrait_palette_load(m, player);
    }
    results_draw(m);
    hd_w8(m, P_HDMA, 2);
    hd_w8(m, P_INIDISP, 0);
    step_next(m);
    nmi_enable(m);
}

/* $02:A634 — S-CPU. Une trame de la réplique, puis du compte des combats. */
int quote_frame(hd_machine *m)
{
    enum { STEP_START, STEP_LIGHT, STEP_QUOTE, STEP_DARK, STEP_RESULTS, STEP_RESULTS_LIGHT, STEP_RESULTS_WAIT, STEP_LEAVE, STEP_TO_SELECT };
    switch (hd_r8(m, M_STEP)) {
    case STEP_START: winner_find(m); break;
    case STEP_LIGHT:
    case STEP_RESULTS_LIGHT: light_up_every(m, 2); break;
    case STEP_QUOTE: winner_speaks(m); break;
    case STEP_DARK:
    case STEP_LEAVE: light_down_every(m, 6); break;
    case STEP_RESULTS: results_setup(m); break;
    case STEP_RESULTS_WAIT:
        if (pressed_any(m, BUTTON_A)) {
            step_next(m);
            sound_effect_queue(m, SOUND_NEXT);
        }
        break;
    case STEP_TO_SELECT: return MODE_SELECT;
    default: break;
    }
    return NO_MODE;
}
