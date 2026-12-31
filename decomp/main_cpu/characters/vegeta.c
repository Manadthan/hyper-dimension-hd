/* États propres à Vegeta. Dans les manipulations, le personnage regarde à droite. */
#include "characters.h"
#include "commands.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "movement.h"
#include "reactions.h"
#include "scenes.h"
#include "sound.h"
#include "states.h"
#include "techniques.h"
#include "walk.h"

/* $20:9139 — S-CPU. État $03. Repos accroupi : se tourne vers l'adversaire, attaque, recharge ou marche ; sinon l'animation
 * boucle entre les trames 8 et $2B. */
void vegeta_state_03(hd_machine *m, uint16_t fighter)
{
    if (!fighter_turn_check(m, fighter, false)) {
        if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
            fighter_try_walk(m, fighter);
            if (hd_r8(m, fighter + FT_STATE) == 3 && hd_r8(m, fighter + FT_STATE_TIME) >= 0x2B)
                hd_w8(m, fighter + FT_STATE_TIME, 8);
        }
    }
}

/* $20:91B6 — S-CPU. États $0C, $71. Recharge du ki tant que Y et B sont tenus : l'étape 5 reboucle à la trame $13. Relâcher
 * laisse finir l'animation, puis le repos revient. */
void vegeta_state_0c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1)
        hd_w8(m, fighter + FT_WORK_0, 0);
    if (time == 0x0F)
        fighter_charge_palette(m, fighter);
    if (!hd_r8(m, fighter + FT_WORK_0) && (hd_r16(m, fighter + FT_HELD_RAW) & 0xC000) == 0xC000) {
        uint8_t value = hd_r8(m, fighter + FT_PHASE + 1u);
        if (value != hd_r8(m, fighter + FT_PHASE) && value == 5)
            hd_w16(m, fighter + FT_STATE_TIME, 0x13);
        fighter_charge(m, fighter);
        return;
    }
    hd_add8(m, fighter + FT_WORK_0, 1);
    if (hd_r8(m, fighter + FT_FRAME_TIME) == 0xF0) {
        hd_w8(m, fighter + FT_FRAME_TIME + 1u, 0xFF);
        fighter_palette_restore(m, fighter);
    } else if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        state_rest(m, fighter);
    }
}

/* $20:920D — S-CPU. État $3C. Pose de début de combat. Dans le mode 6, l'image est décalée de 16 pixels vers l'arrière de la
 * trame $45 à l'étape $14. */
void vegeta_state_3c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_w16(m, fighter + FT_WORK_0, hd_r16(m, fighter + FT_SCREEN_X + 1u));
    } else if ((hd_r8(m, G_MODE) & 0x7F) == 6 && time >= 0x45) {
        if (hd_r8(m, fighter + FT_PHASE) >= 0x14)
            hd_w16(m, fighter + FT_SCREEN_X + 1u, hd_r16(m, fighter + FT_WORK_0));
        else if (hd_r8(m, fighter + FT_FACING) & 0x40)
            hd_w16(m, fighter + FT_SCREEN_X + 1u, hd_r16(m, fighter + FT_WORK_0) + 0x10);
        else
            hd_w16(m, fighter + FT_SCREEN_X + 1u, hd_r16(m, fighter + FT_WORK_0) - 0x10);
    }
}

/* $20:9257 — S-CPU. État $3E. Vaincu : palette sombre pendant le fondu. */
void vegeta_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1)
        fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0x98));
}

/* $20:9272 — S-CPU. État $82. Vaincu en vol : l'animation reboucle à la trame 8 jusqu'à la fin du fondu. */
void vegeta_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 8);
}

/* $20:9280 — S-CPU. État $93 (B de loin). Avance de 3 pixels par trame entre les trames 6 et $18. */
void vegeta_state_93(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        state_rest(m, fighter);
        break;
    case 6:
        fighter_forward(m, fighter, 0x300);
        break;
    case 0x18:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $20:92C9 — S-CPU. État $95 (bas + B). Frappe une seconde fois à la trame $0C. */
void vegeta_state_95(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest_crouched(m, fighter);
    else if (time == 0x0C)
        fighter_attack_start(m, fighter);
}

/* $20:92DF — S-CPU. État $9C (avant, bas, bas-avant, B, au sol). Coup montant : frappe aux trames $0C et $12, saute à
 * l'étape 2 et retombe à l'étape 6. L'étape 8 (élan en diagonale) n'existe dans aucune animation de cet état ; son code est
 * le même que celui de l'état $CC. L'original teste l'octet entier du sens et non son bit 6. */
void vegeta_state_9c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time != 0x12 && time != 0x0C) {
        if (time >= 2) {
        } else {
            hd_w16(m, fighter + FT_SPEED_X, 0);
            uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
            hd_w16(m, fighter + FT_SPEED_Y, value);
        }
        switch (hd_r8(m, fighter + FT_PHASE)) {
        case 0:
            fighter_stop(m, fighter);
            break;
        case 2:
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x100 : 0x100);
            hd_w16(m, fighter + FT_SPEED_Y, -0x800);
            break;
        case 5:
            if (time == 0x1E) {
                hd_w8(m, fighter + FT_SPEED_Y, 1);
                hd_w8(m, fighter + FT_SPEED_X, 0);
                hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
            }
            break;
        case 6:
            hd_w8(m, fighter + FT_STATE_TIME, 0x1F);
            if (fighter_landed(m, fighter)) {
                fighter_stop(m, fighter);
                fighter_sound(m, fighter, 0x0C);
                hd_w8(m, fighter + FT_STATE_TIME, 0x24);
            }
            break;
        case 7:
            if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u)))
                state_rest(m, fighter);
            break;
        case 8:
            switch (time) {
            case 1:
                hd_w16(m, fighter + FT_SPEED_X, 0);
                hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
                break;
            case 4:
                if (!hd_r8(m, fighter + FT_FACING)) {
                    hd_w16(m, fighter + FT_WORK_0, 0x400);
                    hd_w16(m, fighter + FT_WORK_4, 0xFE00);
                    hd_w16(m, fighter + FT_SPEED_X, 0x300);
                } else {
                    hd_w16(m, fighter + FT_WORK_0, 0xFC00);
                    hd_w16(m, fighter + FT_WORK_4, 0x200);
                    hd_w16(m, fighter + FT_SPEED_X, -0x300);
                }
                hd_w16(m, fighter + FT_SPEED_Y, -0x300);
                hd_w16(m, fighter + FT_WORK_2, 0x200);
                hd_w16(m, fighter + FT_WORK_6, 0xFE80);
                break;
            case 0x12:
                hd_set8(m, fighter + FT_FLAGS_28, 8);
                fighter_stop(m, fighter);
                break;
            }
            break;
        }
        return;
    }
    fighter_attack_start(m, fighter);
}

/* $20:9385 — S-CPU. État $9D (? + X, au sol). Saisie : trois coups, aux trames $20, $38 et $60, puis 40 de dégât à la trame
 * $66 et recul par l'état $B0. */
void vegeta_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time) {
        if (time == 1) {
            fighter_palette_restore(m, other);
            hd_w16(m, other + FT_SPEED_X, 0);
            hd_w16(m, other + FT_SPEED_Y, 0);
            hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
            hd_set8(m, other + FT_CONTACTS, 0x40);
        } else if (time == 0x20 || time == 0x38 || time == 0x60) {
            fighter_sound(m, other, 0x30);
        } else if (time == 0x66) {
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x800,
                    .stun = 4 });
            fighter_set_state(m, fighter, 0xB0);
            return;
        }
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x209435);
        return;
    }
    fighter_set_state(m, fighter, 0xB0);
}

/* $20:95B1 — S-CPU. État $9E (bas-arrière, haut-avant, Y, au sol). Suite de bonds : montée à la trame 4, plongeon à la trame
 * $15, recul à la trame $30, puis chute. Vers la gauche, le plongeon est moins rapide (3 pixels par trame au lieu de 5). */
void vegeta_state_9e(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time != 1 && time == 4) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x300 : 0x300);
            hd_w16(m, fighter + FT_SPEED_Y, -0x800);
        }
        return;
    }
    case 2: {
        uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
        if (time2 == 0x15) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x300 : 0x500);
            hd_w16(m, fighter + FT_SPEED_Y, 0x300);
            return;
        }
        if (time2 != 0x1A)
            return;
        break;
    }
    case 3:
    case 4: {
        uint8_t time3 = hd_r8(m, fighter + FT_STATE_TIME);
        if (time3 == 0x30) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? 0x200 : -0x300);
            hd_w16(m, fighter + FT_SPEED_Y, -0x500);
            return;
        }
        if (time3 != 0x37)
            return;
        break;
    }
    case 5:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x38) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? 0x100 : -0x100);
            hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        } else {
            hd_w8(m, fighter + FT_STATE_TIME, 0x39);
            if (fighter_landed(m, fighter)) {
                state_rest(m, fighter);
                fighter_stop(m, fighter);
            }
        }
        return;
    }
    fighter_stop(m, fighter);
}

/* $20:967F — S-CPU. État $9F (bas, bas-avant, avant, X, au sol). Bond : élan pendant l'étape 2, arrêt à la trame $11, chute
 * à la trame $14, puis l'état devient un saut ordinaire où une attaque est déjà comptée. */
void vegeta_state_9f(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 2:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, -0x300);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, 0x300);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        hd_w16(m, fighter + FT_SPEED_Y, -0x300);
        hd_w16(m, fighter + FT_WORK_2, 0x300);
        break;
    case 3:
        if (time == 0x11) {
            fighter_stop(m, fighter);
        } else if (time == 0x14) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_2));
        }
        break;
    case 4:
        fighter_jump_attack_count(m, fighter);
        state_jump_begin(m, fighter);
        break;
    }
}

/* $20:9739 — S-CPU. État $A2 ((R) + Y, au sol). Passe derrière l'adversaire dans l'ordre du dessin, puis bondit vers lui à
 * la trame $18. */
void vegeta_state_a2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_draw_behind(m, fighter);
        break;
    case 3:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x18)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 4:
    case 5:
    case 6:
    case 7:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:97C7 — S-CPU. États $A4, $CF (bas, bas-avant, avant, B, au sol ; bas, bas-avant, avant, B, en vol). Premier coup d'une
 * suite de trois. À partir de la trame 8, la même manipulation refaite est notée dans +$F0 et l'état suivant s'enchaîne à la
 * fin de l'animation. Pour la reconnaître, l'original appelle la recherche de commande puis remet l'état d'avant, gardé dans
 * +$F4 à +$FF. */
void vegeta_state_a4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        if (!hd_r8(m, fighter + FT_WORK_0))
            state_rest(m, fighter);
        else
            fighter_set_state(m, fighter, (uint8_t)(hd_r8(m, fighter + FT_STATE) + 1));
    } else if (time == 1) {
        hd_w16(m, fighter + FT_WORK_0, 0);
        hd_w16(m, fighter + FT_WORK_2, 0);
    } else {
        if (time == 4)
            fighter_forward(m, fighter, 0x200);
        else if (time == 0x14)
            fighter_forward(m, fighter, 0x300);
        if (time >= 8 && !hd_r8(m, fighter + FT_WORK_0)) {
            hd_w16(m, fighter + FT_WORK_4, hd_r16(m, fighter + FT_STATE));
            hd_w16(m, fighter + FT_WORK_6, hd_r16(m, fighter + FT_PHASE));
            hd_w16(m, fighter + FT_WORK_8, hd_r16(m, fighter + FT_STATE_TIME));
            hd_w16(m, fighter + FT_WORK_A, hd_r16(m, fighter + FT_FLAGS_25));
            hd_w16(m, fighter + FT_WORK_C, hd_r16(m, fighter + FT_SPEED_X));
            hd_w16(m, fighter + FT_WORK_E, hd_r16(m, fighter + FT_SPEED_Y));
            if (command_match(m, fighter)) {
                hd_w16(m, fighter + FT_LATE_COMMAND, 0);
                if ((uint8_t)(hd_r8(m, fighter + FT_WORK_4) + 1) == hd_r8(m, fighter + FT_STATE))
                    hd_add8(m, fighter + FT_WORK_0, 1);
                hd_w16(m, fighter + FT_STATE, hd_r16(m, fighter + FT_WORK_4));
                hd_w16(m, fighter + FT_PHASE, hd_r16(m, fighter + FT_WORK_6));
                hd_w16(m, fighter + FT_STATE_TIME, hd_r16(m, fighter + FT_WORK_8));
                hd_w16(m, fighter + FT_FLAGS_25, hd_r16(m, fighter + FT_WORK_A));
                hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_C));
                hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_E));
            }
        }
    }
}

/* $20:9885 — S-CPU. États $A5, $D0 (bas, bas-avant, avant, B, au sol ; bas, bas-avant, avant, B, en vol). Deuxième coup de
 * la suite, sur le même principe ; la commande est écoutée dès la trame 1. */
void vegeta_state_a5(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        if (!hd_r8(m, fighter + FT_WORK_0))
            state_rest(m, fighter);
        else
            fighter_set_state(m, fighter, (uint8_t)(hd_r8(m, fighter + FT_STATE) + 1));
    } else {
        switch (time) {
        case 1:
            fighter_attack_start(m, fighter);
            hd_w16(m, fighter + FT_WORK_0, 0);
            hd_w16(m, fighter + FT_WORK_2, 0);
            fighter_forward(m, fighter, 0x200);
            if (hd_r16(m, fighter + FT_WORK_0))
                return;
            break;
        case 4:
            fighter_forward(m, fighter, 0x400);
            if (hd_r16(m, fighter + FT_WORK_0))
                return;
            break;
        case 0x0C:
            fighter_forward(m, fighter, 0x200);
            if (hd_r16(m, fighter + FT_WORK_0))
                return;
            break;
        default:
            if (hd_r8(m, fighter + FT_WORK_0))
                return;
            break;
        }
        hd_w16(m, fighter + FT_WORK_4, hd_r16(m, fighter + FT_STATE));
        hd_w16(m, fighter + FT_WORK_6, hd_r16(m, fighter + FT_PHASE));
        hd_w16(m, fighter + FT_WORK_8, hd_r16(m, fighter + FT_STATE_TIME));
        hd_w16(m, fighter + FT_WORK_A, hd_r16(m, fighter + FT_FLAGS_25));
        hd_w16(m, fighter + FT_WORK_C, hd_r16(m, fighter + FT_SPEED_X));
        hd_w16(m, fighter + FT_WORK_E, hd_r16(m, fighter + FT_SPEED_Y));
        if (command_match(m, fighter)) {
            hd_w16(m, fighter + FT_LATE_COMMAND, 0);
            if ((uint8_t)(hd_r8(m, fighter + FT_WORK_4) + 1) == hd_r8(m, fighter + FT_STATE))
                hd_add8(m, fighter + FT_WORK_0, 1);
            hd_w16(m, fighter + FT_STATE, hd_r16(m, fighter + FT_WORK_4));
            hd_w16(m, fighter + FT_PHASE, hd_r16(m, fighter + FT_WORK_6));
            hd_w16(m, fighter + FT_STATE_TIME, hd_r16(m, fighter + FT_WORK_8));
            hd_w16(m, fighter + FT_FLAGS_25, hd_r16(m, fighter + FT_WORK_A));
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_C));
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_E));
        }
    }
}

/* $20:993A — S-CPU. États $A6, $D1 (bas, bas-avant, avant, B, au sol ; bas, bas-avant, avant, B, en vol). Troisième coup de
 * la suite : frappe aux trames 1 et $1C. */
void vegeta_state_a6(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        fighter_stop(m, fighter);
        break;
    case 1:
        fighter_attack_start(m, fighter);
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x1C:
        fighter_attack_start(m, fighter);
        break;
    }
}

/* $20:9978 — S-CPU. État $A7 (arrière, bas-arrière, bas, bas-avant, avant, Y, au sol). Course vers l'adversaire à 4 pixels
 * par trame entre les trames $1C et $44 ; à moins de 48 pixels de lui, l'attaque $A8 part. */
void vegeta_state_a7(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 2) {
        fighter_technique_graphics(m, fighter);
    } else if (time >= 0x0C) {
        if (time == 0x1C) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x400 : 0x400);
        } else if (time == 0x44) {
            fighter_stop(m, fighter);
        } else {
            uint16_t value = hd_r16(m, PLAYER_1 + FT_SCREEN_X + 1u);
            uint16_t value2 = hd_r16(m, PLAYER_2 + FT_SCREEN_X + 1u);
            if (hd_distance(value, value2) < 0x30) {
                fighter_set_state(m, fighter, 0xA8);
                fighter_stop(m, fighter);
            }
        }
    }
}

/* $20:99E3 — S-CPU. États $A9, $D3 (bas, haut, Y, au sol ; bas, haut, Y, en vol). Charge la palette et les tuiles de la
 * technique ; le reste vient de l'animation. */
void vegeta_state_a9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_extra_palette_load(m, fighter, 0x11C);
        break;
    case 2:
        fighter_technique_graphics(m, fighter);
        break;
    }
}

/* $20:9A09 — S-CPU. État $AB (bas, bas-arrière, arrière, Y, en l'air). S'arrête en l'air, lance sa technique, puis retombe à
 * partir de la trame $2A. */
void vegeta_state_ab(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        fighter_stop(m, fighter);
        hd_w8(m, fighter + FT_CONTACTS, 0x10);
    } else if (time == 2) {
        fighter_technique_graphics(m, fighter);
    } else if (time >= 0x2A) {
        if (time == 0x2A)
            hd_w16(m, fighter + FT_SPEED_Y, 0x200);
        hd_w8(m, fighter + FT_STATE_TIME, 0x2F);
        if (fighter_landed(m, fighter))
            state_rest(m, fighter);
    }
}

/* $20:9A43 — S-CPU. États $AC, $D5 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Technique au rayon chargé, sur le modèle du Kamehameha : A relâché tôt raccourcit la charge (+$F0 : 1, 2, ou 0 si
 * tenu). L'état $B5, ou $B6 en vol, attend ensuite la fin du projectile. */
void vegeta_state_ac(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0xB6 : 0xB5);
    } else {
        if (time == 1) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, fighter + FT_WORK_1, 0);
            hd_set8(m, fighter + FT_FLAGS_27, 0x20);
        } else if (time == 2) {
            fighter_extra_graphics_load(m, fighter, 0x4D, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
            fighter_extra_palette_load(m, fighter, 0x130);
        } else if (time >= 0x2B) {
            return;
        }
        beam_place(m, fighter, 0x18);
        if (!(hd_r8(m, fighter + FT_HELD_RAW) & 0x80) && !hd_r8(m, fighter + FT_WORK_0)) {
            uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
            if (time2 < 0x14)
                hd_w8(m, fighter + FT_WORK_0, 1);
            else if (time2 < 0x24)
                hd_w8(m, fighter + FT_WORK_0, 2);
        }
        hd_add8(m, beam + BM_SIZE, 1);
        hd_add8(m, beam + BM_SIZE, 1);
        uint8_t time3 = hd_r8(m, fighter + FT_STATE_TIME);
        if (time3 >= 0x14 && hd_r8(m, fighter + FT_WORK_0)) {
            uint8_t work = hd_r8(m, fighter + FT_WORK_0);
            if (work == 1) {
                hd_w8(m, fighter + FT_OBJECTS_DONE, 0x18);
                hd_w8(m, fighter + FT_BEAMS_DONE, 0x18);
            } else if (time3 < 0x20 || !work) {
                return;
            } else {
                hd_w8(m, fighter + FT_OBJECTS_DONE, 0x10);
                hd_w8(m, fighter + FT_BEAMS_DONE, 0x10);
            }
            hd_w8(m, fighter + FT_STATE_TIME, 0x2A);
        }
    }
}

/* $20:9AFA — S-CPU. États $B5, $B6. Suite de l'état $AC : attend la fin du projectile correspondant à la charge ($0B, $0C ou
 * $0D de la famille 1). */
void vegeta_state_b5(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        state_rest(m, fighter);
    } else if (!hd_r8(m, fighter + FT_WORK_1)) {
        uint8_t work = hd_r8(m, fighter + FT_WORK_0);
        if (!work) {
            if (object_of_kind(m, fighter, 0xD01))
                return;
            hd_w8(m, fighter + FT_STATE_TIME, 0x48);
        } else if (work == 2) {
            if (object_of_kind(m, fighter, 0xC01))
                return;
            hd_w8(m, fighter + FT_STATE_TIME, 0x4C);
        } else {
            if (object_of_kind(m, fighter, 0xB01))
                return;
            hd_w8(m, fighter + FT_STATE_TIME, 0x50);
        }
        hd_add8(m, fighter + FT_WORK_1, 1);
    }
}

/* $20:9B3B et $20:A334 — S-CPU. États $AD, $D4 (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki) ; bas,
 * bas-arrière, arrière, A, en vol (5 de ki)). Charge les tuiles de la technique ; le reste vient de l'animation. */
void vegeta_state_ad(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        break;
    case 2:
        fighter_technique_graphics(m, fighter);
        break;
    }
}

/* $20:9B66 — S-CPU. État $AE (haut, bas, Y, au sol). Saisie : l'adversaire est tenu, emporté vers le haut à la trame $12,
 * puis lâché dans l'état $4A pendant que l'état $AF commence. */
void vegeta_state_ae(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    fighter_ignore_hit(m, fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, other, 0x4A);
        fighter_set_state(m, fighter, 0xAF);
    } else {
        switch (time) {
        case 1:
            hd_clear8(m, other + FT_FLAGS_25, 8);
            hd_set8(m, other + FT_CONTACTS, 0x40);
            hd_clear8(m, fighter + FT_FLAGS_25, 8);
            fighter_beam_end(m, other);
            fighter_set_state(m, other, 0x30);
            fighter_palette_restore(m, other);
            fighter_stop(m, other);
            hd_set8(m, fighter + FT_FLAGS_27, 1);
            fighter_draw_behind(m, fighter);
            break;
        case 2:
            fighter_technique_graphics(m, fighter);
            break;
        case 0x0A:
        case 0x22:
            hd_add8(m, fighter + FT_PHASE, 1);
            fighter_hold_opponent(m, fighter, 0x209C4D);
            hd_add8(m, fighter + FT_PHASE, -1);
            return;
        case 0x12:
            hd_w16(m, fighter + FT_SPEED_Y, -0x900);
            hd_add8(m, fighter + FT_PHASE, 1);
            fighter_hold_opponent(m, fighter, 0x209C4D);
            hd_add8(m, fighter + FT_PHASE, -1);
            return;
        default:
            if (time >= 0x22) {
                if (time == 0x23) {
                    hd_w16(m, fighter + FT_SPEED_Y, 0);
                    hd_w16(m, other + FT_SPEED_Y, 0);
                    hd_w16(m, other + FT_SPEED_Y, 0);
                }
                return;
            }
            break;
        }
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x209C4D);
    }
}

/* $20:9D29 — S-CPU. État $AF. Suite de l'état $AE : joue l'animation jusqu'à l'étape $25, puis passe à l'état $B2. */
void vegeta_state_af(hd_machine *m, uint16_t fighter)
{
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, fighter_opponent(fighter));
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
            hd_w8(m, fighter + FT_SPEED_X, 0);
            hd_w8(m, fighter + FT_SPEED_Y, 0);
        }
        break;
    case 0x25:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            fighter_set_state(m, fighter, 0xB2);
        break;
    }
}

/* $20:9DB6 — S-CPU. État $B2. Suite de l'état $AF : une boule grossit 40 trames, descend de 4 pixels par trame jusqu'au sol,
 * y éclate, et la lumière emplit l'image pendant 120 trames ; l'adversaire subit alors 150 de dégât et le combattant
 * retombe. */
void vegeta_state_b2(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0x24:
        hd_w8(m, fighter + FT_WORK_2, 0x28);
        break;
    case 0x25:
        hd_add8(m, fighter + FT_WORK_2, -1);
        if (!hd_r8(m, fighter + FT_WORK_2)) {
            hd_w16(m, fighter + FT_STATE_TIME, 0xB6);
        } else {
            hd_add8(m, beam + BM_SIZE, 1);
            hd_w16(m, fighter + FT_STATE_TIME, 0x96);
        }
        break;
    case 0x27:
    case 0x28:
        if (hd_r16(m, beam + BM_Y) < 0xC8) {
            hd_add16(m, beam + BM_Y, 4);
            if (hd_r16(m, fighter + FT_STATE_TIME) >= 0xDF)
                hd_w16(m, fighter + FT_STATE_TIME, 0xC0);
            return;
        }
        hd_w16(m, fighter + FT_STATE_TIME, 0xE0);
        hd_w16(m, fighter + FT_WORK_4, hd_r16(m, beam + BM_SIZE));
        hd_w16(m, fighter + FT_WORK_6, hd_r16(m, beam + BM_X));
        hd_w16(m, fighter + FT_WORK_8, hd_r16(m, beam + BM_Y));
        break;
    case 0x29:
        switch (hd_r16(m, fighter + FT_STATE_TIME)) {
        case 0xE1:
            hd_w8(m, beam, 5);
            hd_w16(m, beam + BM_SIZE, hd_r16(m, fighter + FT_WORK_4));
            hd_w16(m, beam + BM_X, hd_r16(m, fighter + FT_WORK_6));
            hd_w16(m, beam + BM_Y, hd_r16(m, fighter + FT_WORK_8));
            hd_w16(m, fighter + FT_WORK_2, 0x1C);
            break;
        case 0xE2:
            hd_add16(m, fighter + FT_WORK_2, -1);
            if (!hd_r16(m, fighter + FT_WORK_2)) {
                hd_w16(m, fighter + FT_STATE_TIME, 0xE3);
            } else {
                hd_add8(m, beam + BM_SIZE, 1);
                hd_add8(m, beam + BM_SIZE, 1);
                hd_w16(m, fighter + FT_STATE_TIME, 0xE1);
            }
            break;
        case 0xE8:
            hd_w16(m, I_BEAM_1, 0);
            hd_w16(m, I_BEAM_2, 0);
            hd_w16(m, fighter + FT_STATE_TIME, 0xE9);
            break;
        case 0xEA:
            screen_beam_start(m, fighter);
            break;
        case 0xEC:
            if (screen_beam_grow(m, fighter)) {
                hd_w16(m, G_FIGHT_STEP, 0x24);
                hd_w16(m, fighter + FT_WORK_2, 0x78);
                hd_w16(m, fighter + FT_STATE_TIME, 0xED);
            } else {
                hd_w16(m, fighter + FT_STATE_TIME, 0xEB);
            }
            break;
        case 0xEE:
            hd_add16(m, fighter + FT_WORK_2, -1);
            if (!hd_r16(m, fighter + FT_WORK_2)) {
                hd_w16(m, fighter + FT_STATE_TIME, 0x100);
                hd_w16(m, I_BEAM_1, 0);
                hd_w16(m, I_BEAM_2, 0);
                hd_w8(m, G_FIGHT_STEP, 0x22);
            } else {
                screen_sparks(m, fighter);
                hd_w16(m, fighter + FT_STATE_TIME, 0xED);
                hd_w16(m, fighter + FT_STATE_TIME, 0xED);
            }
            break;
        }
        break;
    case 0x2A:
        if (hd_r16(m, fighter + FT_STATE_TIME) == 0x108) {
            hd_w16(m, fighter + FT_SPEED_Y, 0x400);
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0x96, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x500,
                    .stun = 6 });
        }
        break;
    case 0x2B:
        hd_w16(m, fighter + FT_STATE_TIME, 0x109);
        if (fighter_landed(m, fighter)) {
            fighter_stop(m, fighter);
            hd_w16(m, fighter + FT_STATE_TIME, 0x110);
        }
        break;
    case 0x2C:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:A02C — S-CPU. État $B1 (bas, bas-arrière, arrière, A, en l'air (5 de ki)). S'arrête en l'air, lance sa technique, puis
 * retombe à partir de la trame $30. */
void vegeta_state_b1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        fighter_stop(m, fighter);
        break;
    case 2:
        fighter_technique_graphics(m, fighter);
        break;
    case 0x30:
        hd_w16(m, fighter + FT_SPEED_Y, 0x200);
        break;
    case 0x32:
        hd_w8(m, fighter + FT_STATE_TIME, 0x31);
        if (fighter_landed(m, fighter)) {
            fighter_stop(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x38);
        }
        break;
    }
}

/* $20:A076 — S-CPU. État $C0 (Y en vol). Avance de 4 pixels par trame entre les trames 9 et $31. */
void vegeta_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 9:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x400 : 0x400);
        break;
    case 0x31:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $20:A0A9 — S-CPU. État $C1 (B en vol). Avance de 4,25 pixels par trame à partir de la trame $0A. */
void vegeta_state_c1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
        hd_w16(m, fighter + FT_SPEED_X, 0);
    } else if (time == 0x0A) {
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x440 : 0x440);
    }
}

/* $20:A0D6 — S-CPU. État $C2 (haut + Y en vol). Monte de 4 pixels par trame entre les trames 8 et $20. */
void vegeta_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x20:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $20:A12A — S-CPU. État $C4 (X en vol). Avance de 2 pixels par trame entre les trames $0C et $14. */
void vegeta_state_c4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x200 : 0x200);
        break;
    case 0x14:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $20:A15D — S-CPU. État $C8 (bas, bas-avant, avant, X, en vol). Avance en montant entre les trames $12 et $22. */
void vegeta_state_c8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x12:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x200 : 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x22:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:A190 — S-CPU. État $C9 (avant, arrière, avant, X, en vol). Avance de 2 pixels par trame entre les trames $0A et $1C. */
void vegeta_state_c9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x200 : 0x200);
        break;
    case 0x1C:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $20:A1C3 — S-CPU. État $CB (avant, bas, bas-avant, B, en vol). Avance en montant entre les trames $10 et $20. */
void vegeta_state_cb(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
    case 0x20:
        fighter_stop(m, fighter);
        break;
    case 0x10:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x200 : 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x300);
        break;
    }
}

/* $20:A200 — S-CPU. État $CC (bas-arrière, haut-avant, Y, en vol). Élan en diagonale vers le haut, arrêt à la trame $12,
 * plongeon à la trame $13, puis repli à la trame $2C. */
void vegeta_state_cc(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 2: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 1) {
            hd_w16(m, fighter + FT_SPEED_X, 0);
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
            return;
        }
        if (time == 4) {
            if (!hd_r8(m, fighter + FT_FACING)) {
                hd_w16(m, fighter + FT_WORK_0, 0x400);
                hd_w16(m, fighter + FT_WORK_4, 0xFE00);
                hd_w16(m, fighter + FT_SPEED_X, 0x300);
            } else {
                hd_w16(m, fighter + FT_WORK_0, 0xFC00);
                hd_w16(m, fighter + FT_WORK_4, 0x200);
                hd_w16(m, fighter + FT_SPEED_X, -0x300);
            }
            hd_w16(m, fighter + FT_SPEED_Y, -0x300);
            hd_w16(m, fighter + FT_WORK_2, 0x200);
            hd_w16(m, fighter + FT_WORK_6, 0xFE80);
            return;
        }
        if (time != 0x12)
            return;
        break;
    }
    case 3: {
        uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
        if (time2 == 0x13 || time2 != 0x16) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_2));
            return;
        }
        break;
    }
    case 4:
    case 5: {
        uint8_t time3 = hd_r8(m, fighter + FT_STATE_TIME);
        if (!time3) {
            state_rest(m, fighter);
            fighter_stop(m, fighter);
        } else if (time3 == 0x2C) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_4));
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_6));
        }
        return;
    }
    }
    hd_set8(m, fighter + FT_FLAGS_28, 8);
    fighter_stop(m, fighter);
}

/* $20:A2BE — S-CPU. État $CD (arrière, bas-arrière, bas, bas-avant, avant, Y, en vol). Version en vol de l'état $A7 ;
 * l'attaque qui suit est $CE. */
void vegeta_state_cd(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 2) {
        fighter_technique_graphics(m, fighter);
    } else if (time >= 0x0C) {
        if (time == 0x18) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x400 : 0x400);
        } else if (time == 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, 0);
        } else {
            uint16_t value = hd_r16(m, PLAYER_1 + FT_SCREEN_X + 1u);
            uint16_t value2 = hd_r16(m, PLAYER_2 + FT_SCREEN_X + 1u);
            if (hd_distance(value, value2) < 0x30) {
                fighter_set_state(m, fighter, 0xCE);
                fighter_stop(m, fighter);
            }
        }
    }
}

/* $20:A31F — S-CPU. État $D2 (bas, bas-arrière, arrière, Y, en vol). Charge les tuiles de la technique ; le reste vient de
 * l'animation. */
void vegeta_state_d2(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 2)
        fighter_technique_graphics(m, fighter);
}

/* $20:A353 — S-CPU. États $D6, $D7 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile,
 * créé par l'animation ; l'état devient $D7 si l'adversaire est plus bas, pour viser vers le bas. */
void vegeta_state_d6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_w8(m, fighter + FT_WORK_0, 0);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD7);
    } else if (time == 2) {
        fighter_technique_graphics(m, fighter);
    } else if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        state_rest(m, fighter);
    }
}
