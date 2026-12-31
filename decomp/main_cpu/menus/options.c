#include "options.h"
#include "fight_start.h"
#include "menu.h"
#include "sound.h"
#include "text_map.h"
#include "title.h"

enum { LINE_SOUND = 0, LINE_STAGE_COLOR, LINE_RUSH_BATTLE, LINE_KNOCK_AWAY, LINE_EFFECT, LINE_MUSIC, LINE_COUNT };
enum { /* essai des sons */
    M_MUSIC_WAIT = 0x1AF3,             /* trames depuis la dernière musique, jusqu'à 16 */
    M_VOICE_PLAYED = 0x1AF5,
    M_SOUNDS_READY = 0x1AF7,           /* bruitages chargés à la place de la musique */
    MUSIC_WAIT = 16
};
/* Bruitages à essayer : d'abord les communs, puis ceux des personnages, puis les voix. Tables $06:D5DE et $06:D628. */
enum { EFFECT_FIGHTERS = 0x2C, EFFECT_VOICES = 0x4A, EFFECT_COUNT = 0x78, EFFECT_SOUNDS = 0x06D5DE, EFFECT_CHARACTERS = 0x06D628 };

static void cursor_sound(hd_machine *m) { sound_effect_queue(m, SOUND_MENU_CURSOR); }

/* Valeur suivante ou précédente, en boucle entre `first` et `last` ; vrai si elle a changé. */
static bool value_turn(hd_machine *m, uint32_t at, int first, int last)
{
    int value = hd_r8(m, at);
    if (pressed_any(m, BUTTON_RIGHT))
        value = value == last ? first : value + 1;
    else if (pressed_any(m, BUTTON_LEFT))
        value = value == first ? last : value - 1;
    else
        return false;
    hd_w8(m, at, value);
    cursor_sound(m);
    return true;
}

static bool value_flip(hd_machine *m, uint32_t at)
{
    if (!pressed_any(m, BUTTON_LEFT | BUTTON_RIGHT))
        return false;
    hd_w8(m, at, hd_r8(m, at) ^ 1);
    cursor_sound(m);
    return true;
}

/* $02:851B — S-CPU. Mono ou stéréo : ordres $86 et $87 au pilote sonore. */
void option_sound(hd_machine *m)
{
    if (value_flip(m, O_STEREO))
        music_queue(m, (uint8_t)(0x86 + hd_r8(m, O_STEREO)));
}

/* $02:853E — S-CPU. */
void option_stage_color(hd_machine *m) { value_turn(m, O_STAGE_COLOR, 0, 3); }

/* $02:856D — S-CPU. */
void option_rush_battle(hd_machine *m) { value_flip(m, O_RUSH_BATTLE); }

/* $02:8584 — S-CPU. */
void option_knock_away(hd_machine *m) { value_flip(m, O_KNOCK_AWAY); }

/* $02:859B — S-CPU. Essai des bruitages. Ceux d'un personnage demandent d'abord ses sons, donc le joueur 1 le devient. Une voix
 * occupe la ligne jusqu'à sa fin. */
void option_effect(hd_machine *m)
{
    if (hd_r8(m, M_VOICE_PLAYED)) {
        if (hd_r8(m, 0x0671) == 0xFF)
            hd_w8(m, M_VOICE_PLAYED, 0);
        return;
    }
    value_turn(m, O_SOUND, 0, EFFECT_COUNT - 1);
    if (!pressed_any(m, BUTTON_A))
        return;
    uint8_t number = hd_r8(m, O_SOUND);
    if (number >= EFFECT_VOICES) {
        voice_play(m, 0x0080, (uint8_t)(number - EFFECT_VOICES)); /* X n'est pas fixé ici : reste de l'affichage du logo */
        hd_add8(m, M_VOICE_PLAYED, 1);
        return;
    }
    uint8_t sound = hd_r8(m, EFFECT_SOUNDS + (uint32_t)number);
    if (number < EFFECT_FIGHTERS) {
        sound_effect_queue(m, sound);
        return;
    }
    uint8_t character = hd_r8(m, EFFECT_CHARACTERS + (uint32_t)(number - EFFECT_FIGHTERS));
    hd_w8(m, PLAYER_1, character);
    fighter_init(m, PLAYER_1, character);
    fighter_sounds_load(m, PLAYER_1);
    fighter_sound(m, PLAYER_1, sound);
}

/* $02:862C — S-CPU. Essai des musiques. */
void option_music(hd_machine *m)
{
    value_turn(m, O_MUSIC, 1, 20);
    if (pressed_any(m, BUTTON_A)) {
        hd_w8(m, M_SOUNDS_READY, 0);
        music_fade(m);
        if (hd_r8(m, M_MUSIC_WAIT) >= MUSIC_WAIT) {
            music_change(m, hd_r8(m, O_MUSIC));
            hd_w8(m, M_MUSIC_WAIT, 0);
        }
    }
    if (hd_r8(m, M_MUSIC_WAIT) < MUSIC_WAIT)
        hd_add8(m, M_MUSIC_WAIT, 1);
}

/* $02:84E1 — S-CPU. Change la valeur de la ligne éclairée. */
void options_change(hd_machine *m)
{
    static void (*const LINES[LINE_COUNT])(hd_machine *) = {
        option_sound, option_stage_color, option_rush_battle, option_knock_away, option_effect, option_music
    };
    int line = hd_r8(m, O_LINE) & 7;
    LINES[line < LINE_MUSIC ? line : LINE_MUSIC](m);
}

/* $02:869D — S-CPU. Écrit les six valeurs ; les textes sont en banque $02. */
void options_draw(hd_machine *m)
{
    static const struct { uint16_t value, texts, at; } VALUES[] = {
        { O_STEREO, 0x8B7A, 0x13AC }, { O_STAGE_COLOR, 0x8B7E, 0x1424 }, { O_RUSH_BATTLE, 0x8B86, 0x14B0 },
        { O_KNOCK_AWAY, 0x8B86, 0x1530 }, { O_MUSIC, 0x8B8A, 0x1614 }
    };
    for (unsigned i = 0; i < sizeof VALUES / sizeof *VALUES; i++) {
        uint32_t text = 0x020000u | (uint16_t)(VALUES[i].texts + hd_r16(m, VALUES[i].value) * 2);
        text_draw(m, 0x020000u | hd_r16(m, text), VALUES[i].at);
    }
    number_draw(m, 0x05B0, hd_r8(m, O_SOUND), 3);
}

/* $02:8783 — S-CPU. Éclaire la ligne courante, éteint la précédente. */
void options_line_show(hd_machine *m)
{
    uint8_t line = hd_r8(m, O_LINE), shown = hd_r8(m, O_LINE_SHOWN);
    line_color(m, (uint8_t)((line & 7) * 2 + 14), TEXT_LIT);
    if (line != shown) {
        line_color(m, (uint8_t)((shown & 7) * 2 + 14), TEXT_DIM);
        hd_w8(m, O_LINE_SHOWN, line);
    }
    menu_lines_send(m);
}

/* $02:8445 — S-CPU. */
bool options_step(hd_machine *m)
{
    if (pressed_any(m, BUTTON_B)) {
        hd_w8(m, M_SOUNDS_READY, 0);
        music_change(m, TITLE_MUSIC);
        hd_w8(m, M_STEP, 0x0B);
        cursor_sound(m);
        return true;
    }
    int line = hd_r8(m, O_LINE) & 7;
    bool up = pressed_any(m, BUTTON_UP);
    if (up || pressed_any(m, BUTTON_DOWN)) {
        line = up ? (line ? line - 1 : LINE_COUNT - 1) : line == LINE_COUNT - 1 ? 0 : line + 1;
        hd_w8(m, O_LINE, line);
        if (line == LINE_EFFECT && !hd_r8(m, M_SOUNDS_READY)) {
            hd_add8(m, M_SOUNDS_READY, 1);
            music_stop(m);
            music_samples_load(m, 1);
        }
        cursor_sound(m);
    } else {
        options_change(m);
    }
    options_draw(m);
    options_line_show(m);
    if (hd_r8(m, O_LINE) != LINE_EFFECT)
        hd_w8(m, M_VOICE_PLAYED, 0);
    return false;
}
