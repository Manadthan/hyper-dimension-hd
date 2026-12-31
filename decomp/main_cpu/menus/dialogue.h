/* Textes qui s'écrivent caractère par caractère : répliques des vainqueurs et histoire. Une page s'écrit dans des tuiles à part, en
 * $7E:4000, que la carte du cadre montre. */
#ifndef HD_DIALOGUE_H
#define HD_DIALOGUE_H

#include "machine.h"

enum {
    D_STATE = 0x1B0F,          /* une valeur de dialogue_state */
    D_COLUMN = 0x1B11,         /* prochaine case de la page */
    D_TEXT = 0x1B13,           /* numéro du texte, table $06:8386 */
    D_DELAY = 0x1B18,          /* trames depuis le dernier caractère */
    D_FAST = 0x1B1A,           /* A est tenu */
    D_NEXT = 0x1B1E,           /* prochain code du texte */
    D_SECOND_PAGE = 0x1B20,
    D_BLINK = 0x1B26
};
typedef enum {
    DIALOGUE_WRITES = 0, DIALOGUE_DONE = 1,
    DIALOGUE_TURNED = 0x40,    /* autre page de tuiles ; l'écriture continue */
    DIALOGUE_WAITS = 0x80      /* page pleine : attend A */
} dialogue_state;

void dialogue_font_load(hd_machine *m);
void dialogue_box_draw(hd_machine *m, unsigned box);   /* cadre, de 0 à 15 ; remet aussi le texte au début */
void dialogue_tiles_draw(hd_machine *m, uint16_t tile, uint16_t at);
void dialogue_page_clear(hd_machine *m);
void dialogue_step(hd_machine *m);
void dialogue_write_all(hd_machine *m);
void dialogue_play(hd_machine *m);
void dialogue_advance(hd_machine *m);
void dialogue_page_send(hd_machine *m);
uint16_t dialogue_code(const hd_machine *m);
void dialogue_code_apply(hd_machine *m, uint16_t code);
void dialogue_glyph_draw(hd_machine *m, uint16_t glyph, uint16_t to);
void dialogue_arrow_draw(hd_machine *m);
void line_map_send(hd_machine *m);

#endif
