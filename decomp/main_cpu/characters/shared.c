/* États partagés par plusieurs personnages. */
#include "characters.h"
#include "commands.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "movement.h"
#include "objects.h"
#include "reactions.h"
#include "scenes.h"
#include "sound.h"
#include "states.h"
#include "techniques.h"
#include "walk.h"

/* $0F:E897 et $20:D93E — S-CPU. Garde relevée en marchant (repos et marche) : si le combattant se met à marcher, l'état est
 * repris du début puis revient au repos. */
void piccolo_mr_buu_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        uint8_t state = hd_r8(m, fighter + FT_STATE);
        fighter_try_walk(m, fighter);
        if (state != hd_r8(m, fighter + FT_STATE)) {
            fighter_set_state(m, fighter, state);
            fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        }
    }
}

/* $0F:EAB0, $0F:F48C, $0F:F751, $10:B611, $20:810A, $20:99D7, $20:9B5A, $20:A020, $20:B2FD, $20:B309, $20:B33F, $20:BB7F,
 * $20:D102, $20:D817, $20:E3E7 — S-CPU. Rien d'autre que l'animation, sur un compteur de 16 bits, puis retour au repos. */
void shared_state_a9(hd_machine *m, uint16_t fighter)
{
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $0F:EC56, $0F:EF7E, $10:D69B, $20:C284, $20:C5A1, $20:CB49 — S-CPU. Rien d'autre que l'animation, puis retour au repos. */
void shared_state_b2(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $0F:F62A et $20:A100 — S-CPU. Descend de 4 pixels par trame entre les trames 8 et $20. */
void vegeta_mr_buu_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        break;
    case 0x20:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:ADF5 — S-CPU. Repos animé : l'étape 1 boucle sur la trame 8 tant que rien n'est demandé ; à partir de l'étape 2,
 * l'animation finit. */
void freezer_cell_state_6b(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 2) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE) && hd_r8(m, fighter + FT_PHASE))
                hd_w8(m, fighter + FT_STATE_TIME, 8);
        }
    }
}

/* $10:AE5F et $20:B6E1 — S-CPU. Recharge du ki tant que Y et B sont tenus : l'étape 4 reboucle à la trame 2. Relâcher laisse
 * finir l'animation, puis le repos revient. */
void gotenks_vegetto_freezer_state_0c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1)
        hd_w8(m, fighter + FT_WORK_0, 0);
    if (time == 2)
        fighter_charge_palette(m, fighter);
    if (!hd_r8(m, fighter + FT_WORK_0) && (hd_r16(m, fighter + FT_HELD_RAW) & 0xC000) == 0xC000) {
        uint8_t value = hd_r8(m, fighter + FT_PHASE + 1u);
        if (value != hd_r8(m, fighter + FT_PHASE) && value == 4)
            hd_w16(m, fighter + FT_STATE_TIME, 2);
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

/* $10:AF0A et $20:A3F4 — S-CPU. Projeté : montée, chute, un rebond en touchant le sol, puis glissade jusqu'à l'état couché
 * $1F. */
void gohan_freezer_state_1b(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80))
            hd_w8(m, fighter + FT_STATE_TIME, 0x20);
        break;
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x30)
            hd_w8(m, fighter + FT_STATE_TIME, 0x30);
        if (fighter_landed(m, fighter)) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0D);
            fighter_bounce(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x40);
        }
        break;
    case 2:
    case 3:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80) && hd_r8(m, fighter + FT_Y_INT) >= 0xC8) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0C);
            fighter_stop(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x64);
        }
        break;
    case 4:
    case 5:
    case 6:
        fighter_friction(m, fighter);
        if (!hd_r8(m, fighter + FT_STATE_TIME)) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            fighter_set_state(m, fighter, 0x1F);
        }
        break;
    }
}

/* $10:B10A et $20:B9AE — S-CPU. Avance de 2 pixels par trame pendant l'étape 2. */
void gotenks_freezer_state_92(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
        return;
    case 2:
        fighter_forward(m, fighter, 0x200);
        break;
    case 3:
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $10:C4B2 et $20:8325 — S-CPU. Saute en avant à la trame 8 (2 pixels vers la droite mais 1,875 vers la gauche) et redevient
 * libre au sol. */
void goku_cell_state_9f(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 8) {
        if (time == 8) {
            if (hd_r8(m, fighter + FT_FACING) & 0x40)
                hd_w16(m, fighter + FT_SPEED_X, -0x1E0);
            else
                hd_w16(m, fighter + FT_SPEED_X, 0x200);
            hd_w16(m, fighter + FT_SPEED_Y, -0x600);
        } else if (fighter_landed(m, fighter)) {
            state_rest(m, fighter);
        }
    }
}

/* $10:D1CF et $20:81D9 — S-CPU. Vaincu en vol : flotte jusqu'à la fin du fondu. */
void goku_buu_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    fighter_hover_step(m, fighter);
}

/* $20:8004 et $20:9162 — S-CPU. Repos animé : l'étape 1 boucle entre les trames 8 et $10 ; quand le combattant se met à
 * marcher, l'animation saute à sa fin. */
void goku_vegeta_cell_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 2) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE)) {
                if (hd_r8(m, fighter + FT_PHASE) && hd_r8(m, fighter + FT_STATE_TIME) >= 0x10)
                    hd_w8(m, fighter + FT_STATE_TIME, 8);
            } else {
                fighter_set_state(m, fighter, state);
                hd_w8(m, fighter + FT_PHASE, 2);
                hd_w8(m, fighter + FT_PHASE + 1u, 2);
                hd_w8(m, fighter + FT_STATE_TIME, 0x10);
            }
        }
    }
}

/* $20:8182, $20:A39D, $20:D96E — S-CPU. Recharge du ki tant que Y et B sont tenus : l'étape 4 reboucle à la trame 6.
 * Relâcher laisse finir l'animation, puis le repos revient. */
void shared_state_0c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1)
        hd_w8(m, fighter + FT_WORK_0, 0);
    if (time == 2)
        fighter_charge_palette(m, fighter);
    if (!hd_r8(m, fighter + FT_WORK_0) && (hd_r16(m, fighter + FT_HELD_RAW) & 0xC000) == 0xC000) {
        uint8_t value = hd_r8(m, fighter + FT_PHASE + 1u);
        if (value != hd_r8(m, fighter + FT_PHASE) && value == 4)
            hd_w16(m, fighter + FT_STATE_TIME, 6);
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

/* $20:8388 et $20:9706 — S-CPU. Même saut que $10:C4B2, plus bas. */
void goku_vegeta_state_a1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 8) {
        if (time == 8) {
            if (hd_r8(m, fighter + FT_FACING) & 0x40)
                hd_w16(m, fighter + FT_SPEED_X, -0x1E0);
            else
                hd_w16(m, fighter + FT_SPEED_X, 0x200);
            hd_w16(m, fighter + FT_SPEED_Y, -0x380);
        } else if (fighter_landed(m, fighter)) {
            state_rest(m, fighter);
        }
    }
}

/* $20:9074, $20:B033, $20:CE13 — S-CPU. Avance de 4 pixels par trame entre les trames 8 et $28. */
void goku_gohan_vegetto_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x28:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:B34B et $20:D10E — S-CPU. Rien d'autre que l'animation, puis retour accroupi. */
void gohan_vegetto_state_94(hd_machine *m, uint16_t fighter)
{
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest_crouched(m, fighter);
}

/* $20:B68B — S-CPU. Repos animé : l'étape 3 boucle entre les trames 6 et $12 ; quand le combattant se met à marcher,
 * l'animation saute à sa fin. */
void gohan_gotenks_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 4) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE)) {
                if (hd_r8(m, fighter + FT_PHASE) >= 3 && hd_r8(m, fighter + FT_STATE_TIME) >= 0x12)
                    hd_w8(m, fighter + FT_STATE_TIME, 6);
            } else {
                fighter_set_state(m, fighter, state);
                hd_w8(m, fighter + FT_PHASE, 4);
                hd_w8(m, fighter + FT_PHASE + 1u, 4);
                hd_w8(m, fighter + FT_STATE_TIME, 0x12);
            }
        }
    }
}

/* $20:BD5A — S-CPU. Saisie : l'adversaire est tenu face au combattant, retourné à la trame 8, puis projeté à la trame $1E
 * avec 40 de dégât. L'original veut aussi marquer les corps comme séparés, mais lit l'octet $40 au lieu de la constante $40. */
void gohan_gotenks_state_9e(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1: {
        fighter_palette_restore(m, other);
        fighter_stop(m, other);
        fighter_stop(m, fighter);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        uint8_t value = hd_r8(m, 0x40);
        hd_w8(m, other + FT_CONTACTS, hd_r8(m, other + FT_CONTACTS) | value);
        hd_w8(m, fighter + FT_CONTACTS, hd_r8(m, fighter + FT_CONTACTS) | value);
        break;
    }
    case 8:
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING));
        break;
    case 0x1E:
        fighter_sound(m, fighter, 0x32);
        fighter_sound(m, other, 0x30);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x800,
                .stun = 6 });
        break;
    }
}

/* $20:C36E — S-CPU. Trois coups, aux trames $15, $29 et $44 ; le dernier part en sautant. */
void gotenks_vegetto_state_b5(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_stop(m, fighter);
        state_rest(m, fighter);
    } else {
        if (time != 0x15 && time != 0x29) {
            if (time != 0x44)
                return;
            fighter_forward(m, fighter, 0x200);
            hd_w16(m, fighter + FT_SPEED_Y, -0x500);
        }
        fighter_attack_start(m, fighter);
    }
}

/* $20:C456 — S-CPU. Avance de 2 pixels par trame entre les trames $0C et $14. L'original teste l'octet entier du sens et non
 * son bit 6. */
void gohan_gotenks_state_c4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x200 : 0x200);
        break;
    case 0x14:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:C504 — S-CPU. Avance d'un demi-pixel par trame. L'original teste l'octet entier du sens et non son bit 6. */
void gotenks_vegetto_state_d2(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
    else
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x80 : 0x80);
}
