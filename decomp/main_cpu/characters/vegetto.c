/* États propres à Vegetto. Dans les manipulations, le personnage regarde à droite. */
#include "characters.h"
#include "commands.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "movement.h"
#include "objects.h"
#include "reactions.h"
#include "sound.h"
#include "states.h"
#include "techniques.h"
#include "walk.h"

/* --- Outils */

/* $20:D547 — S-CPU. Place l'adversaire tenu pendant la chute, comme fighter_hold_opponent mais sans regarder son état, à partir de
 * la phase $36 : table $20:D5A8. */
static void grapple_hold(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t place = (0x200000u | hd_r16(m, 0x20D5A8 + hd_r8(m, other) * 2u)) + (uint8_t)(hd_r8(m,
        fighter + FT_PHASE) - 0x36) * 4u;
    int ahead = hd_r16(m, place);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + (hd_r8(m, fighter + FT_FACING) & 0x40 ? -ahead : ahead));
    hd_w16(m, other + FT_Y_INT, hd_r16(m, fighter + FT_Y_INT) + hd_r16(m, place + 2));
}

/* $20:D7B8 — S-CPU. Un éclat 8 pixels derrière le combattant, 32 pixels plus haut à chaque fois. L'original ne vérifie pas qu'une
 * place est libre. */
static void grapple_flash(hd_machine *m, uint16_t fighter)
{
    uint16_t object = object_free_slot_or_end(m, fighter);
    int behind = hd_r8(m, fighter + FT_FACING) & 0x40 ? 8 : -8;
    object_spawn_over(m, object, 0x00CA, (uint16_t)(hd_r16(m, fighter + FT_X_INT) + behind), hd_r16(m,
        fighter + FT_Y_INT) - hd_r16(m, fighter + FT_WORK_1));
    hd_w8(m, object + OB_SPEED_Y, 0);
    hd_add16(m, fighter + FT_WORK_1, 0x20);
    fighter_sound(m, fighter, 9);
}

/* --- États */

/* $20:C637 — S-CPU. États $0A, $0B, $69, $6A, $6B, $6C, $6D, $6E, $6F, $70. Repos animé : l'étape 1 boucle sur la trame 6 ;
 * quand le combattant se met à marcher, l'animation saute à sa fin. */
void vegetto_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 2) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE)) {
                if (hd_r8(m, fighter + FT_PHASE))
                    hd_w8(m, fighter + FT_STATE_TIME, 6);
            } else {
                fighter_set_state(m, fighter, state);
                hd_w8(m, fighter + FT_PHASE, 2);
                hd_w8(m, fighter + FT_PHASE + 1u, 2);
                hd_w8(m, fighter + FT_STATE_TIME, 7);
            }
        }
    }
}

/* $20:C687 — S-CPU. État $0C. Recharge du ki tant que Y et B sont tenus : l'étape $0C reboucle à la trame $0C. Relâcher
 * laisse finir l'animation, puis le repos revient. */
void vegetto_state_0c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1)
        hd_w8(m, fighter + FT_WORK_0, 0);
    else if (time == 2)
        fighter_charge_palette(m, fighter);
    if (!hd_r8(m, fighter + FT_WORK_0) && (hd_r16(m, fighter + FT_HELD_RAW) & 0xC000) == 0xC000) {
        uint8_t value = hd_r8(m, fighter + FT_PHASE + 1u);
        if (value != hd_r8(m, fighter + FT_PHASE) && value == 0x0C)
            hd_w16(m, fighter + FT_STATE_TIME, 0x0C);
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

/* $20:C6E0 — S-CPU. État $95 (bas + B). Glissade basse : 4 pixels par trame à la trame 9, ralentie d'un demi-pixel par trame
 * à partir de la trame $1C. */
void vegetto_state_95(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 1: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time >= 0x1C) {
            if (!(hd_r8(m, fighter + FT_FACING) & 0x40))
                hd_add16(m, fighter + FT_SPEED_X, -0x80);
            else
                hd_add16(m, fighter + FT_SPEED_X, 0x80);
        } else if (time == 9) {
            fighter_forward(m, fighter, 0x400);
        }
        break;
    }
    case 2: {
        uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
        if (!time2)
            state_rest_crouched(m, fighter);
        else if (time2 == 0x25)
            fighter_stop_speed(m, fighter);
        break;
    }
    }
}

/* $20:C758 — S-CPU. État $AA ((R) + B, au sol). Avance d'un pixel par trame derrière l'adversaire dans l'ordre du dessin,
 * puis bondit vers lui à la trame $22. */
void vegetto_state_aa(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_forward(m, fighter, 0x100);
        fighter_draw_behind(m, fighter);
        break;
    case 5:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x22)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 6:
    case 7:
    case 8:
    case 0x0A:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    case 9:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:C806 — S-CPU. État $A7 (bas, bas-avant, avant, Y, au sol). Charge à 3,5 pixels par trame entre les trames $0C et $22,
 * avec de la poussière ; un coup porté enchaîne avec l'état $B3. */
void vegetto_state_a7(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x380);
        break;
    case 0x22:
        fighter_stop_speed(m, fighter);
        break;
    default:
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, 0xB3);
            fighter_attack_start(m, fighter);
            fighter_stop_speed(m, fighter);
        }
        break;
    }
    if (hd_r8(m, fighter + FT_SPEED_X + 1u) && (hd_r8(m, fighter + FT_STATE_TIME) & 3) == 2)
        object_dust(m, fighter);
}

/* $20:C85C — S-CPU. État $CF (bas, bas-avant, avant, Y, en vol). Version en vol de la charge $A7 ; la suite est l'état $D6. */
void vegetto_state_cf(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x380);
        break;
    case 0x22:
        fighter_stop_speed(m, fighter);
        break;
    default:
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, 0xD6);
            fighter_attack_start(m, fighter);
            fighter_stop_speed(m, fighter);
        }
        break;
    }
}

/* $20:C8A2 — S-CPU. État $A4 (bas-arrière, haut-avant, B, au sol). Monte en avant à la trame 8 et frappe de nouveau aux
 * trames $14, $20 et $2C, puis retombe à partir de la trame $38. La retenue laissée par state_land décide du demi-tour,
 * comme pour Goku. */
void vegetto_state_a4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 8) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x180);
        hd_w16(m, fighter + FT_SPEED_Y, -0x250);
    } else {
        if (time != 0x14 && time != 0x20 && time != 0x2C) {
            if (time == 0x38) {
                hd_clear8(m, fighter + FT_FLAGS_28, 8);
                hd_w8(m, fighter + FT_SPEED_X, 0);
                hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
            } else if (time >= 0x38) {
                if (fighter_landed(m, fighter)) {
                    state_land(m, fighter);
                    if (fighter_turn_check(m, fighter, false))
                        fighter_turn_around(m, fighter);
                }
            }
            return;
        }
        fighter_attack_start(m, fighter);
    }
}

/* $20:C909 — S-CPU. État $CC (bas-arrière, haut-avant, B, en vol). Version en vol de l'état $A4, avec deux frappes de plus
 * aux trames $28 et $30. */
void vegetto_state_cc(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 8) {
        fighter_forward(m, fighter, 0x155);
        hd_w16(m, fighter + FT_SPEED_Y, -0x155);
    } else {
        if (time != 0x14 && time != 0x20 && time != 0x2C && time != 0x28 && time != 0x30) {
            if (time == 0x3E)
                fighter_stop_speed(m, fighter);
            return;
        }
        fighter_attack_start(m, fighter);
    }
}

/* $20:C95A — S-CPU. État $93 (B de loin). Avance de 2 pixels par trame entre les trames $0C et $16. */
void vegetto_state_93(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x16:
        fighter_stop_speed(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x200);
        break;
    }
}

/* $20:C98A — S-CPU. État $A5 (avant, bas-avant, bas, bas-arrière, arrière, B, au sol). Tentative de saisie : un coup porté
 * avant la trame $12 saisit l'adversaire (état $A6) s'il n'est pas en garde. L'état $CD partage ce code avec l'état $CE pour
 * suite. */
void vegetto_state_a5(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    hd_w8(m, fighter + FT_WORK_0, 0xA6);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time < 0x12 && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80) && hd_r8(m, other + FT_STATE) != 0x10 &&
        hd_r8(m, other + FT_STATE) != 0x0F && hd_r8(m, other + FT_STATE) != 0x0E && hd_r8(m, other + FT_STATE) != 0x0D &&
            hd_r8(m, other + FT_STATE) != 0x72 && hd_r8(m, other + FT_STATE) != 0x73) {
        fighter_ignore_hit(m, fighter);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        fighter_stop(m, other);
        fighter_stop(m, fighter);
        fighter_set_state(m, fighter, hd_r8(m, fighter + FT_WORK_0));
    }
}

/* $20:C98E — S-CPU. État $CD (avant, bas-avant, bas, bas-arrière, arrière, B, en vol). Entrée en vol de la tentative $A5 :
 * la suite est l'état $CE. */
void vegetto_state_cd(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    hd_w8(m, fighter + FT_WORK_0, 0xCE);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time < 0x12 && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80) && hd_r8(m, other + FT_STATE) != 0x10 &&
        hd_r8(m, other + FT_STATE) != 0x0F && hd_r8(m, other + FT_STATE) != 0x0E && hd_r8(m, other + FT_STATE) != 0x0D &&
            hd_r8(m, other + FT_STATE) != 0x72 && hd_r8(m, other + FT_STATE) != 0x73) {
        fighter_ignore_hit(m, fighter);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        fighter_stop(m, other);
        fighter_stop(m, fighter);
        fighter_set_state(m, fighter, hd_r8(m, fighter + FT_WORK_0));
    }
}

/* $20:C9EA — S-CPU. État $A6. Suite de l'état $A5 : l'adversaire est tenu pendant l'animation, puis projeté avec 42 de
 * dégât. L'original efface un mot de trop en posant l'adversaire. */
void vegetto_state_a6(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, 0xA2);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x2A, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 5 });
    } else {
        if (time == 1) {
            hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
            fighter_beam_end(m, other);
            fighter_palette_restore(m, other);
            fighter_set_state(m, other, 0x30);
            fighter_stop(m, other);
            fighter_ignore_hit(m, fighter);
            fighter_stop(m, fighter);
            hd_w16(m, other + FT_SPEED_X, 0);
            hd_w16(m, other + FT_SPEED_Y, 0);
            fighter_pose_opponent(m, fighter, hd_r16(m, other + FT_SCREEN_Y + 1u) >= 0xC8 ? 0x20CAF9 : 0x20CB0D);
        }
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x20CAA2);
    }
}

/* $20:CB53 — S-CPU. État $CE. Version en vol de l'état $A6. */
void vegetto_state_ce(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, 0xD7);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x2A, .state = 0x75, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = 0, .stun = 5 });
    } else {
        if (time == 1) {
            hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
            fighter_beam_end(m, other);
            fighter_palette_restore(m, other);
            fighter_set_state(m, other, 0x30);
            fighter_stop(m, other);
            fighter_ignore_hit(m, fighter);
            fighter_stop(m, fighter);
        }
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x20CBD5);
    }
}

/* $20:CC0D — S-CPU. État $A8 (avant, bas, B, en l'air). Plonge en diagonale à la trame $10 ; un coup porté enchaîne avec
 * l'état $A9. */
void vegetto_state_a8(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 0x10) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x500);
        hd_w16(m, fighter + FT_SPEED_Y, 0x500);
    } else if (time >= 0x10) {
        if (!fighter_landed(m, fighter)) {
            if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                fighter_set_state(m, fighter, 0xA9);
                fighter_stop_speed(m, fighter);
                fighter_attack_start(m, fighter);
            }
        } else {
            state_land(m, fighter);
        }
    }
}

/* $20:CC68 — S-CPU. État $A9. Suite de l'état $A8 : repart en arrière en ralentissant, s'arrête à la trame $10, puis plonge
 * une seconde fois, plus vite, à la trame $14. */
void vegetto_state_a9(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, -0x500);
        hd_w16(m, fighter + FT_SPEED_Y, -0x500);
    } else if (time == 0x10) {
        fighter_stop_speed(m, fighter);
    } else if (time < 0x10) {
        hd_add16(m, fighter + FT_SPEED_Y, 0x60);
        if (!(hd_r8(m, fighter + FT_FACING) & 0x40))
            hd_add16(m, fighter + FT_SPEED_X, 0x60);
        else
            hd_add16(m, fighter + FT_SPEED_X, -0x60);
    } else if (time == 0x14) {
        fighter_forward(m, fighter, 0x680);
        hd_w16(m, fighter + FT_SPEED_Y, 0x680);
    } else {
        if (time >= 0x14 && fighter_landed(m, fighter))
            state_land(m, fighter);
    }
}

/* $20:CCFC — S-CPU. État $D0 (avant, bas, B, en vol). Version en vol de l'état $A8 ; la suite est l'état $D1. */
void vegetto_state_d0(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 0x10) {
        fighter_forward(m, fighter, 0x500);
        hd_w16(m, fighter + FT_SPEED_Y, 0x500);
    } else if (time >= 0x10) {
        if (!fighter_landed_in_flight(m, fighter)) {
            if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                fighter_set_state(m, fighter, 0xD1);
                fighter_stop_speed(m, fighter);
                fighter_attack_start(m, fighter);
            }
        } else {
            state_rest(m, fighter);
        }
    }
}

/* $20:CD51 — S-CPU. État $D1. Version en vol de l'état $A9 : le second plongeon part à la trame $18. */
void vegetto_state_d1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time) {
        if (time == 1) {
            fighter_forward(m, fighter, -0x500);
            hd_w16(m, fighter + FT_SPEED_Y, -0x500);
            return;
        }
        if (time == 0x10) {
            fighter_stop_speed(m, fighter);
            return;
        }
        if (time < 0x10) {
            hd_add16(m, fighter + FT_SPEED_Y, 0x40);
            if (!(hd_r8(m, fighter + FT_FACING) & 0x40))
                hd_add16(m, fighter + FT_SPEED_X, 0x40);
            else
                hd_add16(m, fighter + FT_SPEED_X, -0x40);
            return;
        }
        if (time == 0x18) {
            fighter_forward(m, fighter, 0x500);
            hd_w16(m, fighter + FT_SPEED_Y, 0x500);
            return;
        }
        if (time >= 0x18 && fighter_landed_in_flight(m, fighter)) {
        } else {
            return;
        }
    }
    state_rest(m, fighter);
}

/* $20:CDE1 — S-CPU. État $C1 (B en vol). Avance de 4 pixels par trame entre les trames $0A et $2E. */
void vegetto_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x2E:
        fighter_stop_speed(m, fighter);
        break;
    }
}

/* $20:CE45 — S-CPU. État $C2 (haut + Y en vol). Monte de 4 pixels par trame entre les trames $0A et $2A. */
void vegetto_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x2A:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:CE6A — S-CPU. État $C3 (bas + B en vol). Descend en diagonale entre les trames $0A et $20. */
void vegetto_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        break;
    case 0x20:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:CEA1 — S-CPU. État $CB (avant + B, en vol). Avance de 2 pixels par trame entre les trames 4 et $18. */
void vegetto_state_cb(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 4:
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x18:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:CED3 — S-CPU. État $9D (avant + X, au sol). Saisie : l'adversaire est lancé en l'air à la trame $1D, puis frappé à la
 * trame $3D avec 34 de dégât ; un éclat (objet $17CA) est créé sur lui, sans vérifier qu'un emplacement est libre. */
void vegetto_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 1) {
            hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
            fighter_palette_restore(m, other);
            hd_clear8(m, other + FT_FLAGS_25, 8);
            fighter_ignore_hit(m, fighter);
            fighter_beam_end(m, other);
            fighter_set_state(m, other, 0x30);
            fighter_stop(m, other);
            fighter_stop(m, fighter);
        } else if (time == 0x1D) {
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x180, .speed_y = -0x800,
                    .stun = 0 });
            return;
        } else if (time >= 0x1D) {
            if (time == 0x3D) {
                fighter_sound(m, other, 0x30);
                fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                    .damage = 0x22, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x600,
                        .speed_y = -0x100, .stun = 4 });
                uint16_t other_x = hd_r16(m, other + FT_X_INT);
                uint16_t other_y = hd_r16(m, other + FT_Y_INT);
                uint16_t object = object_free_slot_or_end(m, fighter);
                object_spawn_over(m, object, 0x17CA, (hd_r8(m, fighter + FT_FACING) & 0x40) ? other_x - 0x10
                    : other_x + 0x10, other_y - 0x1C);
                hd_w8(m, object + OB_SPEED_Y, 0);
            }
            return;
        }
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x20D00A);
    }
}

/* $20:D0BE — S-CPU. État $AF (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki)). Lance un projectile, créé
 * par l'animation ; à la trame 7, l'objet $04 de la famille 2 est renversé (bit 7 de ses drapeaux). */
void vegetto_state_af(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x52, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    case 7: {
        uint16_t object = object_of_kind_or_end(m, fighter, 0x204);
        hd_set8(m, object + OB_FLAGS, 0x80);
        break;
    }
    }
}

/* $20:D11A — S-CPU. État $D4 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Comme l'état $AF, en vol ;
 * l'état devient $D5 si l'adversaire est plus bas, pour viser vers le bas. */
void vegetto_state_d4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD5);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x52, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    case 7: {
        uint16_t object = object_of_kind_or_end(m, fighter, 0x204);
        hd_set8(m, object + OB_FLAGS, 0x80);
        break;
    }
    }
}

/* $20:D172 — S-CPU. État $D5. Version de l'état $D4 vers le bas : l'objet $04 de la famille 4 est renversé à la trame $12. */
void vegetto_state_d5(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x52, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    case 0x12: {
        uint16_t object = object_of_kind_or_end(m, fighter, 0x404);
        hd_set8(m, object + OB_FLAGS, 0x80);
        break;
    }
    }
}

/* $20:D202 — S-CPU. État $B0 (bas, bas-arrière, arrière, bas-arrière, bas, bas-avant, avant, Y, au sol). Charge en
 * clignotant entre les trames $18 et $34. Si le combattant touche l'adversaire (contact, ou coup porté hors garde), il le
 * saisit et l'état $B1 commence ; sinon l'état $B2 suit. */
void vegetto_state_b0(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, 0xB2);
        fighter_palette_restore(m, fighter);
    } else {
        if (time != 1) {
            if (time == 0x18)
                fighter_charge_palette(m, fighter);
            else if (time == 0x34)
                fighter_palette_restore(m, fighter);
            if (!hd_r8(m, fighter + FT_WORK_0) && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                hd_add8(m, fighter + FT_WORK_0, 1);
                uint8_t other_state = hd_r8(m, other + FT_STATE);
                if (other_state == 0x10 || other_state == 0x0F || other_state == 0x0E) {
                    if (!(hd_r8(m, fighter + FT_FLAGS_28) & 0x10))
                        return;
                } else if (other_state == 0x0D && !(hd_r8(m, fighter + FT_FLAGS_28) & 0x10)) {
                    return;
                }
            } else if (!(hd_r8(m, fighter + FT_FLAGS_28) & 0x10)) {
                return;
            }
            fighter_stop(m, fighter);
            uint8_t value = hd_r8(m, other + FT_IMAGE);
            fighter_beam_end(m, other);
            fighter_set_state(m, other, 0x30);
            hd_w8(m, other + FT_IMAGE, value);
            fighter_stop(m, other);
            fighter_set_state(m, fighter, 0xB1);
            fighter_stop(m, fighter);
        }
        hd_w8(m, fighter + FT_WORK_0, 0);
    }
}

/* $20:D28E — S-CPU. État $B1. Suite de l'état $B0 : l'adversaire est tenu, frappé, lancé, puis achevé par des objets créés
 * sans vérifier qu'un emplacement est libre. L'original y écrit aussi $0040 à la place de l'abscisse de l'adversaire si la
 * palette de celui-ci vient d'être remise à la trame $75. */
void vegetto_state_b1(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    bool restored = hd_r8(m, other + FT_FLAGS_26) & 0x80;
    uint32_t beam = beam_of(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    switch (hd_r8(m, fighter + FT_WORK_0)) {
    case 0:
        if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x30) {
            hd_set8(m, fighter + FT_FLAGS_27, 1);
            fighter_palette_restore(m, fighter);
            hd_w8(m, fighter + FT_CONTACTS, 0xF0);
            hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
            hd_w8(m, other + FT_STATE, 0x30);
            fighter_stop(m, other);
            fighter_draw_behind(m, other);
            fighter_hold_opponent(m, fighter, 0x20D357);
            hd_w8(m, other + FT_STATE, 0x51);
            fighter_palette_restore(m, other);
            fighter_stop(m, fighter);
            if (hd_r8(m, fighter + FT_STATE_TIME) == 0x54)
                hd_add8(m, fighter + FT_WORK_0, 1);
        } else {
            fighter_set_state(m, other, 0x30);
            fighter_stop(m, other);
            fighter_charge_palette(m, fighter);
        }
        return;
    case 1:
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0, .state = 0x50, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0, .speed_y = -0x1100, .stun = 0 });
        hd_add8(m, fighter + FT_WORK_0, 1);
        fighter_sound(m, other, 0x30);
        return;
    case 2:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x75)
            hd_w16(m, restored ? 0x40 : other + FT_X_INT, hd_r16(m, fighter + FT_X_INT)); /* 0x20 octets de palette, puis +$20 */
        if (hd_r8(m, beam)) {
            hd_add16(m, beam + BM_X, -4);
            hd_add16(m, beam + BM_X2, 3);
            hd_set8(m, other + FT_FLAGS_28, 8);
            fighter_stop(m, other);
            hd_w8(m, other + FT_SPEED_Y + 1u, -4);
            hd_w8(m, I_FREEZE, 0x8A);
            hd_w8(m, fighter + FT_WORK_1, 0x78);
            hd_w8(m, fighter + FT_WORK_2, 0);
            hd_w8(m, fighter + FT_WORK_7, 0);
            hd_w8(m, fighter + FT_WORK_8, 0);
            hd_w8(m, fighter + FT_WORK_3, 8);
            hd_add8(m, fighter + FT_WORK_0, 1);
            grapple_flash(m, fighter);
            hd_w8(m, G_FIGHT_STEP, 0x24);
            fighter_sound(m, other, 0x30);
        }
        return;
    case 3:
        if (!hd_r8(m, I_FREEZE)) {
            uint8_t work = (uint8_t)(hd_r8(m, fighter + FT_WORK_3) - 1);
            hd_w8(m, fighter + FT_WORK_3, work);
            if (!work) {
                hd_w8(m, I_FREEZE, 0x82);
                hd_w8(m, G_FIGHT_STEP, 0x24);
                grapple_flash(m, fighter);
                hd_w8(m, fighter + FT_WORK_3, 8);
            } else if (work == 3) {
                hd_w8(m, G_FIGHT_STEP, 0x21);
                hd_w8(m, G_FIGHT_STEP, 0x22);
            }
            uint16_t top = (uint16_t)(hd_r16(m, beam + BM_Y) - 2);
            hd_w16(m, beam + BM_Y, top);
            hd_w16(m, beam + BM_Y2, top);
            hd_add16(m, beam + BM_SIZE, 2);
            if (hd_r8(m, fighter + FT_STATE_TIME) >= 0xF8)
                hd_add8(m, fighter + FT_WORK_0, 1);
        }
        return;
    case 4:
        hd_add8(m, fighter + FT_WORK_0, 1);
        hd_w8(m, G_FIGHT_STEP, 0x24);
        return;
    case 5:
        if (hd_r16(m, fighter + FT_STATE_TIME) == 0x10D)
            hd_add8(m, fighter + FT_WORK_0, 1);
        return;
    case 6:
        hd_w8(m, G_FIGHT_STEP, 0x21);
        hd_w8(m, I_BEAM_1, 0);
        hd_w8(m, I_BEAM_2, 0);
        hd_w8(m, G_FIGHT_STEP, 0x22);
        hd_add8(m, fighter + FT_WORK_0, 1);
        return;
    case 7:
        if (hd_r16(m, fighter + FT_STATE_TIME) == 0x127) {
            hd_w16(m, fighter + FT_SPEED_Y, -0xF00);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        return;
    case 8:
        if (hd_r16(m, fighter + FT_Y_INT) < 8) {
            hd_set8(m, fighter + FT_FLAGS_28, 8);
            hd_w8(m, fighter + FT_Y, 0);
            hd_w16(m, fighter + FT_Y_INT, 0);
            hd_w16(m, fighter + FT_SPEED_X, 0);
            hd_w16(m, fighter + FT_SPEED_Y, 0);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        return;
    case 9: {
        if (hd_r16(m, fighter + FT_STATE_TIME) == 0x14F)
            hd_add8(m, fighter + FT_WORK_0, 1);
        uint16_t speed_y = hd_r16(m, fighter + FT_SPEED_Y);
        uint16_t speed_y2 = (uint16_t)(speed_y + 0x80);
        if (speed_y2 < 0x600)
            hd_w16(m, fighter + FT_SPEED_Y, speed_y2);
        if (!(hd_r8(m, fighter + FT_FACING) & 0x40))
            hd_add16(m, fighter + FT_SPEED_X, 0x20);
        else
            hd_add16(m, fighter + FT_SPEED_X, -0x20);
        grapple_hold(m, fighter);
        return;
    }
    case 0x0A:
        if (hd_r16(m, fighter + FT_STATE_TIME) == 0x155) {
            hd_clear8(m, other + FT_FLAGS_28, 8);
            fighter_forward(m, other, -0x800);
            hd_w16(m, other + FT_SPEED_Y, 0x1000);
            fighter_forward(m, fighter, -0x100);
            hd_w16(m, fighter + FT_SPEED_Y, -0x400);
            hd_add8(m, fighter + FT_WORK_0, 1);
        } else {
            grapple_hold(m, fighter);
        }
        return;
    case 0x0B:
        if (fighter_landed(m, other)) {
            uint16_t other_x = hd_r16(m, other + FT_X_INT);
            uint16_t other_y = hd_r16(m, other + FT_Y_INT);
            fighter_stop_speed(m, other);
            hd_w16(m, beam, 5);
            hd_w16(m, beam + BM_X, other_x);
            hd_w16(m, beam + BM_Y, other_y);
            hd_w16(m, beam + BM_SIZE, 1);
            fighter_sound(m, fighter, 0x2F);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 0x0C: {
        uint16_t size = (uint16_t)(hd_r16(m, beam + BM_SIZE) + 4);
        hd_w16(m, beam + BM_SIZE, size);
        if (size >= 0x70)
            hd_add16(m, fighter + FT_WORK_0, 1);
        break;
    }
    case 0x0D: {
        uint16_t size2 = (uint16_t)(hd_r16(m, beam + BM_SIZE) - 8);
        hd_w16(m, beam + BM_SIZE, size2);
        if (size2 == 1) {
            hd_w16(m, beam, 0);
            hd_w16(m, beam + BM_SIZE, 1);
            hd_add16(m, fighter + FT_WORK_0, 1);
        }
        break;
    }
    case 0x0E: {
        hd_w8(m, beam, 4);
        uint16_t left = (uint16_t)(hd_r16(m, beam + BM_X) - 0x20);
        hd_w16(m, fighter + FT_WORK_7, left);
        hd_w16(m, beam + BM_X, (int16_t)(left) >= 0 ? left : 0);
        hd_w16(m, beam + BM_X2, hd_r16(m, beam + BM_X) + 0x40);
        fighter_sound(m, fighter, 0x2C);
        hd_add8(m, fighter + FT_WORK_0, 1);
        break;
    }
    case 0x0F:
        fighter_turn_around(m, other);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x7F, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x200, .speed_y = -0xB00,
                .stun = 0x0A });
        hd_add8(m, fighter + FT_WORK_0, 1);
        break;
    case 0x10: {
        uint16_t top2 = (uint16_t)(hd_r16(m, beam + BM_Y) - 0x0C);
        hd_w16(m, beam + BM_Y, top2);
        hd_w16(m, beam + BM_Y2, top2);
        uint16_t size3 = (uint16_t)(hd_r16(m, beam + BM_SIZE) + 0x0C);
        hd_w16(m, beam + BM_SIZE, size3);
        if (size3 >= 0xC0)
            hd_add16(m, fighter + FT_WORK_0, 1);
        break;
    }
    case 0x11: {
        uint16_t work2 = (uint16_t)(hd_r16(m, fighter + FT_WORK_7) + 2);
        hd_w16(m, fighter + FT_WORK_7, work2);
        hd_w16(m, beam + BM_X, (int16_t)(work2) >= 0 ? work2 : 0);
        uint16_t right = (uint16_t)(hd_r16(m, beam + BM_X2) - 2);
        hd_w16(m, beam + BM_X2, right);
        if (right < hd_r16(m, beam + BM_X)) {
            hd_w16(m, beam, 0);
            hd_add16(m, fighter + FT_WORK_0, 1);
        }
        break;
    }
    case 0x13:
        return;
    }
    uint16_t speed_y3 = (uint16_t)(hd_r16(m, fighter + FT_SPEED_Y) + 0x20);
    if ((int16_t)(speed_y3 - 0x280) < 0)
        hd_w16(m, fighter + FT_SPEED_Y, speed_y3);
    if (fighter_landed(m, fighter))
        state_land(m, fighter);
}

/* $20:D823 — S-CPU. États $AE, $D3 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Kamehameha, comme $20:8447 ; seul le point de départ du rayon change. */
void vegetto_state_ae(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 1) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, fighter + FT_WORK_1, 0);
            hd_set8(m, fighter + FT_FLAGS_27, 0x20);
        } else if (time == 2) {
            fighter_extra_graphics_load(m, fighter, 0x32, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
            fighter_extra_palette_load(m, fighter, 0x130);
        } else if (time >= 0x2B) {
            if (time >= 0x34 && !hd_r8(m, fighter + FT_WORK_1)) {
                uint8_t work = hd_r8(m, fighter + FT_WORK_0);
                if (!work) {
                    if (object_of_kind(m, fighter, 0x150A))
                        return;
                    hd_w8(m, fighter + FT_STATE_TIME, 0x7C);
                } else if (work == 2) {
                    if (object_of_kind(m, fighter, 0x140A))
                        return;
                    hd_w8(m, fighter + FT_STATE_TIME, 0x80);
                } else {
                    if (object_of_kind(m, fighter, 0x130A))
                        return;
                    hd_w8(m, fighter + FT_STATE_TIME, 0x84);
                }
                hd_add8(m, fighter + FT_WORK_1, 1);
            }
            return;
        }
        beam_place(m, fighter, 0xFFF8);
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
            uint8_t work2 = hd_r8(m, fighter + FT_WORK_0);
            if (work2 == 1) {
                hd_w8(m, fighter + FT_OBJECTS_DONE, 0x18);
                hd_w8(m, fighter + FT_BEAMS_DONE, 0x18);
            } else if (time3 < 0x20 || !work2) {
                return;
            } else {
                hd_w8(m, fighter + FT_OBJECTS_DONE, 0x10);
                hd_w8(m, fighter + FT_BEAMS_DONE, 0x10);
            }
            hd_w8(m, fighter + FT_STATE_TIME, 0x2A);
        }
    }
}

/* $20:D90C — S-CPU. État $3C. Pose de début de combat : palette claire jusqu'à la trame $61, puis souffle toutes les 8
 * trames. */
void vegetto_state_3c(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x61) {
        fighter_palette_restore(m, fighter);
        if (!(hd_r8(m, G_FRAME) & 7))
            fighter_sound(m, fighter, 0x19);
    } else {
        fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0xAE));
    }
}
