#include "settings.h"
#include "display.h"
#include "menu.h"
#include "select.h"
#include "sound.h"
#include "text_map.h"

enum { LINE_KI = 0, LINE_ATTACK, LINE_DEFENSE, LINE_LEVEL, LINE_MUSIC };
enum { LIT = 0x1000, DIM = 0x1400 };

/* $00:9734 (joueur 1) et $00:975C (joueur 2) — S-CPU. */
bool button_repeats(hd_machine *m, unsigned player, uint16_t buttons)
{
    uint32_t time = player ? G_REPEAT_TIMES_2 : G_REPEAT_TIMES_1;
    bool repeats = pressed(m, player, buttons) ||
        (hd_r8(m, time) >= hd_r8(m, player ? G_REPEAT_2 : G_REPEAT_1) && (hd_r16(m, G_HELD_PADS + player * 2) & buttons));
    if (repeats)
        hd_w8(m, time, 0);
    return repeats;
}

/* $02:B567 — S-CPU. Attend si des tuiles de combattant partent déjà à la prochaine trame. */
void settings_send(hd_machine *m)
{
    uint8_t wanted = hd_r8(m, G_TRANSFERS);
    transfer_ask(m, SECOND_MAP, LINE_MAP + 0xC0, 0x5C60, 0x0300);
    if (wanted & 3)
        hd_w8(m, G_TRANSFERS, wanted);
}

/* $02:B585 — S-CPU. */
void settings_draw(hd_machine *m)
{
    number_draw(m, 0x0144, hd_r16(m, M_KI_1), 3);
    number_draw(m, 0x0170, hd_r16(m, M_KI_2), 3);
    number_draw(m, 0x01C8, hd_r8(m, M_ATTACK_1), 2);
    number_draw(m, 0x01F4, hd_r8(m, M_ATTACK_2), 2);
    number_draw(m, 0x024C, hd_r8(m, M_DEFENSE_1), 1);
    number_draw(m, 0x0278, hd_r8(m, M_DEFENSE_2), 1);
    number_draw(m, 0x02F8, hd_r8(m, M_LEVEL), 1);
    text_draw(m, 0x020000u | hd_r16(m, 0x02BE5E + hd_r16(m, M_MUSIC) * 2u), 0x1354);
}

/* $02:B517 — S-CPU. « 1P », « 2P » ou « CP » de chaque côté, puis les valeurs. */
void settings_page_draw(hd_machine *m)
{
    enum { DIGIT_1 = 0x2C2, DIGIT_2 = 0x2C4, LETTER_C = 0x2E8 };
    tile16_place(m, 0x10F4, hd_r16(m, M_ALONE_1) ? LETTER_C : DIGIT_2);
    tile16_place(m, 0x10C4, hd_r16(m, M_ALONE_2) ? LETTER_C : DIGIT_1);
    line_color(m, 3, LIT);
    settings_draw(m);
    settings_send(m);
}

/* $02:B61D — S-CPU. */
void settings_line_show(hd_machine *m)
{
    uint8_t line = hd_r8(m, S_SETTING), shown = hd_r8(m, S_SETTING_SHOWN);
    line_color(m, (uint8_t)(line * 2 + 5), LIT);
    if (line != shown) {
        line_color(m, (uint8_t)(shown * 2 + 5), DIM);
        hd_w8(m, S_SETTING_SHOWN, line);
    }
    settings_send(m);
}

static void changed(hd_machine *m, uint32_t setting, int value)
{
    hd_w16(m, setting, value);
    sound_effect_queue(m, SOUND_CURSOR);
}

/* Chaque joueur règle son côté ; un seul changement par trame. */
static void pair_change(hd_machine *m, uint32_t first, int step, int low_1, int low_2, int high)
{
    for (int way = -1; way <= 1; way += 2) {
        for (unsigned player = 0; player < 2; player++) {
            uint32_t setting = first + player * 6;
            int value = hd_r16(m, setting);
            if (!button_repeats(m, player, way < 0 ? BUTTON_LEFT : BUTTON_RIGHT))
                continue;
            if (way < 0 ? value < (player ? low_2 : low_1) : value >= high)
                continue;
            changed(m, setting, value + way * step);
            return;
        }
    }
}

/* $02:B6F7 — S-CPU. Ki, de 10 en 10. La limite basse n'est pas la même : partant de 400, chacun s'arrête à 10. */
void setting_ki(hd_machine *m) { pair_change(m, M_KI_1, 10, 17, 16, 900); }

/* $02:B76A — S-CPU. */
void setting_attack(hd_machine *m) { pair_change(m, M_ATTACK_1, 1, 1, 1, 10); }

/* $02:B7D7 — S-CPU. */
void setting_defense(hd_machine *m) { pair_change(m, M_DEFENSE_1, 1, 1, 1, 5); }

/* $02:B844 — S-CPU. Niveau de l'ordinateur, de 1 à 4, réglé par l'un ou l'autre. */
void setting_level(hd_machine *m)
{
    int level = hd_r16(m, M_LEVEL);
    if (pressed_any(m, BUTTON_LEFT) && level != 1)
        changed(m, M_LEVEL, level - 1);
    else if (pressed_any(m, BUTTON_RIGHT) && level < 4)
        changed(m, M_LEVEL, level + 1);
}

/* $02:B883 — S-CPU. Musique, de 0 (au hasard) à 10 (aucune), en boucle. */
void setting_music(hd_machine *m)
{
    int music = hd_r16(m, M_MUSIC);
    if (pressed_any(m, BUTTON_LEFT))
        changed(m, M_MUSIC, music ? music - 1 : 10);
    else if (pressed_any(m, BUTTON_RIGHT))
        changed(m, M_MUSIC, music == 10 ? 0 : music + 1);
}

/* $02:B6B8 — S-CPU. */
void settings_change(hd_machine *m)
{
    switch (hd_r8(m, S_SETTING) & 7) {
    case LINE_KI: setting_ki(m); break;
    case LINE_ATTACK: setting_attack(m); break;
    case LINE_DEFENSE: setting_defense(m); break;
    case LINE_LEVEL: setting_level(m); break;
    case LINE_MUSIC: setting_music(m); break;
    default: break;
    }
}

bool settings_step(hd_machine *m)
{
    int line = hd_r8(m, S_SETTING);
    if (pressed_any(m, BUTTON_A)) {
        sound_effect_queue(m, SOUND_CHOOSE);
        return true;
    }
    if (pressed_any(m, BUTTON_UP)) {
        if (line) {
            hd_w8(m, S_SETTING, line - 1);
            sound_effect_queue(m, SOUND_CURSOR);
        }
    } else if (pressed_any(m, BUTTON_DOWN)) {
        if (line < LINE_MUSIC) {
            hd_w8(m, S_SETTING, line + 1);
            sound_effect_queue(m, SOUND_CURSOR);
        }
    } else {
        settings_change(m);
    }
    return false;
}
