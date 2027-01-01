/* Menu d'essai des auteurs (mode 0). Sa préparation et sa trame sont dans menus.h. */
#ifndef HD_DECOMP_TEST_MENU_H
#define HD_DECOMP_TEST_MENU_H

#include "machine.h"

enum {
    TM_LINE = 0x0685,          /* mot : page × 16 + ligne */
    TM_ACTION = 0x0687,        /* mot : routine de la ligne */
    TM_STEP = 0x0689,          /* 0 : on choisit ; ensuite, étapes de l'action */
    TM_MODE = 0x068D,
    TM_RESOURCE = 0x068F,      /* mots : numéros choisis */
    TM_PALETTE = 0x0691,
    TM_SWITCH_1 = 0x0693,      /* deux réglages que rien d'autre ne lit */
    TM_SWITCH_2 = 0x0694,
    TM_MUSIC = 0x19A4,
    TM_SOUND = 0x19A6
};

void hex_digit_draw(hd_machine *m, uint16_t at, uint8_t value);
void hex_byte_draw(hd_machine *m, uint16_t at, uint8_t value);
void label_draw(hd_machine *m, uint16_t at, uint8_t label);
bool direction_repeats(hd_machine *m, unsigned player, uint16_t direction); /* BUTTON_LEFT ou BUTTON_RIGHT */
uint8_t value_choose(hd_machine *m, uint8_t value, uint8_t last);
uint8_t switch_choose(hd_machine *m, uint8_t value);
void resource_show(hd_machine *m, uint16_t number, uint16_t colors_to);

void line_next(hd_machine *m);
void line_previous(hd_machine *m);
void line_find(hd_machine *m);
void line_light(hd_machine *m, uint16_t color);

void test_stage_show(hd_machine *m);
void test_fighters_show(hd_machine *m);
void test_mode_show(hd_machine *m);
void test_switch_1_show(hd_machine *m);
void test_switch_2_show(hd_machine *m);
void test_resource_show(hd_machine *m);
void test_palette_show(hd_machine *m);
void test_music_show(hd_machine *m);
void test_sound_show(hd_machine *m);
void test_page_values(hd_machine *m);

int test_line_run(hd_machine *m);          /* mode à lancer, ou NO_MODE ; de même pour les autres */
int test_stage_viewer(hd_machine *m);
void test_stage_scroll(hd_machine *m);
int test_fighters(hd_machine *m);
int test_screen_open(hd_machine *m);
int test_resource_viewer(hd_machine *m);
int test_palette_viewer(hd_machine *m);
void test_tiles_map(hd_machine *m);
void test_music(hd_machine *m);
void test_sound(hd_machine *m);

#endif
