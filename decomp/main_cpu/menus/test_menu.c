/* Menu d'essai laissé par les auteurs dans le jeu (mode 0). Rien n'y mène dans une partie normale. Un numéro de ligne dit tout : chiffre
 * des seize, la page ; chiffre des unités, la ligne. */
#include "test_menu.h"
#include "camera.h"
#include "compression.h"
#include "display.h"
#include "entries.h"
#include "game.h"
#include "hud.h"
#include "menu.h"
#include "menus.h"
#include "modes.h"
#include "palettes.h"
#include "settings.h"
#include "sound.h"
#include "stage.h"
#include "text_map.h"

enum { BUTTON_R = 0x0010 };
enum { LINES = 0x00D2A6, LINE_PLACES = 0x00D3DC, LABELS = 0x00B5A7, SECOND_TEXT_MAP = 0x7E6800, VOICES = 0x50 };
enum { SETUP_MAP = 0x3000, SETUP_SECOND_MAP = 0x3400, ASK_MAP = 4, ASK_COLORS = 0x80 };

/* --- Écriture */

/* $00:B468 — S-CPU. Un chiffre hexadécimal. Les tuiles des chiffres de 8 à F suivent une autre rangée. */
void hex_digit_draw(hd_machine *m, uint16_t at, uint8_t value)
{
    unsigned digit = value & 15u;
    tile16_write(m, at, (uint16_t)(0x02C0 | (digit * 2 + (digit < 8 ? 0 : 16))));
}

/* $00:B451 — S-CPU. */
void hex_byte_draw(hd_machine *m, uint16_t at, uint8_t value)
{
    hex_digit_draw(m, at, value >> 4);
    hex_digit_draw(m, (uint16_t)(at + 4), value);
}

/* $00:B58E — S-CPU. Un mot de la table $00:B5A7 : noms des personnages, « marche » et « arrêt », etc. */
void label_draw(hd_machine *m, uint16_t at, uint8_t label)
{
    text_draw_line(m, hd_r16(m, LABELS + label * 2u), at);
}

/* Trois chiffres d'un numéro de ressource. */
static void number_show(hd_machine *m, uint16_t at, uint16_t number)
{
    hex_digit_draw(m, at, (uint8_t)(number >> 8));
    hex_byte_draw(m, (uint16_t)(at + 4), (uint8_t)number);
}

/* --- Manettes */

/* $00:9784 et $00:97F0 (joueur 1, droite et gauche), $00:97BA et $00:9826 (joueur 2) — S-CPU. Enfoncé, ou tenu assez longtemps ; quatre
 * fois plus vite avec Start. */
bool direction_repeats(hd_machine *m, unsigned player, uint16_t direction)
{
    uint32_t time = (player ? G_REPEAT_TIMES_2 : G_REPEAT_TIMES_1) + (direction == BUTTON_RIGHT ? 1u : 2u);
    unsigned period = hd_r8(m, player ? G_REPEAT_2 : G_REPEAT_1), held = hd_r16(m, G_HELD_PADS + player * 2);
    if (held & BUTTON_START)
        period = period >> 2 ? period >> 2 : 1;
    if (!pressed(m, player, direction) && (hd_r8(m, time) < period || !(held & direction)))
        return false;
    hd_w8(m, time, 0);
    return true;
}

/* $00:D6F9 — S-CPU. Valeur de 0 à `last`, en boucle, changée par gauche et droite. */
uint8_t value_choose(hd_machine *m, uint8_t value, uint8_t last)
{
    if (direction_repeats(m, 0, BUTTON_RIGHT))
        return value < last ? value + 1 : 0;
    if (direction_repeats(m, 0, BUTTON_LEFT))
        return (uint8_t)(value - 1) < last ? value - 1 : last;
    return value;
}

/* $00:D6C2 — S-CPU. Réglage à deux valeurs, sans répétition. */
uint8_t switch_choose(hd_machine *m, uint8_t value)
{
    enum { LAST = 1 };
    hd_w16(m, 0x6A, 0);
    if (pressed(m, 0, BUTTON_RIGHT))
        return value < LAST ? value + 1 : 0;
    if (pressed(m, 0, BUTTON_LEFT))
        return (uint8_t)(value - 1) < LAST ? value - 1 : LAST;
    return value;
}

/* $00:D250 — S-CPU. A ouvre la ligne. L'original quitte alors aussi la routine appelante. */
static bool opened(hd_machine *m)
{
    if (!pressed(m, 0, BUTTON_A))
        return false;
    hd_add8(m, TM_STEP, 1);
    return true;
}

/* $00:D244 — S-CPU. B revient à la page. */
static int back(const hd_machine *m) { return pressed(m, 0, BUTTON_B) ? MODE_TEST : NO_MODE; }

/* --- Lignes et pages */

static bool line_exists(hd_machine *m)
{
    uint16_t action = hd_r16(m, LINES + (uint16_t)(hd_r16(m, TM_LINE) * 2));
    if (action)
        hd_w16(m, TM_ACTION, action);
    return action;
}

/* $00:D25C — S-CPU. Ligne suivante de la page, en boucle, sans s'arrêter aux lignes vides. */
void line_next(hd_machine *m)
{
    do {
        int line = hd_r16(m, TM_LINE) + 1;
        hd_w16(m, TM_LINE, line & 15 ? line : line - 16);
    } while (!line_exists(m));
}

/* $00:D26E — S-CPU. Trouve l'action de la ligne, ou passe à la première qui en a une. */
void line_find(hd_machine *m)
{
    if (!line_exists(m))
        line_next(m);
}

/* $00:D27B — S-CPU. Ligne précédente. */
void line_previous(hd_machine *m)
{
    do {
        int line = hd_r16(m, TM_LINE);
        hd_w16(m, TM_LINE, (line & 15 ? line : line + 16) - 1);
    } while (!line_exists(m));
}

/* $00:D386 (éclairée) et $00:D3B2 (éteinte) — S-CPU. Palette de la ligne courante, donc de deux rangées de tuiles. */
void line_light(hd_machine *m, uint16_t color)
{
    enum { CELLS = 0x40 };
    uint32_t at = TEXT_MAP + hd_r16(m, LINE_PLACES + (hd_r16(m, TM_LINE) & 15u) * 2);
    for (int i = 0; i < CELLS; i++, at += 2)
        hd_w16(m, at, (hd_r16(m, at) & 0xE3FF) | color);
}

/* $00:CCA1 — S-CPU. Va à une autre page. Il faut deux trames : une pour l'appui, une pour le changement. */
static int page_open(hd_machine *m, uint8_t line)
{
    if (!hd_r8(m, TM_STEP)) {
        opened(m);
        return NO_MODE;
    }
    hd_w8(m, TM_LINE, line);
    line_find(m);
    return MODE_TEST;
}

static int mode_open(const hd_machine *m, int mode) { return pressed(m, 0, BUTTON_A) ? mode : NO_MODE; }

/* --- Décors */

/* $00:CD06 — S-CPU. */
void test_stage_show(hd_machine *m) { hex_byte_draw(m, 0x01F4, hd_r8(m, G_STAGE)); }

/* $00:D74C — S-CPU. Défilement du décor. */
void test_stage_scroll(hd_machine *m)
{
    enum { TOP = 0x0558, BOTTOM = 0x055A };
    unsigned held = hd_r16(m, G_HELD_PADS);
    int y = hd_r16(m, G_SCROLL_Y), second = hd_r16(m, G_SCROLL_Y_2);
    if ((held & BUTTON_UP) && y != hd_r16(m, TOP)) {
        y = (uint16_t)(y - 2);
        second -= 2;
    }
    if ((held & BUTTON_DOWN) && y != hd_r16(m, BOTTOM)) {
        y += 2;
        second += 2;
    }
    hd_w16(m, G_SCROLL_Y, y);
    hd_w16(m, G_SCROLL_Y_2, second);
    if (held & BUTTON_LEFT)
        background_scroll(m, -1, 0);
    if (held & BUTTON_RIGHT)
        background_scroll(m, 1, 0);
}

/* $00:968B — S-CPU. Autorise de nouveau l'interruption, au début d'une image. */
static void viewer_ready(hd_machine *m)
{
    wait_vblank(m);
    display_set(m, P_NMITIMEN, hd_r8(m, P_NMITIMEN) | 0x80);
}

static void viewer_close(hd_machine *m)
{
    nmi_disable(m);
    display_off(m);
}

/* $00:CCE9 — S-CPU. Choix d'un décor, puis décor entier ; R montre un plan, l'autre ou les deux. */
int test_stage_viewer(hd_machine *m)
{
    enum { LAST_STAGE = 0x11, BOTH_LAYERS = 3 };
    int mode, layers = hd_r8(m, P_TM);
    switch (hd_r8(m, TM_STEP)) {
    case 0:
        if (opened(m))
            break;
        stage_set(m, value_choose(m, hd_r8(m, G_STAGE), LAST_STAGE));
        test_stage_show(m);
        break;
    case 1:
        viewer_close(m);
        hd_w8(m, G_UPLOAD_LATER, 1);
        stage_load(m);
        hud_load(m);
        hd_w8(m, P_SETINI, 0);
        hd_w8(m, P_TM, BOTH_LAYERS);
        hd_w8(m, P_TS, 0);
        hd_add8(m, TM_STEP, 1);
        display_registers_send(m);
        vram_queue_flush(m);
        upload_buffer_send(m);
        scroll_send(m);
        viewer_ready(m);
        break;
    case 2:
        mode = back(m);
        if (mode != NO_MODE)
            return mode;
        if (pressed(m, 0, BUTTON_R))
            hd_w8(m, P_TM, (layers & 0xFC) | ((layers + 1) & 3 ? (layers + 1) & 3 : 1));
        test_stage_scroll(m);
        break;
    default: break;
    }
    return NO_MODE;
}

/* --- Personnages */

/* $00:CDB5 — S-CPU. Noms des deux combattants. */
void test_fighters_show(hd_machine *m)
{
    enum { NAMES = 0x50 };
    label_draw(m, 0x0264, hd_r8(m, PLAYER_1) | NAMES);
    label_draw(m, 0x02E4, hd_r8(m, PLAYER_2) | NAMES);
}

/* $00:CD7B — S-CPU. Seul le joueur 2 choisit. En reculant, les personnages 8 et 4 sont sautés tant que « gauche » vient d'être enfoncé. */
static void fighter_choose(hd_machine *m)
{
    enum { FIGHTERS = 10 };
    for (bool again = true; again;) {
        if (direction_repeats(m, 1, BUTTON_RIGHT)) {
            hd_add8(m, PLAYER_2, 1);
            if (hd_r8(m, PLAYER_2) >= FIGHTERS)
                hd_w8(m, PLAYER_2, 0);
        }
        uint8_t character;
        do {
            if (!direction_repeats(m, 1, BUTTON_LEFT))
                return;
            hd_add8(m, PLAYER_2, -1);
            character = hd_r8(m, PLAYER_2);
        } while (character < 2);
        again = character == 4 || character == 8;
        if (character & 0x80)
            hd_w8(m, PLAYER_2, FIGHTERS - 1);
    }
}

/* $00:CD6E — S-CPU. */
int test_fighters(hd_machine *m)
{
    switch (hd_r8(m, TM_STEP)) {
    case 0:
        if (opened(m))
            break;
        fighter_choose(m);
        test_fighters_show(m);
        break;
    case 1: hd_add8(m, TM_STEP, 1); break;         /* une trame pour rien : un écran manque ici */
    case 2: return back(m);
    default: break;
    }
    return NO_MODE;
}

/* --- Réglages */

/* $00:CDEE — S-CPU. */
void test_mode_show(hd_machine *m) { hex_byte_draw(m, 0x0174, hd_r8(m, TM_MODE)); }

/* $00:CE02 — S-CPU. */
void test_switch_1_show(hd_machine *m) { label_draw(m, 0x02F4, (hd_r8(m, TM_SWITCH_1) ^ 1) | 0x30); }

/* $00:D0B8 — S-CPU. */
void test_switch_2_show(hd_machine *m) { label_draw(m, 0x0570, hd_r8(m, TM_SWITCH_2) | 4); }

/* $00:CDD6 — S-CPU. Lance n'importe quel mode, y compris ceux qui n'existent pas. */
static int any_mode_open(hd_machine *m)
{
    if (pressed(m, 0, BUTTON_A))
        return hd_r8(m, TM_MODE);
    hd_w8(m, TM_MODE, value_choose(m, hd_r8(m, TM_MODE), 0xFF));
    test_mode_show(m);
    return NO_MODE;
}

/* $00:D0C5 — S-CPU. Lance un mode à partir du 4. */
int test_screen_open(hd_machine *m)
{
    enum { SCREEN = 0x1A06, SCREENS = 0x14 };
    uint32_t pads = 0x70u + hd_r16(m, 0x6A);
    if (hd_r8(m, pads + 1) & BUTTON_RIGHT >> 8) {
        int screen = (hd_r8(m, SCREEN) & 31) + 1;
        hd_w8(m, SCREEN, screen == SCREENS ? 0 : screen);
    }
    if (hd_r8(m, pads + 1) & BUTTON_LEFT >> 8) {
        int screen = hd_r8(m, SCREEN) & 31;
        hd_w8(m, SCREEN, (screen ? screen : SCREENS) - 1);
    }
    hex_byte_draw(m, 0x0274, hd_r8(m, SCREEN));
    return mode_open(m, (uint8_t)(hd_r8(m, SCREEN) + MODE_TITLE));
}

/* --- Ressources et palettes */

/* $00:CE5E — S-CPU. */
void test_resource_show(hd_machine *m) { number_show(m, 0x0170, hd_r16(m, TM_RESOURCE)); }

/* $00:CFED — S-CPU. */
void test_palette_show(hd_machine *m) { number_show(m, 0x01F0, hd_r16(m, TM_PALETTE)); }

/* $00:CE21 et $00:CFB0 — S-CPU. Entrée suivante ou précédente d'une table, sans les entrées vides. Une entrée $FFFF finit la table : la
 * dépasser ramène à l'avant-dernière. */
static void entry_choose(hd_machine *m, uint32_t number, void (*entry)(hd_machine *, uint16_t))
{
    bool backward = false;
    if (direction_repeats(m, 0, BUTTON_RIGHT)) {
        do {
            hd_add16(m, number, 1);
            entry(m, hd_r16(m, number));
        } while (!hd_r16(m, 0));
        if (hd_r16(m, 0) == 0xFFFF) {
            hd_add16(m, number, -1);
            backward = true;
        }
    }
    if (backward || (direction_repeats(m, 0, BUTTON_LEFT) && hd_r16(m, number))) {
        do {
            hd_add16(m, number, -1);
            entry(m, hd_r16(m, number));
        } while (!hd_r16(m, 0));
    }
}

/* $00:B288 — S-CPU. Une ressource et sa palette. */
void resource_show(hd_machine *m, uint16_t number, uint16_t colors_to)
{
    resource_entry(m, number);
    for (uint32_t i = 0; i < 5; i++)
        hd_w8(m, i, hd_r8(m, 5 + i));
    palette_load_entry(m, colors_to);
    resource_load(m, number);
}

/* $00:D456 — S-CPU. Les 1 024 tuiles d'une page, seize par rangée, en quatre quarts. */
void test_tiles_map(hd_machine *m)
{
    static const struct { uint16_t tile, at; } QUARTERS[] = { { 0x300, 0x420 }, { 0x200, 0x20 }, { 0x100, 0x400 }, { 0, 0 } };
    for (int quarter = 0; quarter < 4; quarter++) {
        for (uint32_t i = 0; i < 0x100; i++)
            hd_w16(m, SECOND_TEXT_MAP + QUARTERS[quarter].at + (i >> 4) * 0x40 + (i & 15) * 2, (int)(QUARTERS[quarter].tile + i));
    }
}

/* Demande faite deux fois dans l'original. La seconde ne fixe pas la banque de départ. */
static void map_ask(hd_machine *m, uint32_t from, uint16_t to)
{
    enum { SIZE = 0x0800 };
    map_upload_from(m, from, to, SIZE);
    hd_w16(m, FIRST_MAP, (uint16_t)from);
    hd_w16(m, FIRST_MAP + 3, to);
    hd_w16(m, FIRST_MAP + 5, SIZE);
    hd_set8(m, G_TRANSFERS, ASK_MAP);
}

/* $00:CE75 — S-CPU. */
static void resource_open(hd_machine *m)
{
    viewer_close(m);
    resource_show(m, hd_r16(m, TM_RESOURCE), 0);
    m->hardware->write(m, 0x2105, hd_r8(m, 0x0A) >> 2 & 1);
    uint16_t at = hd_r16(m, G_DECODED_SIZE);
    do {
        hd_w16(m, G_DECODED + at, 0);
        at = (uint16_t)(at + 2);
    } while (at < 0x8000);
    hd_w16(m, G_DECODED_SIZE, at);
    vram_upload_7e8000(m, 0);
    m->hardware->write(m, 0x210B, 0);
    test_tiles_map(m);
    map_ask(m, SECOND_TEXT_MAP, SETUP_SECOND_MAP);
    hd_w16(m, G_PALETTES, 0);
    hd_set8(m, G_TRANSFERS, ASK_COLORS | ASK_MAP);
    vram_queue_flush(m);
    upload_buffer_send(m);
    m->hardware->write(m, 0x2133, 4);
    m->hardware->write(m, 0x212D, 0);
    hd_add8(m, G_SCROLLS + 1, 1);
    hd_add8(m, G_SCROLLS + 3, 2);
    hd_add8(m, TM_STEP, 1);
    viewer_ready(m);
}

/* $00:CF03 — S-CPU. Palette suivante pour toutes les tuiles ; après la dernière, les deux moitiés des couleurs s'échangent. */
static void resource_colors_next(hd_machine *m)
{
    enum { CELLS_SIZE = 0x0800, HALF = 0x0100, ONE = 0x0400, AFTER_LAST = 0x2000 };
    bool past = false;
    for (uint32_t at = SECOND_TEXT_MAP; at < SECOND_TEXT_MAP + CELLS_SIZE; at += 2) {
        int cell = hd_r16(m, at), color = (cell & 0x1C00) + ONE;
        if (color >= AFTER_LAST) {
            color = 0;
            past = true;
        }
        hd_w16(m, at, (cell & 0xE3FF) | color);
    }
    for (uint32_t at = G_PALETTES; past && at < G_PALETTES + HALF; at += 2) {
        int color = hd_r16(m, at);
        hd_w16(m, at, hd_r16(m, at + HALF));
        hd_w16(m, at + HALF, color);
    }
    hd_set8(m, G_TRANSFERS, ASK_COLORS | ASK_MAP);
}

/* $00:CF5F — S-CPU. */
static void resource_scroll(hd_machine *m)
{
    unsigned held = hd_r16(m, G_HELD_PADS);
    if ((held & BUTTON_UP) && hd_r16(m, G_SCROLL_Y) >= 0x1F0)
        hd_add16(m, G_SCROLL_Y, -1);
    if ((held & BUTTON_DOWN) && hd_r16(m, G_SCROLL_Y) < 0x220)
        hd_add16(m, G_SCROLL_Y, 1);
    if ((held & BUTTON_LEFT) && hd_r16(m, G_SCROLLS) >= 0xFC)
        hd_add16(m, G_SCROLLS, -1);
    if ((held & BUTTON_RIGHT) && hd_r16(m, G_SCROLLS) < 0x104)
        hd_add16(m, G_SCROLLS, 1);
}

/* $00:CE11 — S-CPU. */
int test_resource_viewer(hd_machine *m)
{
    int mode;
    switch (hd_r8(m, TM_STEP)) {
    case 0:
        if (opened(m))
            break;
        entry_choose(m, TM_RESOURCE, resource_entry);
        test_resource_show(m);
        break;
    case 1: resource_open(m); break;
    case 2:
        mode = back(m);
        if (mode != NO_MODE)
            return mode;
        if (pressed(m, 0, BUTTON_Y))
            resource_colors_next(m);
        else
            resource_scroll(m);
        break;
    default: break;
    }
    return NO_MODE;
}

/* $00:D49F — S-CPU. Seize carrés de couleur unie. */
static void squares_send(hd_machine *m)
{
    hd_out16(m, 0x4370, 0x1801);
    hd_out16(m, 0x4372, 0xD4C2);
    m->hardware->write(m, 0x4374, 0);
    hd_out16(m, 0x4375, 0x0200);
    hd_out16(m, 0x2116, 0x4000);
    m->hardware->write(m, 0x420B, 0x80);
}

/* $00:D004 — S-CPU. L'original veut d'abord effacer la carte, mais part de l'octet $4000 au lieu de 0 : un seul mot est effacé, plus loin. */
static void palette_open(hd_machine *m)
{
    viewer_close(m);
    squares_send(m);
    m->hardware->write(m, 0x2105, 1);
    m->hardware->write(m, 0x210B, 0x44);
    hd_w16(m, SECOND_TEXT_MAP + 0x4000, 0);
    for (uint32_t row = 0; row < 8; row++) {
        for (uint32_t column = 0; column < 16; column++)
            hd_w16(m, SECOND_TEXT_MAP + 0x190 + row * 0x40 + column * 2, (int)(row * 0x400 + column));
    }
    map_ask(m, SECOND_TEXT_MAP, SETUP_SECOND_MAP);
    for (uint32_t at = 0; at < 0x200; at += 2)
        hd_w16(m, G_PALETTES + at, 0);
    palette_load(m, hd_r16(m, TM_PALETTE), 0);
    hd_set8(m, G_TRANSFERS, ASK_COLORS | ASK_MAP);
    vram_queue_flush(m);
    m->hardware->write(m, 0x2133, 4);
    m->hardware->write(m, 0x2101, 2);
    hd_w8(m, P_TM, 0x11);
    m->hardware->write(m, 0x212D, 0);
    hd_add8(m, G_SCROLLS + 1, 1);
    hd_add8(m, TM_STEP, 1);
    viewer_ready(m);
}

/* $00:CFA0 — S-CPU. */
int test_palette_viewer(hd_machine *m)
{
    switch (hd_r8(m, TM_STEP)) {
    case 0:
        if (opened(m))
            break;
        entry_choose(m, TM_PALETTE, palette_entry);
        test_palette_show(m);
        break;
    case 1: palette_open(m); break;
    case 2: return back(m);
    default: break;
    }
    return NO_MODE;
}

/* --- Sons */

static void silence(hd_machine *m)
{
    hd_w8(m, 0x066F, 0xFF);
    sound_restart(m);
}

/* Numéro suivant ou précédent, sans limite haute. L'entrée de palette lue ensuite ne sert à rien. */
static void sound_choose(hd_machine *m, uint32_t number)
{
    if (direction_repeats(m, 0, BUTTON_RIGHT)) {
        hd_add16(m, number, 1);
        palette_entry(m, hd_r16(m, number));
    }
    if (direction_repeats(m, 0, BUTTON_LEFT) && hd_r16(m, number)) {
        hd_add16(m, number, -1);
        palette_entry(m, hd_r16(m, number));
    }
}

/* $00:D185 — S-CPU. */
void test_music_show(hd_machine *m) { number_show(m, 0x03F0, hd_r16(m, TM_MUSIC)); }

/* $00:D1FC — S-CPU. */
void test_sound_show(hd_machine *m) { number_show(m, 0x0470, hd_r16(m, TM_SOUND)); }

/* $00:D13B — S-CPU. B coupe le son. */
void test_music(hd_machine *m)
{
    uint8_t music = hd_r8(m, TM_MUSIC);
    switch (hd_r8(m, TM_STEP)) {
    case 0:
        if (pressed(m, 0, BUTTON_B))
            silence(m);
        if (opened(m))
            break;
        sound_choose(m, TM_MUSIC);
        test_music_show(m);
        break;
    case 1:
        silence(m);
        music_samples_load(m, music);
        music_load(m, music);
        music_play(m, 1);
        hd_add8(m, TM_STEP, 1);
        break;
    case 2: hd_w8(m, TM_STEP, 0); break;
    default: break;
    }
}

/* $00:D1C1 — S-CPU. Bruitages jusqu'à $4F, voix ensuite. La voix est demandée pour un combattant dont l'adresse n'est pas fixée : c'est la
 * place, dans la carte, de la ligne qui suit. */
void test_sound(hd_machine *m)
{
    uint8_t sound = hd_r8(m, TM_SOUND);
    switch (hd_r8(m, TM_STEP)) {
    case 0:
        if (opened(m))
            break;
        sound_choose(m, TM_SOUND);
        test_sound_show(m);
        break;
    case 1:
        if (!sound)
            silence(m);
        else if (sound < VOICES)
            sound_effect_queue(m, sound);
        else
            voice_play(m, (uint16_t)(hd_r16(m, LINE_PLACES + (hd_r16(m, TM_LINE) & 15u) * 2) + 0x80), sound - VOICES);
        hd_add8(m, TM_STEP, 1);
        break;
    case 2: hd_w8(m, TM_STEP, 0); break;
    default: break;
    }
}

/* --- Mode */

/* $00:D3F2 — S-CPU. Valeurs montrées par la page. */
void test_page_values(hd_machine *m)
{
    switch (hd_r8(m, TM_LINE) >> 4) {
    case 1:
        test_stage_show(m);
        test_fighters_show(m);
        break;
    case 3:
        test_mode_show(m);
        test_switch_1_show(m);
        break;
    case 4:
        test_resource_show(m);
        test_palette_show(m);
        test_music_show(m);
        test_sound_show(m);
        break;
    case 6: test_switch_2_show(m); break;
    default: break;
    }
}

/* $00:CB4C — S-CPU. Relancé sans le bit 7, comme le fait le menu lui-même, il garde sa page. L'original finit par une boucle vide, en
 * $00:CC54. */
void test_setup(hd_machine *m)
{
    if (hd_r8(m, G_MODE)) {
        display_reset(m);
        scroll_reset(m);
        hd_w16(m, 0x0683, 0);
        hd_w16(m, TM_LINE, 0);
        hd_w8(m, TM_MODE, hd_r8(m, G_PREVIOUS_MODE));
        hd_w8(m, TM_MODE + 1, hd_r8(m, G_PREVIOUS_MODE));
    }
    resource_show(m, 0, 0);
    vram_upload_7e8000(m, 0x6000);
    hd_w8(m, P_BG12NBA, 0x66);
    hd_w16(m, G_TEXT_COLOR, 0x2400);
    map_clear(m, 0, 0x1000);
    lzss_decode(m, 0x00C76E);                      /* les textes, page par page */
    text_draw(m, 0x7E0000u | (uint16_t)(hd_r16(m, G_DECODED + (hd_r16(m, TM_LINE) >> 4 & 15u) * 2) + 0x8000), 0);
    hex_digit_draw(m, 0xAC, hd_r8(m, 0x0527));     /* versions des trois puces */
    hex_digit_draw(m, 0xB0, hd_r8(m, 0x0525));
    hex_digit_draw(m, 0xB4, hd_r8(m, 0x0526));
    hd_w16(m, G_NEW_PADS, 0);
    test_page_values(m);
    line_light(m, 0);
    map_upload(m, SETUP_MAP, 0x1000);
    vram_queue_flush(m);
    map_upload(m, 0x3800, 0x1000);
    hd_w8(m, P_BG1SC, 0x33);
    hd_set8(m, G_TRANSFERS, ASK_COLORS);
    hd_w8(m, P_BGMODE, 0);
    line_find(m);
    hd_w8(m, TM_STEP, 0);
    hd_w8(m, TM_STEP + 1, 0);
    hd_w8(m, P_SETINI, 4);
    hd_clear8(m, P_NMITIMEN, 0x30);
    hd_w8(m, P_HDMA, 0);
    hd_w8(m, P_INIDISP, 15);
    hd_w8(m, P_MOSAIC, 0);
    hd_w8(m, P_TM, 1);
    hd_w8(m, P_TS, 1);
    silence(m);
    hd_clear8(m, G_MODE, 0x80);
    hd_w8(m, G_FRAME_MODE, hd_r8(m, G_MODE));
    display_registers_send(m);
    vram_queue_flush(m);
    upload_buffer_send(m);
    scroll_send(m);
    nmi_enable(m);
}

/* $00:CC9C — S-CPU. Action de la ligne courante, d'après l'adresse que la table $00:D2A6 a donnée. */
int test_line_run(hd_machine *m)
{
    switch (hd_r16(m, TM_ACTION)) {
    case 0xCC9F: return page_open(m, 0x10);
    case 0xCCB9: return page_open(m, 0x30);
    case 0xCCBD: return page_open(m, 0x40);
    case 0xCCC5: return page_open(m, 0x60);
    case 0xCCC9: return page_open(m, 0x00);        /* retour, sur la ligne d'où l'on venait */
    case 0xCCCD: return page_open(m, 0x0A);
    case 0xCCD1: return page_open(m, 0x09);
    case 0xCCD5: return page_open(m, 0x03);
    case 0xCCD9: return page_open(m, 0x04);
    case 0xCCDD: return mode_open(m, MODE_FIGHT);
    case 0xCCE9: return test_stage_viewer(m);
    case 0xCD6E: return test_fighters(m);
    case 0xCDD6: return any_mode_open(m);
    case 0xCDF9:
        hd_w8(m, TM_SWITCH_1, switch_choose(m, hd_r8(m, TM_SWITCH_1)));
        test_switch_1_show(m);
        break;
    case 0xCE11: return test_resource_viewer(m);
    case 0xCFA0: return test_palette_viewer(m);
    case 0xD0AF:
        hd_w8(m, TM_SWITCH_2, switch_choose(m, hd_r8(m, TM_SWITCH_2)));
        test_switch_2_show(m);
        break;
    case 0xD0C5: return test_screen_open(m);
    case 0xD10F:                                   /* les modes 2 et 3 n'existent plus : ces trois lignes arrêtent le jeu */
    case 0xD11E:
        if (pressed(m, 0, BUTTON_A))
            hd_w8(m, 0x1020, hd_r16(m, TM_ACTION) == 0xD11E);
        return mode_open(m, 2);
    case 0xD12F: return mode_open(m, 3);
    case 0xD13B: test_music(m); break;
    case 0xD1C1: test_sound(m); break;
    default: break;
    }
    return NO_MODE;
}

/* $00:CC57 — S-CPU. Une trame. */
int test_frame(hd_machine *m)
{
    display_set(m, P_INIDISP, hd_r8(m, P_INIDISP) & 0x7F);
    line_light(m, hd_r16(m, G_TEXT_COLOR));
    int mode = test_line_run(m);
    if (mode != NO_MODE || hd_r8(m, TM_STEP))
        return mode;
    if (pressed(m, 0, BUTTON_DOWN))
        line_next(m);
    if (pressed(m, 0, BUTTON_UP))
        line_previous(m);
    line_light(m, 0);
    map_ask(m, TEXT_MAP, SETUP_MAP);
    return NO_MODE;
}
