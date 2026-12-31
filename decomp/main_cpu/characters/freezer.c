/* États propres à Freezer. Dans les manipulations, le personnage regarde à droite. */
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

/* --- Outils */

/* $10:BC49 — S-CPU. Six palettes du corps à tour de rôle ; le joueur 2 a les siennes si les deux personnages sont les mêmes. */
static void body_palette_cycle(hd_machine *m, uint16_t fighter)
{
    uint16_t value;
    if (hd_r8(m, PLAYER_1 + FT_CHARACTER) == hd_r8(m, PLAYER_2 + FT_CHARACTER))
        value = fighter == PLAYER_1 ? 0 : 6;
    else
        value = 0;
    if (hd_r16(m, fighter + FT_WORK_2) >= 6)
        hd_w16(m, fighter + FT_WORK_2, 0);
    fighter_body_palette_load(m, fighter, hd_r16(m, 0x10BC84u + (uint16_t)((uint16_t)(hd_r16(m,
        fighter + FT_WORK_2) + value) * 2u)));
    hd_add8(m, fighter + FT_WORK_2, 1);
}

/* --- États */

/* $10:ADAD — S-CPU. États $0A, $0B, $69, $6A, $6D, $70. Repos animé : l'étape 3 boucle entre les trames 8 et $12 tant que
 * rien n'est demandé. */
void freezer_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 4) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE) && hd_r8(m, fighter + FT_PHASE) >= 3 &&
                hd_r8(m, fighter + FT_STATE_TIME) >= 0x12)
                hd_w8(m, fighter + FT_STATE_TIME, 8);
        }
    }
}

/* $10:AE35 — S-CPU. États $61, $62, $63, $64, $65, $66, $67, $68. Déplacement en vol : l'animation boucle entre les trames 6
 * et $0D tant que la direction ne change pas. */
void freezer_state_61(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        uint8_t state = hd_r8(m, fighter + FT_STATE);
        fighter_try_walk(m, fighter);
        if (state == hd_r8(m, fighter + FT_STATE) && hd_r8(m, fighter + FT_PHASE) >= 1 &&
            hd_r8(m, fighter + FT_STATE_TIME) >= 0x0D)
            hd_w8(m, fighter + FT_STATE_TIME, 6);
    }
}

/* $10:B057 — S-CPU. États $23, $24, $7A, $7B. Image posée un pixel plus haut. */
void freezer_state_23(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_DRAW_Y, 0xFFFF);
}

/* $10:B06C — S-CPU. État $3C. Pose de début de combat : six palettes se succèdent au fil des étapes, puis la couleur normale
 * revient. */
void freezer_state_3c(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 0x0E:
        fighter_palette_load(m, fighter, 0xF0);
        break;
    case 0x0B:
        fighter_palette_load(m, fighter, 0xF1);
        break;
    case 0x0C:
        fighter_palette_load(m, fighter, 0xF2);
        break;
    case 0x0D:
        fighter_palette_load(m, fighter, 0xF3);
        break;
    case 0x11:
        fighter_palette_load(m, fighter, 0xF4);
        break;
    case 0x12:
        if (!hd_r8(m, fighter + FT_STATE_TIME)) {
            state_rest(m, fighter);
            fighter_palette_restore(m, fighter);
        } else {
            fighter_palette_load(m, fighter, 0xF5);
        }
        break;
    }
}

/* $10:B0EE — S-CPU. État $3E. Vaincu : l'animation reboucle à la trame $3C jusqu'à la fin du fondu. */
void freezer_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 0x3C);
}

/* $10:B0FC — S-CPU. État $82. Vaincu en vol : l'animation reboucle à la trame $28 jusqu'à la fin du fondu. */
void freezer_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 0x28);
}

/* $10:B15A — S-CPU. État $93 (B de loin). Avance de 2 pixels par trame pendant l'étape 4. */
void freezer_state_93(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 2:
    case 3:
    case 5:
    case 6:
    case 7:
        return;
    case 4:
        fighter_forward(m, fighter, 0x200);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME)) {
        fighter_stop_speed(m, fighter);
        state_rest(m, fighter);
    }
}

/* $10:B1B0 — S-CPU. État $95 (bas + B). Glissade basse à 4 pixels par trame à partir de la trame $15 ; elle s'arrête à
 * l'étape 4, dès qu'un coup a porté ou après 16 trames. */
void freezer_state_95(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 2:
    case 3: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 0x15) {
            fighter_forward(m, fighter, 0x400);
        } else if (time < 2) {
            hd_w16(m, fighter + FT_WORK_0, 0);
            hd_w16(m, fighter + FT_SPEED_X, 0);
            hd_w16(m, fighter + FT_SPEED_Y, 0);
        }
        return;
    }
    case 4:
        if (hd_r8(m, fighter + FT_FLAGS_25) & 0x80) {
            hd_add8(m, fighter + FT_WORK_0, 1);
            if (hd_r8(m, fighter + FT_WORK_0) < 0x10)
                return;
        }
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest_crouched(m, fighter);
}

/* $10:B22C — S-CPU. États $9B, $9C, $A9, $C5, $C6, $C7, $CF (A ; bas, bas-arrière, arrière, Y, au sol ; haut + A en vol ; A
 * en vol ; bas + A en vol ; bas, bas-arrière, arrière, Y, en vol). Charge la palette de la technique ; le reste vient de
 * l'animation. */
void freezer_state_9b(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 1)
        fighter_technique_palette(m, fighter);
}

/* $10:B241 — S-CPU. État $9D (avant + X, au sol). Début de la saisie : l'état $9E suit. */
void freezer_state_9d(hd_machine *m, uint16_t fighter)
{
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, fighter_opponent(fighter));
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        fighter_set_state(m, fighter, 0x9E);
}

/* $10:B25B — S-CPU. État $9E. Suite de l'état $9D : l'adversaire est tenu et frappé aux trames $10, $28, $40 et $58, puis
 * projeté avec 40 de dégât à la trame $60. */
void freezer_state_9e(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_27, 1);
        fighter_palette_restore(m, other);
        hd_w16(m, other + FT_SPEED_X, 0);
        hd_w16(m, other + FT_SPEED_Y, 0);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        hd_set8(m, other + FT_CONTACTS, 0x40);
        hd_set8(m, fighter + FT_CONTACTS, 0x40);
    } else if (time == 0x10 || time == 0x28 || time == 0x40 || time == 0x58) {
        fighter_sound(m, other, 0x30);
    } else if (time == 0x60) {
        hd_add8(m, fighter + FT_PHASE, 1);
        fighter_hold_opponent(m, fighter, 0x10B327);
        hd_add8(m, fighter + FT_PHASE, -1);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 4 });
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0x10B327);
}

/* $10:B4A3 — S-CPU. État $9F (bas, bas-avant, avant, X, au sol). Avance de 4 pixels par trame à partir de la trame 4 ;
 * s'arrête dès qu'un coup a porté ou après 4 trames. */
void freezer_state_9f(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 4) {
            fighter_forward(m, fighter, 0x400);
        } else if (time < 2) {
            hd_w16(m, fighter + FT_WORK_0, 0);
            hd_w16(m, fighter + FT_SPEED_X, 0);
            hd_w16(m, fighter + FT_SPEED_Y, 0);
        }
        return;
    }
    case 1:
    case 2:
        if (hd_r8(m, fighter + FT_FLAGS_25) & 0x80) {
            hd_add8(m, fighter + FT_WORK_0, 1);
            if (hd_r8(m, fighter + FT_WORK_0) < 4)
                return;
        }
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $10:B51B — S-CPU. État $A0 (avant, arrière, avant, X, au sol). Avance de 2 pixels par trame à partir de la trame $14 ;
 * s'arrête à l'étape 4, dès qu'un coup a porté ou après 18 trames. */
void freezer_state_a0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 2:
    case 3: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 0x14) {
            fighter_forward(m, fighter, 0x200);
        } else if (time < 2) {
            hd_w16(m, fighter + FT_WORK_0, 0);
            hd_w16(m, fighter + FT_SPEED_X, 0);
            hd_w16(m, fighter + FT_SPEED_Y, 0);
        }
        return;
    }
    case 4:
        if (hd_r8(m, fighter + FT_FLAGS_25) & 0x80) {
            hd_add8(m, fighter + FT_WORK_0, 1);
            if (hd_r8(m, fighter + FT_WORK_0) < 0x12)
                return;
        }
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $10:B599 — S-CPU. État $A1 (bas, bas-arrière, arrière, X, au sol). Saute en avant dès l'étape 0 ; toucher le sol à l'étape
 * 5 mène à la trame $14, puis au repos. */
void freezer_state_a1(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        return;
    case 1:
    case 2:
    case 3:
    case 4:
        return;
    case 5:
        if (!fighter_landed(m, fighter))
            return;
        hd_w8(m, fighter + FT_STATE_TIME, 0x14);
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $10:B61D — S-CPU. État $A4 ((R) + B, au sol). Avance d'un pixel par trame derrière l'adversaire dans l'ordre du dessin,
 * puis bondit vers lui à la trame $20. */
void freezer_state_a4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_forward(m, fighter, 0x100);
        fighter_draw_behind(m, fighter);
        break;
    case 6:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x20)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 7:
    case 8:
    case 9:
    case 0x0A:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $10:B6C5 — S-CPU. États $A5, $CB (avant, bas, bas-avant, Y, au sol ; bas, bas-avant, avant, Y, en vol). Lance une
 * technique : recule d'un pixel par trame à la trame 8, avance à la trame $0C, recule encore à la trame $10, s'arrête à la
 * trame $18. */
void freezer_state_a5(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_technique_palette(m, fighter);
        break;
    case 8:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, 0x100);
            hd_w16(m, fighter + FT_WORK_2, 0x100);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, -0x100);
            hd_w16(m, fighter + FT_WORK_2, 0xFF00);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        break;
    case 0x0C:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        break;
    case 0x10:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_2));
        break;
    case 0x18:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:B733 — S-CPU. État $A6 (bas, bas-arrière, arrière, B, en l'air). Technique en l'air : change la palette, puis reprend
 * le saut avec la vitesse gardée dans +$80 et +$82. */
void freezer_state_a6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        fighter_extra_palette_load(m, fighter, 0x2A);
    } else if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
        fighter_extra_palette_load(m, fighter, 0x29);
        fighter_jump_attack_count(m, fighter);
        state_jump_begin(m, fighter);
    }
}

/* $10:B767 — S-CPU. État $A7 (arrière, bas-arrière, bas, A, au sol (5 de ki)). Technique : la vitesse gardée dans +$80 et
 * +$82 est reprise à la fin. */
void freezer_state_a7(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
        state_rest(m, fighter);
    } else if (time == 1) {
        fighter_technique_palette(m, fighter);
    }
}

/* $10:B788 — S-CPU. État $A8 (avant, bas, bas-avant, A, au sol (5 de ki)). Lance une technique ; le recul du tir fait
 * reculer puis revenir le corps entre les trames $20 et $28. */
void freezer_state_a8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_technique_palette(m, fighter);
        break;
    case 0x20:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, 0x100);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, -0x100);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        break;
    case 0x24:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        break;
    case 0x28:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:B7E4 — S-CPU. État $AA (avant, bas-avant, bas, bas-arrière, arrière, Y, au sol). Saisie : l'adversaire est tenu 25
 * trames, puis projeté avec 40 de dégât à la trame $1A. */
void freezer_state_aa(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_set8(m, fighter + FT_FLAGS_27, 1);
        fighter_palette_restore(m, other);
        hd_w16(m, other + FT_SPEED_X, 0);
        hd_w16(m, other + FT_SPEED_Y, 0);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        hd_set8(m, other + FT_CONTACTS, 0x40);
        break;
    case 0x1A:
        hd_add8(m, fighter + FT_PHASE, 1);
        fighter_hold_opponent(m, fighter, 0x10B89C);
        hd_add8(m, fighter + FT_PHASE, -1);
        fighter_sound(m, other, 0x30);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 6 });
        return;
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0x10B89C);
}

/* $10:B978 — S-CPU. État $AB (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki)). Lance une technique ; le
 * recul du tir fait reculer puis revenir le corps entre les trames $1D et $29. */
void freezer_state_ab(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_technique_palette(m, fighter);
        break;
    case 0x1D:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, 0x100);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, -0x100);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        break;
    case 0x23:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        break;
    case 0x29:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:B9D4 — S-CPU. États $AC, $D2 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Technique au projectile : à la trame $92, l'objet $15 de la famille 6 est lancé à 2 pixels par trame. */
void freezer_state_ac(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 0x92) {
        uint16_t object = object_of_kind(m, fighter, 0x1506);
        if (object)
            hd_w16(m, object + OB_SPEED_X, (hd_r8(m, fighter + FT_FACING) & 0x40) ? -0x200 : 0x200);
    }
}

/* $10:BA2B — S-CPU. État $AD (avant, bas, B, en l'air). Plonge en diagonale à la trame 9 ; un coup porté mène à l'état $AE. */
void freezer_state_ad(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 9) {
            hd_set8(m, fighter + FT_FLAGS_28, 8);
            fighter_forward(m, fighter, 0x480);
            hd_w16(m, fighter + FT_SPEED_Y, 0x480);
        }
        if (!fighter_landed(m, fighter)) {
            if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                fighter_set_state(m, fighter, 0xAE);
                fighter_stop_speed(m, fighter);
            }
        } else {
            state_land(m, fighter);
        }
        break;
    case 2:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $10:BAB2 — S-CPU. État $AE. Suite de l'état $AD : ralentit en remontant, s'arrête à la trame 8, replonge à la trame 9 et
 * frappe à la trame $0C jusqu'au sol. */
void freezer_state_ae(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time && time < 0x14) {
        if (time >= 0x0D) {
            if (!fighter_landed(m, fighter)) {
                hd_w8(m, fighter + FT_STATE_TIME, 0x0D);
            } else {
                fighter_sound(m, fighter, 0x0C);
                fighter_stop(m, fighter);
                hd_w8(m, fighter + FT_STATE_TIME, 0x14);
            }
        } else if (time == 0x0C) {
            fighter_attack_start(m, fighter);
        } else {
            if (time == 1) {
                hd_set8(m, fighter + FT_FLAGS_28, 8);
            } else if (time == 9) {
                fighter_forward(m, fighter, 0x480);
                hd_w16(m, fighter + FT_SPEED_Y, 0x480);
                return;
            } else if (time != 8) {
                if (time < 8) {
                    hd_w16(m, fighter + FT_SPEED_X, (hd_r8(m, fighter + FT_FACING) & 0x40) ? hd_r16(m,
                        fighter + FT_SPEED_X) + 0x80 : hd_r16(m, fighter + FT_SPEED_X) - 0x80);
                    hd_add16(m, fighter + FT_SPEED_Y, -0x80);
                }
                return;
            }
            fighter_stop_speed(m, fighter);
        }
        return;
    }
    if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u)))
        state_rest(m, fighter);
}

/* $10:BB55 — S-CPU. États $AF, $D5 (bas, bas-arrière, arrière, B + Y, au sol). Charge du corps entier à 6 pixels par trame,
 * qui dure 32 trames ou s'arrête au premier coup porté ; le corps change de couleur à chaque trame. */
void freezer_state_af(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
            hd_w16(m, fighter + FT_WORK_0, 0);
            hd_w16(m, fighter + FT_WORK_2, 0);
            hd_w16(m, fighter + FT_SPEED_X, 0);
            hd_w16(m, fighter + FT_SPEED_Y, 0);
        }
        break;
    case 8:
    case 9: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time >= 0x28) {
            if (time >= 0x2E) {
                fighter_forward(m, fighter, 0x200);
                hd_add16(m, fighter + FT_DRAW_Y, -2);
            } else if (time >= 0x29) {
                fighter_forward(m, fighter, -0x200);
                hd_add16(m, fighter + FT_DRAW_Y, 2);
            }
        }
        break;
    }
    case 0x0A:
        fighter_forward(m, fighter, 0x600);
        break;
    case 0x0B:
    case 0x0C:
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_stop_speed(m, fighter);
        } else {
            hd_add8(m, fighter + FT_WORK_0, 1);
            if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x4A) {
                if (hd_r8(m, fighter + FT_WORK_0) >= 0x20)
                    fighter_stop_speed(m, fighter);
                else
                    hd_w8(m, fighter + FT_STATE_TIME, 0x3A);
            }
        }
        break;
    }
    body_palette_cycle(m, fighter);
    if (!hd_r16(m, fighter + FT_STATE_TIME)) {
        state_rest(m, fighter);
        fighter_palette_restore(m, fighter);
    }
}

/* $10:BC9C — S-CPU. État $C0 (Y en vol). Avance de 4 pixels par trame entre les trames 6 et $10. */
void freezer_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 6:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x400 : 0x400);
        break;
    case 0x10:
        fighter_stop(m, fighter);
        break;
    }
}

/* $10:BCCA — S-CPU. État $C1 (B en vol). Avance de 4 pixels par trame entre les trames $0C et $36. */
void freezer_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x36:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:BD05 — S-CPU. État $C2 (haut + Y, en vol). Monte de 3 pixels par trame entre les trames $0C et $2C. */
void freezer_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        hd_w16(m, fighter + FT_SPEED_Y, -0x300);
        break;
    case 0x2C:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:BD35 — S-CPU. État $C3 (bas + B, en vol). Descend de 4 pixels par trame entre les trames $12 et $2A. */
void freezer_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x12:
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        break;
    case 0x2A:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:BD5F — S-CPU. État $C8 (bas, bas-avant, avant, X, en vol). Monte de 4 pixels par trame entre les trames $14 et $18. */
void freezer_state_c8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x14:
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x18:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:BD89 — S-CPU. État $C9 (avant, arrière, avant, X, en vol). Avance de 4 pixels par trame entre les trames $10 et $16. */
void freezer_state_c9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x10:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x16:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:BDC4 — S-CPU. État $CA (bas, bas-arrière, arrière, X, en vol). Avance en montant, puis plonge à l'étape 3. */
void freezer_state_ca(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, -0x200);
            hd_w16(m, fighter + FT_WORK_0, 0xFE00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, 0x200);
            hd_w16(m, fighter + FT_WORK_0, 0x200);
        }
        hd_w16(m, fighter + FT_SPEED_Y, -0x300);
        hd_w16(m, fighter + FT_WORK_2, 0x400);
        return;
    case 1:
    case 2:
    case 4:
        return;
    case 3:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_2));
        return;
    case 5:
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $10:BE43 — S-CPU. État $CC (bas, bas-arrière, arrière, B, en vol). Technique en vol : change la palette, puis reprend la
 * vitesse gardée dans +$80 et +$82. */
void freezer_state_cc(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        fighter_extra_palette_load(m, fighter, 0x2A);
    } else if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
        fighter_extra_palette_load(m, fighter, 0x29);
        state_rest(m, fighter);
    }
}

/* $10:BE73 — S-CPU. État $CD (arrière, bas-arrière, bas, A, en vol (5 de ki)). Technique entretenue : à l'étape 3,
 * l'animation reboucle à la trame $22 et object_shield est rappelé tant que le bit 7 des boutons enfoncés est nul ; un appel
 * sans objet termine la boucle. */
void freezer_state_cd(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
        fighter_technique_palette(m, fighter);
        hd_w8(m, fighter + FT_WORK_0, 1);
    }
    if (hd_r8(m, fighter + FT_PHASE) == 3 && hd_r8(m, fighter + FT_WORK_0)) {
        if (!(hd_r8(m, fighter + FT_NEW_RAW) & 0x80)) {
            hd_w8(m, fighter + FT_STATE_TIME, 0x22);
            if (!object_shield(m, fighter))
                hd_w8(m, fighter + FT_WORK_0, 0);
        } else if (!object_shield(m, fighter)) {
            hd_w8(m, fighter + FT_WORK_0, 0);
        } else {
            hd_w8(m, fighter + FT_WORK_0, 2);
        }
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $10:BEEC — S-CPU. État $CE (avant, bas, bas-avant, A, en vol (5 de ki)). Version en vol de l'état $A8, entre les trames
 * $24 et $2C. */
void freezer_state_ce(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_technique_palette(m, fighter);
        break;
    case 0x24:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, 0x100);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, -0x100);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        break;
    case 0x28:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        break;
    case 0x2C:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:BF48 — S-CPU. États $D0, $D1 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Version en vol de
 * l'état $AB ; l'état devient $D1 si l'adversaire est plus bas, pour viser vers le bas. */
void freezer_state_d0(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    switch (time) {
    case 1:
        fighter_technique_palette(m, fighter);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD1);
        break;
    case 0x1D:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, 0x100);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, -0x100);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        break;
    case 0x23:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        break;
    case 0x29:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    default:
        if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u)))
            state_rest(m, fighter);
        break;
    }
}

/* $10:BFBA — S-CPU. État $D3 (avant, bas, B, en vol). Plonge en diagonale entre les trames 9 et $19 ; un coup porté mène à
 * l'état $D4. */
void freezer_state_d3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 1: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 9) {
            fighter_forward(m, fighter, 0x480);
            hd_w16(m, fighter + FT_SPEED_Y, 0x480);
        }
        if (time == 0x19) {
            fighter_stop_speed(m, fighter);
        } else if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, 0xD4);
            fighter_stop_speed(m, fighter);
        }
        break;
    }
    case 2:
        if (!hd_r16(m, fighter + FT_STATE_TIME)) {
            state_rest(m, fighter);
            fighter_stop_speed(m, fighter);
        }
        break;
    }
}

/* $10:C036 — S-CPU. État $D4. Suite de l'état $D3 : ralentit en remontant, s'arrête à la trame 8, replonge à la trame 9 et
 * frappe à la trame $0C. */
void freezer_state_d4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time && time < 0x14) {
        switch (time) {
        case 1:
            hd_set8(m, fighter + FT_FLAGS_28, 8);
            break;
        case 0x0C:
            fighter_attack_start(m, fighter);
            return;
        case 9:
            fighter_forward(m, fighter, 0x480);
            hd_w16(m, fighter + FT_SPEED_Y, 0x480);
            return;
        default:
            if (time != 8) {
                if (time < 8) {
                    hd_w16(m, fighter + FT_SPEED_X, (hd_r8(m, fighter + FT_FACING) & 0x40) ? hd_r16(m,
                        fighter + FT_SPEED_X) + 0x80 : hd_r16(m, fighter + FT_SPEED_X) - 0x80);
                    hd_add16(m, fighter + FT_SPEED_Y, -0x80);
                }
                return;
            }
            break;
        }
        fighter_stop_speed(m, fighter);
        return;
    }
    if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        state_rest(m, fighter);
        fighter_stop_speed(m, fighter);
    }
}
