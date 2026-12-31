#include "dialogue.h"
#include "compression.h"
#include "display.h"
#include "menu.h"
#include "sound.h"
#include "text_map.h"

enum { PAGE = 0x7E4000, PAGE_SIZE = 0x1180, FONT = 0x7E8000, NOTHING_YET = 0xFFFF };
enum { CODE_SKIP = 0xFFF0, CODE_TURN = 0xFFF4, CODE_WAIT = 0xFFF8 }; /* à partir de $FFF0, tout autre code termine le texte */

/* $02:EACC — S-CPU. */
void line_map_send(hd_machine *m) { transfer_ask(m, SECOND_MAP, LINE_MAP, 0x5800, 0x0700); }

/* $02:EAE6 — S-CPU. */
void dialogue_page_send(hd_machine *m)
{
    transfer_ask(m, FIRST_MAP, PAGE, hd_r8(m, D_SECOND_PAGE) ? 0x4000 : 0x3100, PAGE_SIZE);
}

/* $02:8A46 — S-CPU. */
void dialogue_page_clear(hd_machine *m)
{
    for (uint32_t i = 0; i < PAGE_SIZE; i += 2)
        hd_w16(m, PAGE + i, 0);
}

/* $02:EBCD — S-CPU. Les deux moitiés de la police se suivent en $7E:8000. */
void dialogue_font_load(hd_machine *m)
{
    lzss_decode(m, 0x07A3AD);
    hd_copy(m, FONT + 0x4000, FONT, 0x4000);
    lzss_decode(m, 0x07877D);
}

enum { BOX_ATTRIBUTES = 0x1AD9, BOX_COUNTER = 0x1ADB, BOX_ROWS = 0x1ADD, BOX_COLUMNS = 0x1ADF, BOX_SKIP = 0x1AE1 }; /* rangées et colonnes moins une */

/* $02:EB90 — S-CPU. Cadre de caractères de quatre tuiles, numérotées à la suite à partir de `tile`. */
void dialogue_tiles_draw(hd_machine *m, uint16_t tile, uint16_t at)
{
    int rows = hd_r16(m, BOX_ROWS) + 1, columns = hd_r16(m, BOX_COLUMNS) + 1;
    int next = tile | hd_r16(m, BOX_ATTRIBUTES);
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++, next += 4, at = (uint16_t)(at + 4)) {
            hd_w16(m, TEXT_MAP + (uint32_t)at, next);
            hd_w16(m, TEXT_MAP + 2 + (uint32_t)at, next + 1);
            hd_w16(m, TEXT_MAP + MAP_ROW + (uint32_t)at, next + 2);
            hd_w16(m, TEXT_MAP + MAP_ROW + 2 + (uint32_t)at, next + 3);
        }
        at = (uint16_t)(at + hd_r16(m, BOX_SKIP));
    }
    hd_w16(m, BOX_COUNTER, 0xFFFF);                    /* compteurs de l'original, arrivés au bout */
    hd_w16(m, BOX_ROWS, 0xFFFF);
    line_map_send(m);
}

/* $02:EBF4 — S-CPU. Six tables : attributs, colonnes et rangées moins une, écart, première tuile et place. */
void dialogue_box_draw(hd_machine *m, unsigned box)
{
    uint32_t two = (box & 31) * 2;
    hd_w16(m, BOX_ATTRIBUTES, hd_r16(m, 0x02EE0B + two));
    hd_w16(m, BOX_COLUMNS, hd_r16(m, 0x02EE2B + two));
    hd_w16(m, BOX_ROWS, hd_r16(m, 0x02EE4B + two));
    hd_w16(m, BOX_SKIP, hd_r16(m, 0x02EE6B + two));
    dialogue_tiles_draw(m, hd_r16(m, 0x02EE8B + two), hd_r16(m, 0x02EEAB + two));
    hd_w16(m, D_NEXT, NOTHING_YET);
    hd_w16(m, D_COLUMN, NOTHING_YET);
    hd_w16(m, D_SECOND_PAGE, 0);
    hd_w16(m, D_STATE, DIALOGUE_WRITES);
    hd_w16(m, D_FAST, 0);
    hd_w16(m, D_DELAY, 7);
    hd_w16(m, D_BLINK, 7);
}

/* $02:8AAD — S-CPU. Un caractère de 16 × 16 points ; ses deux moitiés sont à 256 octets l'une de l'autre dans la police. */
void dialogue_glyph_draw(hd_machine *m, uint16_t glyph, uint16_t to)
{
    uint16_t from = glyph == 0xFFF1 ? 0 : (uint16_t)(glyph << 4);
    for (uint32_t i = 0; i < 32; i += 2) {
        hd_w16(m, PAGE + (uint32_t)to + i, hd_r16(m, FONT + (uint32_t)from + i));
        hd_w16(m, PAGE + 0x20 + (uint32_t)to + i, hd_r16(m, FONT + 0x0100 + (uint32_t)from + i));
    }
    dialogue_page_send(m);
}

/* $02:ED8D — S-CPU. */
uint16_t dialogue_code(const hd_machine *m)
{
    uint32_t text = 0x060000u | hd_r16(m, 0x068386 + (uint16_t)(hd_r16(m, D_TEXT) * 2u));
    return hd_r16(m, text + (uint16_t)(hd_r16(m, D_NEXT) * 2u));
}

/* $02:EDAE — S-CPU. */
void dialogue_code_apply(hd_machine *m, uint16_t code)
{
    if (code < CODE_SKIP) {
        dialogue_glyph_draw(m, code, (uint16_t)(hd_r16(m, D_COLUMN) << 6));
    } else if (code == CODE_SKIP) {
        hd_add16(m, D_COLUMN, -1);
    } else if (code == CODE_TURN) {
        hd_w8(m, D_SECOND_PAGE, hd_r8(m, D_SECOND_PAGE) ^ 1);
        hd_w16(m, D_COLUMN, NOTHING_YET);
        hd_w8(m, D_STATE, DIALOGUE_TURNED);
    } else if (code == CODE_WAIT) {
        hd_w8(m, D_STATE, DIALOGUE_WAITS);
    } else {
        hd_w16(m, D_NEXT, 0);
        hd_w8(m, D_STATE, DIALOGUE_DONE);
    }
}

/* Vrai pour un blanc, qui ne fait pas attendre le suivant. */
static bool code_next(hd_machine *m)
{
    hd_add16(m, D_NEXT, 1);
    hd_add16(m, D_COLUMN, 1);
    hd_w16(m, D_DELAY, 0);
    uint16_t code = dialogue_code(m);
    dialogue_code_apply(m, code);
    return !code;
}

/* $02:ED05 — S-CPU. Écrit toute une page à la fois. */
void dialogue_write_all(hd_machine *m)
{
    while (!hd_r8(m, D_STATE))
        code_next(m);
}

/* $02:ED39 — S-CPU. Texte qui avance seul : une page pleine reste deux secondes. */
void dialogue_play(hd_machine *m)
{
    enum { WAITED = 0x1AD9, PAGE_TIME = 120 };
    uint8_t state = hd_r8(m, D_STATE);
    if (state == DIALOGUE_DONE)
        return;
    if (state & DIALOGUE_WAITS) {
        hd_add8(m, WAITED, 1);
        if (hd_r8(m, WAITED) < PAGE_TIME)
            return;
        hd_w8(m, D_STATE, DIALOGUE_WRITES);
        hd_w8(m, D_FAST, 0);
        hd_w16(m, D_COLUMN, NOTHING_YET);
        dialogue_page_clear(m);
        hd_w8(m, WAITED, 0);
        return;
    }
    hd_add8(m, D_DELAY, 1);
    if (hd_r8(m, D_DELAY) < 7)
        return;
    while (code_next(m)) {
    }
}

/* $02:ECBE — S-CPU. Flèche qui clignote en bas du cadre ; douze trames montrée, douze cachée. */
void dialogue_arrow_draw(hd_machine *m)
{
    hd_add8(m, D_BLINK, 1);
    uint8_t time = hd_r8(m, D_BLINK);
    if (time >= 24)
        hd_w8(m, D_BLINK, 0);
    else if (time >= 12)
        return;
    const hd_sprite arrow = {
        .image = 0x02ECFC, .flags = 0x34, .tiles = 0, .x = 0x80, .y = hd_r8(m, G_GAME_TYPE) ? 0xD9 : 0xCC
    };
    sprite_draw(m, &arrow);
}

/* $02:EC59 — S-CPU. Un caractère toutes les sept trames, ou toutes les deux quand D_FAST est mis. Seul le joueur 1 tourne la page. */
void dialogue_advance(hd_machine *m)
{
    uint8_t state = hd_r8(m, D_STATE);
    if (state == DIALOGUE_DONE)
        return;
    if (state & DIALOGUE_WAITS) {
        if (pressed(m, 0, BUTTON_A)) {
            sound_effect_queue(m, SOUND_MENU_CHOOSE);
            hd_w8(m, D_STATE, DIALOGUE_WRITES);
            hd_w8(m, D_FAST, 0);
            hd_w16(m, D_COLUMN, NOTHING_YET);
            dialogue_page_clear(m);
        }
        dialogue_arrow_draw(m);
        return;
    }
    hd_add8(m, D_DELAY, 1);
    if (hd_r8(m, D_DELAY) < (hd_r8(m, D_FAST) ? 2 : 7))
        return;
    while (code_next(m)) {
    }
}

/* $02:EC43 — S-CPU. */
void dialogue_step(hd_machine *m)
{
    dialogue_advance(m);
    hd_w8(m, D_FAST, hd_r16(m, G_HELD_PADS) & BUTTON_A ? 1 : 0);
}
