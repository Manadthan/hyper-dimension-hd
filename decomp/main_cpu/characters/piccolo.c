/* États propres à Piccolo. Dans les manipulations, le personnage regarde à droite. */
#include "characters.h"
#include "commands.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "movement.h"
#include "objects.h"
#include "reactions.h"
#include "scenes.h"
#include "sound.h"
#include "states.h"
#include "techniques.h"
#include "walk.h"

/* --- Outils */

/* $20:DF21 — S-CPU. Place l'adversaire saisi, selon son personnage (table $20:DF97), et dessine le combattant devant lui. */
static void fighter_grab_place(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t place = 0x20DF97 + hd_r8(m, other) * 4u;
    int ahead = hd_r16(m, place);
    hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + (hd_r8(m, fighter + FT_FACING) & 0x40 ? -ahead : ahead));
    hd_w16(m, other + FT_Y_INT, hd_r16(m, fighter + FT_Y_INT) + hd_r16(m, place + 2));
    if (fighter == PLAYER_1)
        hd_clear8(m, I_FLAGS, 1);
    else
        hd_set8(m, I_FLAGS, 1);
}

/* $20:DFBF — S-CPU. Vrai si le premier anneau ($0C de la famille 5) attend, à l'étape 2. L'original compte ces anneaux dans $00,
 * puis teste le mot $00-$01 sans avoir effacé $01 : une valeur laissée là suffit à répondre oui. */
static bool seals_ready(const hd_machine *m, uint16_t fighter)
{
    uint16_t ring = object_of_kind(m, fighter, 0x0C05);
    return (ring && hd_r8(m, ring + OB_TIME) == 2) || hd_r8(m, 0x01);
}

/* $20:E006 — S-CPU. Libère les anneaux. */
static void seals_release(hd_machine *m, uint16_t fighter)
{
    for (uint16_t at = fighter == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE; at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (object_kind(m, at) == 0x0C05)
            hd_w8(m, at + OB_TIME, 3);
    }
}

/* --- États */

/* $20:D9C5 — S-CPU. État $3C. Pose de début de combat : palette sombre, et l'image tremble de la trame 2 à la trame 5 selon
 * la table $20:DA0F. */
void piccolo_state_3c(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
        fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC0));
        hd_w8(m, fighter + FT_WORK_0, 0);
    } else {
        uint16_t time = hd_r16(m, fighter + FT_STATE_TIME);
        if ((time & 0xFF) < 6) {
            uint16_t work = hd_r16(m, 0x20DA0Fu + (uint16_t)((uint16_t)((time & 0xFF) - 2) * 2u));
            hd_w16(m, fighter + FT_DRAW_X, (fighter == PLAYER_1 ? work : (uint16_t)(-work)) + hd_r16(m, fighter + FT_DRAW_X));
        }
    }
}

/* $20:DA17 — S-CPU. État $3E. Vaincu : palette sombre pendant le fondu. */
void piccolo_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1)
        fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC0));
}

/* $20:DA35 — S-CPU. État $82. Vaincu en vol : palette sombre ; l'animation reboucle à la trame $36 jusqu'à la fin du fondu. */
void piccolo_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        hd_w8(m, fighter + FT_STATE_TIME, 0x36);
    else if (time == 1)
        fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC0));
}

/* $20:DA5B — S-CPU. État $93 (B de loin). Frappe une seconde fois à la trame $0D. */
void piccolo_state_93(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 0x0D)
        fighter_attack_start(m, fighter);
}

/* $20:DA73 — S-CPU. État $9D (avant + X, au sol). Saisie : l'adversaire est tenu, passé par-dessus la tête et projeté en
 * arrière avec 40 de dégât à la trame $22. L'original replace alors le joueur 2 dans l'image, quel que soit l'adversaire, et
 * lit l'octet $40 au lieu de la constante $40. */
void piccolo_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
        hd_set8(m, fighter + FT_FLAGS_27, 2);
    } else if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_27, 1);
        fighter_palette_restore(m, other);
        fighter_stop(m, other);
        fighter_stop(m, fighter);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        uint8_t value = hd_r8(m, 0x40);
        hd_w8(m, fighter + FT_CONTACTS, hd_r8(m, fighter + FT_CONTACTS) | value);
        hd_w8(m, other + FT_CONTACTS, hd_r8(m, other + FT_CONTACTS) | value);
    } else if (time >= 0x1E) {
        if (time == 0x22) {
            hd_add8(m, fighter + FT_PHASE, 1);
            fighter_hold_opponent(m, fighter, 0x20DB77);
            hd_add8(m, fighter + FT_PHASE, -1);
            hd_w16(m, PLAYER_2 + FT_SCREEN_X + 1u, hd_r16(m, PLAYER_2 + FT_X_INT) - hd_r16(m, G_CAMERA_X_INT));
            hd_w16(m, PLAYER_2 + FT_SCREEN_Y + 1u, hd_r16(m, PLAYER_2 + FT_Y_INT) - hd_r16(m, G_CAMERA_Y_INT));
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING) ^ 0x40, .speed_x = 0x280,
                    .speed_y = -0x700, .stun = 4 });
            hd_set8(m, other + FT_FLAGS_27, 1);
            fighter_sound(m, fighter, 0x32);
            fighter_sound(m, other, 0x30);
        } else if (time < 0x23) {
            fighter_draw_behind(m, fighter);
            hd_w8(m, other + FT_DRAW_FLIP, 0xC0);
        }
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0x20DB77);
}

/* $20:DC1B — S-CPU. État $9E ((R) + B, au sol). Passe derrière l'adversaire dans l'ordre du dessin, puis bondit vers lui à
 * la trame $24. */
void piccolo_state_9e(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_draw_behind(m, fighter);
        break;
    case 3:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x24)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 4:
    case 5:
    case 6:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:DC60 — S-CPU. État $A1 (bas, bas-arrière, arrière, X, au sol). Saute en avant à la trame $0C (2 pixels vers la droite
 * mais 1,875 vers la gauche) et redevient libre au sol. */
void piccolo_state_a1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 0x0C) {
        if (time == 0x0C) {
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

/* $20:DC93 — S-CPU. État $A2 (avant, arrière, bas, haut, Y, au sol). Tentative de saisie entre les trames 5 et $0F : un coup
 * porté hors garde mène à l'état $A4 et l'adversaire passe dans l'état $53. */
void piccolo_state_a2(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 1)
            hd_w8(m, fighter + FT_WORK_0, 0);
        else if (time < 5 || time >= 0x0F)
            return;
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80) && !hd_r8(m, fighter + FT_WORK_0)) {
            hd_add8(m, fighter + FT_WORK_0, 1);
            uint8_t other_state = hd_r8(m, other + FT_STATE);
            if (other_state != 0x10 && other_state != 0x0F && other_state != 0x0E && other_state != 0x0D) {
                fighter_set_state(m, fighter, 0xA4);
                fighter_beam_end(m, other);
                fighter_set_state(m, other, 0x53);
            }
        }
    }
}

/* $20:DCEC — S-CPU. État $A4. Suite de l'état $A2, conduite par +$F0 : le combattant frappe l'adversaire, saute au-dessus de
 * lui, retombe et le renvoie (étapes 0 à 6), un cercle de lumière rétrécit (8 et 9), des objets ($0C de la famille 5) se
 * placent (10 et 11), agissent (12), et l'adversaire subit 130 de dégât (13). */
void piccolo_state_a4(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t beam = beam_of(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
        fighter_hit_palette_end(m, fighter);
        hd_w16(m, fighter + FT_WORK_0, 0);
        uint16_t value = (uint16_t)(hd_r16(m, fighter + FT_FLAGS_27) | 1);
        hd_w16(m, fighter + FT_FLAGS_27, value);
    } else {
    }
    switch (hd_r8(m, fighter + FT_WORK_0)) {
    case 0:
        fighter_grab_place(m, fighter);
        fighter_stop(m, fighter);
        hd_set8(m, other + FT_FLAGS_28, 8);
        fighter_stop(m, other);
        hd_add8(m, fighter + FT_WORK_0, 1);
        break;
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x0F) {
            fighter_advance(m, other);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 2:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x1D) {
            uint16_t value2 = fighter_speed(m, fighter, 0x19);
            hd_w16(m, fighter + FT_SPEED_Y, value2);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 3:
        if ((int16_t)hd_r16(m, fighter + FT_SPEED_Y) >= 0) {
            hd_w16(m, fighter + FT_Y_INT, 0x65);
            hd_set8(m, fighter + FT_FLAGS_28, 8);
            fighter_stop(m, fighter);
            fighter_advance(m, fighter);
            fighter_advance(m, other);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 4:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x53) {
            hd_w16(m, fighter + FT_SPEED_Y, 0x400);
            hd_add8(m, fighter + FT_WORK_0, 1);
        } else {
            hd_add16(m, fighter + FT_Y_INT, 1);
        }
        break;
    case 5:
        if (fighter_landed(m, fighter)) {
            fighter_sound(m, fighter, 0x0C);
            fighter_advance(m, fighter);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 6:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x5F) {
            fighter_advance(m, other);
            hd_clear8(m, other + FT_FLAGS_28, 8);
            if (hd_r8(m, fighter + FT_FACING) & 0x40)
                hd_w16(m, other + FT_SPEED_X, -0x480);
            else
                hd_w16(m, other + FT_SPEED_X, 0x480);
            hd_w16(m, other + FT_SPEED_Y, -0x700);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 7:
        hd_w8(m, fighter + FT_STATE_TIME, 0x6A);
        break;
    case 8:
        if (hd_r8(m, G_FIGHT_STEP) == 4)
            hd_add8(m, fighter + FT_WORK_0, 1);
        else
            hd_w8(m, fighter + FT_STATE_TIME, 0x6A);
        break;
    case 9:
        if (!(hd_r8(m, G_FRAME) & 1)) {
            if (hd_r8(m, beam + BM_SIZE) == 0x0C) {
                hd_w8(m, fighter + FT_STATE_TIME, 0x77);
                hd_w8(m, beam, 0);
                hd_clear8(m, other + FT_FLAGS_25, 8);
                hd_add8(m, fighter + FT_WORK_0, 1);
                return;
            }
            hd_add8(m, beam + BM_SIZE, -1);
        }
        hd_w8(m, fighter + FT_STATE_TIME, 0x76);
        break;
    case 0x0A:
        if (hd_r8(m, fighter + FT_FRAME_TIME) == 0xF2 && seals_ready(m, fighter)) {
            hd_w8(m, fighter + FT_WORK_2, 0x40);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 0x0B:
        hd_add8(m, fighter + FT_WORK_2, -1);
        if (!hd_r8(m, fighter + FT_WORK_2)) {
            seals_release(m, fighter);
            fighter_advance(m, fighter);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 0x0C:
        if (!object_of_kind(m, fighter, 0xC05))
            hd_add8(m, fighter + FT_WORK_0, 1);
        break;
    case 0x0D:
        hd_w8(m, G_FIGHT_STEP, 0x23);
        hd_add8(m, fighter + FT_WORK_0, 1);
        fighter_advance(m, fighter);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x82, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 8 });
        break;
    case 0x0E:
    case 0x0F:
        if (!hd_r8(m, fighter + FT_STATE_TIME)) {
            hd_w8(m, G_FIGHT_STEP, 0x22);
            state_rest(m, fighter);
        }
        break;
    }
}

/* $20:E06E — S-CPU. États $A5, $A6, $A7 (avant, bas, bas-avant, Y, au sol). Attaque en trois crans, un par état. À partir de
 * la trame 6, refaire la commande mène à la saisie (état + 6) ; un coup porté mène au retour (état + 3) ; sinon le cran
 * suivant frappe à son tour. */
void piccolo_state_a5(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) < 6) {
    } else {
        uint8_t state = hd_r8(m, fighter + FT_STATE);
        if (command_match(m, fighter)) {
            fighter_set_state(m, fighter, (uint8_t)(state + 6));
            return;
        }
    }
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t value;
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            value = (uint8_t)(hd_r8(m, fighter + FT_STATE) + 3);
        } else {
            uint8_t state2 = (uint8_t)(hd_r8(m, fighter + FT_STATE) + 1);
            if (state2 != 0xA8) {
                fighter_set_state(m, fighter, state2);
                fighter_attack_start(m, fighter);
                return;
            }
            value = 0xAA;
        }
        fighter_set_state(m, fighter, value);
    }
}

/* $20:E0B0 — S-CPU. États $A8, $A9, $AA. Retour de l'attaque, cran par cran, puis repos. */
void piccolo_state_a8(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xA8)
            state_rest(m, fighter);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E0C7 — S-CPU. État $AB (bas, bas-arrière, arrière, Y, au sol). L'adversaire est tenu et ramené, cran par cran, puis la
 * saisie $9D commence. */
void piccolo_state_ab(hd_machine *m, uint16_t fighter)
{
    fighter_hold_opponent(m, fighter, 0x20E0D6);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xAB)
            fighter_set_state(m, fighter, 0x9D);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E0F2 — S-CPU. État $AC. Même code que l'état $AB, avec une autre position de l'adversaire. */
void piccolo_state_ac(hd_machine *m, uint16_t fighter)
{
    fighter_hold_opponent(m, fighter, 0x20E101);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xAB)
            fighter_set_state(m, fighter, 0x9D);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E11D — S-CPU. État $AD. Même code que l'état $AB, avec une autre position de l'adversaire. */
void piccolo_state_ad(hd_machine *m, uint16_t fighter)
{
    fighter_hold_opponent(m, fighter, 0x20E12C);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xAB)
            fighter_set_state(m, fighter, 0x9D);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E169 — S-CPU. États $AE, $AF, $B0 (avant, bas, bas-avant, B, au sol). Même attaque en trois crans que $20:E06E, avec
 * d'autres états. */
void piccolo_state_ae(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) < 6) {
    } else {
        uint8_t state = hd_r8(m, fighter + FT_STATE);
        if (command_match(m, fighter)) {
            fighter_set_state(m, fighter, (uint8_t)(state + 6));
            return;
        }
    }
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t value;
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            value = (uint8_t)(hd_r8(m, fighter + FT_STATE) + 3);
        } else {
            uint8_t state2 = (uint8_t)(hd_r8(m, fighter + FT_STATE) + 1);
            if (state2 != 0xB1) {
                fighter_set_state(m, fighter, state2);
                fighter_attack_start(m, fighter);
                return;
            }
            value = 0xB3;
        }
        fighter_set_state(m, fighter, value);
    }
}

/* $20:E1AB — S-CPU. États $B1, $B2, $B3. Retour de l'attaque, cran par cran, puis repos. */
void piccolo_state_b1(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xB1)
            state_rest(m, fighter);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E1C2 — S-CPU. État $B4 (bas, bas-arrière, arrière, B, au sol). L'adversaire est tenu et ramené, cran par cran, puis la
 * saisie $9D commence. */
void piccolo_state_b4(hd_machine *m, uint16_t fighter)
{
    fighter_hold_opponent(m, fighter, 0x20E1D1);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xB4)
            fighter_set_state(m, fighter, 0x9D);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E1ED — S-CPU. État $B5. Même code que l'état $B4, avec une autre position de l'adversaire. */
void piccolo_state_b5(hd_machine *m, uint16_t fighter)
{
    fighter_hold_opponent(m, fighter, 0x20E1FC);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xB4)
            fighter_set_state(m, fighter, 0x9D);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E218 — S-CPU. État $B6. Même code que l'état $B4, avec une autre position de l'adversaire. */
void piccolo_state_b6(hd_machine *m, uint16_t fighter)
{
    fighter_hold_opponent(m, fighter, 0x20E227);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xB4)
            fighter_set_state(m, fighter, 0x9D);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:E264 — S-CPU. État $B7 (arrière, bas-arrière, bas, bas-avant, avant, Y, au sol). Tentative de saisie : au contact des
 * corps, l'adversaire est saisi et l'état $B8 commence. */
void piccolo_state_b7(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        state_rest(m, fighter);
    } else if (hd_r8(m, fighter + FT_FLAGS_28) & 0x10) {
        uint8_t value = hd_r8(m, other + FT_IMAGE);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        hd_w8(m, other + FT_IMAGE, value);
        hd_w16(m, other + FT_SPEED_X, 0);
        hd_w16(m, other + FT_SPEED_Y, 0);
        fighter_set_state(m, fighter, 0xB8);
        fighter_palette_restore(m, fighter);
    }
}

/* $20:E2A7 — S-CPU. État $B8. Suite de l'état $B7 : l'adversaire est posé dans une image et à une place propres à son
 * personnage (tables $20:E383, $20:E397 et $20:E3BF). */
void piccolo_state_b8(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time < 3) {
        if (time == 1) {
            hd_w8(m, fighter + FT_WORK_0, time);
            fighter_attack_start(m, fighter);
        }
        if (!hd_r8(m, fighter + FT_WORK_0)) {
            fighter_advance(m, fighter);
            uint16_t other_character = hd_r16(m, other);
            hd_w16(m, other + FT_IMAGE, hd_r16(m, 0x20E383u + (other_character & 0xFF) * 2u));
            uint16_t work = hd_r16(m, 0x20E397u + (other_character & 0xFF) * 4u);
            hd_w16(m, other + FT_Y_INT, hd_r16(m, fighter + FT_Y_INT) + hd_r16(m, 0x20E399u + (other_character & 0xFF) * 4u));
            hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + ((hd_r8(m,
                fighter + FT_FACING) & 0x40) ? (uint16_t)(-work) : work));
            if (fighter == PLAYER_1)
                hd_clear8(m, I_FLAGS, 1);
            else
                hd_set8(m, I_FLAGS, 1);
        }
        return;
    }
    if (time == 0x40) {
        uint16_t other_character2 = hd_r16(m, other);
        uint16_t work2 = hd_r16(m, 0x20E3BFu + (other_character2 & 0xFF) * 4u);
        hd_w16(m, other + FT_Y_INT, hd_r16(m, fighter + FT_Y_INT) + hd_r16(m, 0x20E3C1u + (other_character2 & 0xFF) * 4u));
        hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + ((hd_r8(m,
            fighter + FT_FACING) & 0x40) ? (uint16_t)(-work2) : work2));
        if (fighter == PLAYER_1)
            hd_clear8(m, I_FLAGS, 1);
        else
            hd_set8(m, I_FLAGS, 1);
    }
}

/* $20:E3F3 — S-CPU. États $BC, $D5 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Technique au rayon chargé : la boule rétrécit au lieu de grossir. Relâcher A arrête la charge à la trame $14
 * (+$F0 = 1) ou $20 (2) ; tenu, elle va jusqu'à la trame $2C (0). L'animation attend ensuite la fin du projectile ($05, $06
 * ou $07 de la famille 5). */
void piccolo_state_bc(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 1) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, fighter + FT_WORK_1, 0);
            hd_w8(m, fighter + FT_WORK_8, 0);
            hd_set8(m, fighter + FT_FLAGS_27, 0x20);
        } else if (time >= 0x0D) {
            if (time >= 0x2C) {
                if (time == 0x2D) {
                    hd_w8(m, beam, 0);
                } else if (time >= 0x31 && !hd_r8(m, fighter + FT_WORK_1)) {
                    uint8_t work = hd_r8(m, fighter + FT_WORK_0);
                    if (!work) {
                        if (object_of_kind(m, fighter, 0x507))
                            return;
                        hd_w8(m, fighter + FT_STATE_TIME, 0x7C);
                    } else if (work == 2) {
                        if (object_of_kind(m, fighter, 0x506))
                            return;
                        hd_w8(m, fighter + FT_STATE_TIME, 0x80);
                    } else {
                        if (object_of_kind(m, fighter, 0x505))
                            return;
                        hd_w8(m, fighter + FT_STATE_TIME, 0x84);
                    }
                    hd_add8(m, fighter + FT_WORK_1, 1);
                }
                return;
            }
        } else {
            return;
        }
        beam_place(m, fighter, 0x0E);
        if (!hd_r8(m, fighter + FT_WORK_8)) {
            if (!(hd_r8(m, fighter + FT_HELD_RAW) & 0x80)) {
                hd_add8(m, fighter + FT_WORK_8, 1);
                return;
            }
        } else {
            switch (hd_r8(m, fighter + FT_STATE_TIME)) {
            case 0x14:
                hd_w8(m, fighter + FT_OBJECTS_DONE, 0x18);
                hd_w8(m, fighter + FT_BEAMS_DONE, 0x18);
                hd_w8(m, fighter + FT_WORK_0, 1);
                hd_w8(m, fighter + FT_STATE_TIME, 0x2C);
                return;
            case 0x20:
                hd_w8(m, fighter + FT_OBJECTS_DONE, 0x10);
                hd_w8(m, fighter + FT_BEAMS_DONE, 0x10);
                hd_w8(m, fighter + FT_WORK_0, 2);
                hd_w8(m, fighter + FT_STATE_TIME, 0x2C);
                return;
            case 0x2C:
                hd_w8(m, fighter + FT_STATE_TIME, 0x2C);
                return;
            }
        }
        hd_add8(m, beam + BM_SIZE, -1);
    }
}

/* $20:E4C6 — S-CPU. États $B9, $DA (arrière, bas-arrière, bas, A, au sol (5 de ki) ; arrière, bas-arrière, bas, A, en vol (5
 * de ki)). Lance une technique, créée par l'animation : charge sa palette et prépare +$F0 et +$F3 pour elle. */
void piccolo_state_b9(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time < 2) {
        fighter_extra_palette_load(m, fighter, 0x24);
        hd_w16(m, fighter + FT_WORK_0, 0x400);
        hd_w16(m, fighter + FT_WORK_3, 0);
    }
}

/* $20:E4EB — S-CPU. État $BA. Suite d'une technique qui a pris l'adversaire : il clignote, puis subit 20 de dégât.
 * L'original compte cette prise avec un mot de 16 bits dans +$7B, qui déborde sur la vitesse, et vise par Y un combattant
 * que l'appelant a laissé là : left_in_y. */
void piccolo_state_ba(hd_machine *m, uint16_t fighter, uint16_t left_in_y)
{
    uint16_t other = fighter_opponent(fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_palette_restore(m, other);
        uint16_t value = (uint16_t)(hd_r16(m, other + FT_JUGGLES) + 1);
        hd_w16(m, other + FT_JUGGLES, value);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x14, .state = value < 3 ? 0x1E : 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280,
                .speed_y = -0x700, .stun = 4 });
        state_rest(m, fighter);
    } else {
        hd_clear8(m, left_in_y + 0x25u, 8);
        hd_set8(m, left_in_y + 0x96u, 0x40);
        fighter_palette_load(m, other, (hd_r8(m, G_FRAME) & 7) < 4 ? 0x113 : 0x114);
    }
}

/* $20:E56F — S-CPU. État $D3. Version en vol de l'état $BA ; l'argument $08 des dégâts n'y est pas préparé non plus. */
void piccolo_state_d3(hd_machine *m, uint16_t fighter, uint16_t left_in_y)
{
    uint16_t other = fighter_opponent(fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_palette_restore(m, other);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x14, .state = 0x75, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = hd_r16(m,
                0x08), .stun = 4 });
        state_rest(m, fighter);
    } else {
        hd_clear8(m, left_in_y + 0x25u, 8);
        hd_set8(m, left_in_y + 0x96u, 0x40);
        fighter_palette_load(m, other, (hd_r8(m, G_FRAME) & 7) < 4 ? 0x113 : 0x114);
    }
}

/* $20:E5DB — S-CPU. États $D6, $D7 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile,
 * créé par l'animation ; l'état devient $D7 si l'adversaire est plus bas, pour viser vers le bas. */
void piccolo_state_d6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_w8(m, fighter + FT_WORK_0, 0);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD7);
    } else if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        state_rest(m, fighter);
    }
}

/* $20:E605 — S-CPU. État $BE (avant, bas, B, en l'air). Plonge en diagonale dès la trame 1. Un coup porté saisit
 * l'adversaire (état $BF) ; s'il est en garde, le combattant rebondit en arrière. */
void piccolo_state_be(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) < 2) {
        hd_w8(m, fighter + FT_WORK_0, 0);
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x580);
        hd_w16(m, fighter + FT_SPEED_Y, 0x580);
    }
    if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80) && !hd_r8(m, fighter + FT_WORK_0)) {
        hd_add8(m, fighter + FT_WORK_0, 1);
        uint8_t other_state = hd_r8(m, other + FT_STATE);
        if (other_state != 0x10 && other_state != 0x0F && other_state != 0x0E && other_state != 0x0D) {
            if (!(hd_r8(m, other + FT_FLAGS_25) & 4)) {
                hd_clear8(m, fighter + FT_FLAGS_25, 8);
                fighter_beam_end(m, other);
                fighter_set_state(m, other, 0x30);
                fighter_set_state(m, fighter, 0xBF);
                hd_w16(m, fighter + FT_SPEED_X, 0);
                hd_w16(m, fighter + FT_SPEED_Y, 0);
            }
            return;
        }
        if (hd_r8(m, fighter + FT_Y_INT) < 0xC0) {
            fighter_set_state(m, fighter, 0x1A);
            hd_w8(m, fighter + FT_PHASE, 1);
            hd_w8(m, fighter + FT_STATE_TIME, 4);
            fighter_forward(m, fighter, -0x100);
            hd_w16(m, fighter + FT_SPEED_Y, -0x700);
        } else {
            hd_w8(m, fighter + FT_Y_INT, 0xC8);
            state_land(m, fighter);
        }
        return;
    }
    if (fighter_landed(m, fighter))
        state_land(m, fighter);
}

/* $20:E6D6 — S-CPU. État $BF. Suite de l'état $BE : l'adversaire est tenu, puis projeté avec 40 de dégât pendant que le
 * combattant rebondit en arrière. */
void piccolo_state_bf(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) < 2) {
        fighter_hit_palette_end(m, fighter);
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        hd_set8(m, other + FT_FLAGS_28, 8);
    }
    hd_w16(m, other + FT_SPEED_X, 0);
    hd_w16(m, other + FT_SPEED_Y, 0);
    fighter_pose_opponent(m, fighter, hd_r16(m, other + FT_SCREEN_Y + 1u) >= 0xC8 ? 0x20E79E : 0x20E7B2);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_set_state(m, fighter, 0x1A);
        fighter_forward(m, fighter, -0x100);
        hd_w16(m, fighter + FT_SPEED_Y, -0x700);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 4 });
    }
}

/* $20:E9A6 — S-CPU. État $C0 (Y en vol). Avance de 4 pixels par trame entre les trames $0A et $32. */
void piccolo_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x32:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:E9D8 — S-CPU. État $C1 (B en vol). Avance de 4 pixels par trame entre les trames $0C et $38. */
void piccolo_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x38:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:EA0A — S-CPU. État $C2 (haut + Y en vol). Avance en montant entre les trames $0A et $22. */
void piccolo_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x22:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:EA41 — S-CPU. État $C3 (bas + B en vol). Avance en descendant entre les trames $0A et $32. */
void piccolo_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        break;
    case 0x32:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $20:EA88 — S-CPU. États $CD, $CE, $CF (avant, bas, bas-avant, Y, en vol). Attaque en trois crans en vol ; un coup porté
 * mène au retour (état + 3). La saisie n'y existe pas. */
void piccolo_state_cd(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t value;
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            value = (uint8_t)(hd_r8(m, fighter + FT_STATE) + 3);
        } else {
            uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) + 1);
            if (state != 0xD0) {
                fighter_set_state(m, fighter, state);
                fighter_attack_start(m, fighter);
                return;
            }
            value = 0xD2;
        }
        fighter_set_state(m, fighter, value);
    }
}

/* $20:EAB2 — S-CPU. États $D0, $D1, $D2. Retour de l'attaque, cran par cran, puis repos. */
void piccolo_state_d0(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        uint8_t state = (uint8_t)(hd_r8(m, fighter + FT_STATE) - 1);
        if (state < 0xD0)
            state_rest(m, fighter);
        else
            fighter_set_state(m, fighter, state);
    }
}

/* $20:EAC9 — S-CPU. État $D8 (avant, bas, B, en vol). Version en vol de l'état $BE ; la suite est l'état $D9. */
void piccolo_state_d8(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) < 2) {
        hd_w8(m, fighter + FT_WORK_0, 0);
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x580);
        hd_w16(m, fighter + FT_SPEED_Y, 0x580);
    }
    if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80) && !hd_r8(m, fighter + FT_WORK_0)) {
        hd_add8(m, fighter + FT_WORK_0, 1);
        uint8_t other_state = hd_r8(m, other + FT_STATE);
        if (other_state != 0x72 && other_state != 0x73) {
            if (!(hd_r8(m, other + FT_FLAGS_25) & 4)) {
                hd_clear8(m, fighter + FT_FLAGS_25, 8);
                fighter_beam_end(m, other);
                fighter_set_state(m, other, 0x30);
                fighter_set_state(m, fighter, 0xD9);
                fighter_stop(m, fighter);
                fighter_stop(m, other);
            }
            return;
        }
        fighter_set_state(m, fighter, 0x73);
        fighter_forward(m, fighter, -0x100);
        return;
    }
    if (fighter_landed_in_flight(m, fighter))
        state_rest(m, fighter);
}

/* $20:EB76 — S-CPU. État $D9. Suite de l'état $D8 : l'adversaire est tenu, puis projeté avec 40 de dégât, et le combattant
 * recule. */
void piccolo_state_d9(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) < 2) {
        fighter_hit_palette_end(m, fighter);
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
    }
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_set_state(m, fighter, 0x73);
        fighter_forward(m, fighter, -0x100);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x75, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = 0, .stun = 4 });
    }
}
