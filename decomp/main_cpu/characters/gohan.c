/* États propres à Gohan. Dans les manipulations, le personnage regarde à droite. */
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

/* $20:A994 — S-CPU. Repoussé en l'air, à reculons. */
static void fighter_push_away(hd_machine *m, uint16_t fighter)
{
    fighter_set_state(m, fighter, 0x1A);
    hd_w8(m, fighter + FT_PHASE, 5);
    hd_w8(m, fighter + FT_STATE_TIME, 0x15);
    fighter_forward(m, fighter, -0x180);
    hd_w16(m, fighter + FT_SPEED_Y, -0x700);
}

/* $20:B538 — S-CPU. Rideau de lumière à l'endroit d'un choc : il s'ouvre là où se trouve l'éclat laissé sur l'adversaire, puis se
 * referme de 2 pixels par trame de chaque côté. Rien si l'adversaire se garde. +$F7 : étape ; +$F4 : bord gauche, qui peut
 * être hors du décor. */
static void barrier_step(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t beam = beam_of(fighter);
    int left;
    switch (hd_r8(m, fighter + FT_WORK_7)) {
    case 1: {
        if (hd_r8(m, fighter + FT_FLAGS_25) & 0x80)
            break;
        uint8_t guard = hd_r8(m, other + FT_STATE);
        if (guard >= 0x0D && guard <= 0x10) {
            hd_w8(m, fighter + FT_WORK_7, 0);
            break;
        }
        uint16_t x = hd_r16(m, object_of_kind_or_end(m, other, 0x000A) + OB_X);
        left = (int16_t)(x - 0x20);
        hd_w16(m, fighter + FT_WORK_4, left);
        hd_w16(m, beam, 4);
        hd_w16(m, beam + BM_X, left < 0 ? 0 : left);
        hd_w16(m, beam + BM_X2, x + 0x20);
        hd_w16(m, beam + BM_Y, 0x5C);
        hd_w16(m, beam + BM_SIZE, 0x6D);
        hd_add8(m, fighter + FT_WORK_7, 1);
        break;
    }
    case 2:
        hd_add16(m, fighter + FT_WORK_4, 2);
        left = hd_rs16(m, fighter + FT_WORK_4);
        hd_w16(m, beam + BM_X, left < 0 ? 0 : left);
        hd_add16(m, beam + BM_X2, -2);
        if (hd_r16(m, beam + BM_X2) < hd_r16(m, beam + BM_X)) {
            hd_w16(m, beam, 0);
            hd_w16(m, fighter + FT_WORK_0, 0);
        }
        break;
    }
}

/* $20:B624 — S-CPU. Un disque de lumière là où un éclat vient d'apparaître sur l'adversaire. */
static void barrier_burst(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    uint16_t other = fighter_opponent(fighter);
    for (uint16_t at = object_owner(OBJECTS) == other ? OBJECTS
        : OBJECTS + OBJECT_SIZE; at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (hd_r16(m, at) == 0x008A && !hd_r8(m, at + OB_IMAGE) && !hd_r8(m, at + OB_TIME)) {
            hd_w16(m, beam, 2);
            hd_w16(m, beam + BM_X, hd_r16(m, at + OB_X));
            hd_w16(m, beam + BM_Y, hd_r16(m, at + OB_Y));
            hd_w16(m, beam + BM_SIZE, 0x10);
            return;
        }
    }
}

/* --- États */

/* $20:A478 — S-CPU. État $3C. Pose de début de combat : palette claire à la trame 1, palette de technique à la trame $11,
 * couleur normale à la trame $2E. */
void gohan_state_3c(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
        fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 8));
        if (fighter == PLAYER_1)
            hd_w8(m, fighter + FT_SPRITE_PALETTE, 0);
        else
            hd_w8(m, fighter + FT_SPRITE_PALETTE, 2);
    }
    if (hd_r8(m, fighter + FT_STATE_TIME) == 0x11) {
        fighter_palette_restore(m, fighter);
        fighter_body_palette_load(m, fighter, 0x117);
        if (fighter == PLAYER_1)
            hd_w8(m, fighter + FT_SPRITE_PALETTE, 8);
        else
            hd_w8(m, fighter + FT_SPRITE_PALETTE, 0x0A);
    }
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 0x2E) {
        if (fighter == PLAYER_1)
            hd_w8(m, fighter + FT_SPRITE_PALETTE, 0);
        else
            hd_w8(m, fighter + FT_SPRITE_PALETTE, 2);
    }
    if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u)))
        state_rest(m, fighter);
}

/* $20:A4E3 — S-CPU. État $AA ((R) + B, au sol). Passe derrière l'adversaire dans l'ordre du dessin, fait un pas de 16 pixels
 * en clignotant, puis bondit vers lui à la trame $21. */
void gohan_state_aa(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_draw_behind(m, fighter);
        break;
    case 2:
        fighter_charge_palette(m, fighter);
        break;
    case 4:
        if (!(hd_r8(m, fighter + FT_FACING) & 0x40)) {
            hd_add16(m, fighter + FT_SCREEN_X + 1u, 0x10);
            hd_add16(m, fighter + FT_X_INT, 0x10);
        } else {
            hd_add16(m, fighter + FT_SCREEN_X + 1u, -0x10);
            hd_add16(m, fighter + FT_X_INT, -0x10);
        }
        fighter_palette_restore(m, fighter);
        break;
    case 7:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x21)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 8:
    case 9:
    case 0x0A:
    case 0x0B:
    case 0x0C:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:A5B3 — S-CPU. États $69, $6A, $6B, $6C, $6D, $6E, $6F, $70. Repos animé en vol : l'étape 3 boucle entre les trames 6
 * et $1E ; quand le combattant se met à voler, l'animation saute à sa fin. */
void gohan_state_69(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 4) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE)) {
                if (hd_r8(m, fighter + FT_PHASE) >= 3 && hd_r8(m, fighter + FT_STATE_TIME) >= 0x1E)
                    hd_w8(m, fighter + FT_STATE_TIME, 6);
            } else {
                fighter_set_state(m, fighter, state);
                hd_w8(m, fighter + FT_PHASE, 4);
                hd_w8(m, fighter + FT_PHASE + 1u, 4);
                hd_w8(m, fighter + FT_STATE_TIME, 0x1E);
            }
        }
    }
}

/* $20:A60B — S-CPU. État $82. Vaincu en vol : l'animation reboucle à la trame $10 jusqu'à la fin du fondu. */
void gohan_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 0x10);
}

/* $20:A619 — S-CPU. État $9D (? + X, au sol). Saisie : l'adversaire est tenu 29 trames, puis projeté avec 40 de dégât à la
 * trame $1E. */
void gohan_state_9d(hd_machine *m, uint16_t fighter)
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
        } else if (time >= 0x1E) {
            if (time == 0x1E) {
                fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                    .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280,
                        .speed_y = -0x800, .stun = 4 });
                fighter_sound(m, fighter, 0x32);
                fighter_sound(m, other, 0x30);
            }
            return;
        }
        hd_w16(m, other + FT_SPEED_X, 0);
        hd_w16(m, other + FT_SPEED_Y, 0);
        fighter_pose_opponent_first(m, fighter, 0x20A716);
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x20A6CE);
    }
}

/* $20:A73E — S-CPU. État $A4 (arrière tenu, avant, B, au sol). Charge : 4 pixels par trame entre les trames $11 et $36, avec
 * de la poussière toutes les 5 trames. Un coup porté (bit 7 de +$25 effacé par les collisions) mène à l'état $A5. L'état $CC
 * partage ce code avec l'état $CD pour suite. */
void gohan_state_a4(hd_machine *m, uint16_t fighter)
{
    hd_w8(m, fighter + FT_WORK_0, 0xA5);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x11:
        fighter_forward(m, fighter, 0x400);
        hd_w8(m, fighter + FT_WORK_1, 0);
        break;
    case 0x36:
        fighter_stop_speed(m, fighter);
        break;
    default:
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, hd_r8(m, fighter + FT_WORK_0));
            fighter_attack_start(m, fighter);
        }
        break;
    }
    if (hd_r8(m, fighter + FT_WORK_0) == 0xA5) {
        hd_add8(m, fighter + FT_WORK_1, 1);
        if (hd_r8(m, fighter + FT_SPEED_X + 1u) && hd_r8(m, fighter + FT_WORK_1) == 5) {
            object_dust(m, fighter);
            hd_w8(m, fighter + FT_WORK_1, 0);
        }
    }
}

/* $20:A742 — S-CPU. État $CC (arrière tenu, avant, B, en vol). Entrée en vol de la charge $A4 : la suite est l'état $CD, et
 * aucune poussière n'est créée. */
void gohan_state_cc(hd_machine *m, uint16_t fighter)
{
    hd_w8(m, fighter + FT_WORK_0, 0xCD);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x11:
        fighter_forward(m, fighter, 0x400);
        hd_w8(m, fighter + FT_WORK_1, 0);
        break;
    case 0x36:
        fighter_stop_speed(m, fighter);
        break;
    default:
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, hd_r8(m, fighter + FT_WORK_0));
            fighter_attack_start(m, fighter);
        }
        break;
    }
    if (hd_r8(m, fighter + FT_WORK_0) == 0xA5) {
        hd_add8(m, fighter + FT_WORK_1, 1);
        if (hd_r8(m, fighter + FT_SPEED_X + 1u) && hd_r8(m, fighter + FT_WORK_1) == 5) {
            object_dust(m, fighter);
            hd_w8(m, fighter + FT_WORK_1, 0);
        }
    }
}

/* $20:A7A4 — S-CPU. États $A5, $CD. Suite de la charge : avance de 2 pixels par trame, avec de la poussière au sol
 * seulement. */
void gohan_state_a5(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 1)
        fighter_forward(m, fighter, 0x200);
    if (hd_r8(m, fighter + FT_STATE) == 0xA5) {
        hd_add8(m, fighter + FT_WORK_1, 1);
        if (hd_r8(m, fighter + FT_SPEED_X + 1u) && hd_r8(m, fighter + FT_WORK_1) == 5) {
            object_dust(m, fighter);
            hd_w8(m, fighter + FT_WORK_1, 0);
        }
    }
}

/* $20:A7E4 — S-CPU. État $A6 (bas tenu, haut, B, au sol). Coup sauté : monte en avant à la trame 6 sans pesanteur ordinaire,
 * recule à la trame $16, retombe à partir de la trame $1D. La retenue laissée par state_land décide du demi-tour, comme pour
 * Goku. */
void gohan_state_a6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 0x0D && time < 0x19 && (int16_t)hd_r16(m, fighter + FT_SPEED_Y) < 0)
        hd_add16(m, fighter + FT_SPEED_Y, 0x80);
    if (time == 6) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x300);
        hd_w16(m, fighter + FT_SPEED_Y, -0x700);
    } else {
        if (time != 0x0E) {
            if (time == 0x16) {
                fighter_forward(m, fighter, -0x100);
                return;
            }
            if (time != 0x1E) {
                if (time == 0x1D) {
                    hd_clear8(m, fighter + FT_FLAGS_28, 8);
                } else if (time >= 0x1D) {
                    if (fighter_landed(m, fighter)) {
                        state_land(m, fighter);
                        if (fighter_turn_check(m, fighter, false))
                            fighter_turn_around(m, fighter);
                    }
                }
                return;
            }
        }
        hd_w8(m, fighter + FT_SPEED_X, 0);
        hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
    }
}

/* $20:A877 — S-CPU. États $A7, $CF (arrière tenu, avant, Y, au sol ; arrière tenu, avant, Y, en vol). Suite de coups en
 * avançant de 2 pixels par trame : de nouvelles frappes aux trames $18, $24 et $36, arrêt à la trame $3D. */
void gohan_state_a7(hd_machine *m, uint16_t fighter)
{
    uint8_t time = (uint8_t)(hd_r8(m, fighter + FT_STATE_TIME) | hd_r8(m, fighter + FT_STATE_TIME + 1u));
    if (time) {
        if (time >= 2) {
            if (time == 0x3D)
                fighter_stop_speed(m, fighter);
            else if (time == 0x18 || time == 0x24 || time == 0x36)
                fighter_attack_start(m, fighter);
        } else {
            fighter_forward(m, fighter, 0x200);
            hd_w8(m, fighter + FT_WORK_1, 0);
        }
    } else {
        state_rest(m, fighter);
    }
    if (hd_r8(m, fighter + FT_STATE) == 0xA7) {
        hd_add8(m, fighter + FT_WORK_1, 1);
        if (hd_r8(m, fighter + FT_SPEED_X + 1u) && hd_r8(m, fighter + FT_WORK_1) == 7) {
            object_dust(m, fighter);
            hd_w8(m, fighter + FT_WORK_1, 0);
        }
    }
}

/* $20:A8D9 — S-CPU. État $A8 (avant, bas, B, en l'air). Plonge en diagonale à la trame $15. Un coup porté saisit
 * l'adversaire (état $A9) ; s'il est en garde (états $0D à $10), le combattant est seulement repoussé. */
void gohan_state_a8(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 2:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x15) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_set8(m, fighter + FT_FLAGS_28, 8);
            fighter_forward(m, fighter, 0x580);
            hd_w16(m, fighter + FT_SPEED_Y, 0x580);
        }
        if (!hd_r8(m, fighter + FT_WORK_0) && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            hd_add8(m, fighter + FT_WORK_0, 1);
            uint8_t other_state = hd_r8(m, other + FT_STATE);
            if (other_state != 0x10 && other_state != 0x0F && other_state != 0x0E && other_state != 0x0D) {
                if (!(hd_r8(m, other + FT_FLAGS_25) & 4)) {
                    hd_clear8(m, fighter + FT_FLAGS_25, 8);
                    fighter_beam_end(m, other);
                    fighter_set_state(m, other, 0x30);
                    fighter_stop(m, other);
                    fighter_set_state(m, fighter, 0xA9);
                    fighter_stop(m, fighter);
                }
                return;
            }
            fighter_push_away(m, fighter);
            return;
        }
        if (fighter_landed(m, fighter)) {
            hd_w8(m, fighter + FT_STATE_TIME, 0x34);
            fighter_stop_speed(m, fighter);
        }
        break;
    case 3:
    case 4:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:A9C0 — S-CPU. État $A9. Suite de l'état $A8 : l'adversaire est tenu pendant l'animation, puis projeté avec 32 de
 * dégât. */
void gohan_state_a9(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
        fighter_ignore_hit(m, fighter);
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        fighter_stop(m, other);
        hd_set8(m, other + FT_FLAGS_28, 8);
    }
    hd_w16(m, other + FT_SPEED_X, 0);
    hd_w16(m, other + FT_SPEED_Y, 0);
    fighter_pose_opponent(m, fighter, hd_r16(m, other + FT_SCREEN_Y + 1u) >= 0xC8 ? 0x20AA72 : 0x20AA86);
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_push_away(m, fighter);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x20, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 4 });
    }
}

/* $20:AF4A — S-CPU. États $AC, $D3 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Kamehameha, comme $20:8447 ; seul le point de départ du rayon change. */
void gohan_state_ac(hd_machine *m, uint16_t fighter)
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
        beam_place(m, fighter, 0xFFF0);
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

/* $20:B065 — S-CPU. État $C1 (B en vol). Avance de 4 pixels par trame entre les trames 1 et $23. */
void gohan_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x23:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:B095 — S-CPU. État $C2 (haut + Y en vol). Monte de 4 pixels par trame entre les trames 8 et $1C. */
void gohan_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x1C:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:B0BA — S-CPU. État $C3 (bas + B en vol). Descend de 4 pixels par trame entre les trames $0C et $2C. */
void gohan_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        break;
    case 0x2C:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:B0DF — S-CPU. État $C9 (avant, arrière, avant, X, en vol). Avance de 2 pixels par trame entre les trames $0C et $12. */
void gohan_state_c9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x12:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:B10F — S-CPU. État $CA (bas, bas-arrière, arrière, X, en vol). Avance en descendant entre les trames $10 et $24. */
void gohan_state_ca(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x10:
        fighter_forward(m, fighter, 0x180);
        hd_w16(m, fighter + FT_SPEED_Y, 0x300);
        break;
    case 0x24:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:B144 — S-CPU. États $A2, $CB (avant + Y, au sol ; avant + Y, en vol). Avance de 3 pixels par trame entre les trames 1
 * et $18. */
void gohan_state_a2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x18:
        fighter_stop_speed(m, fighter);
        break;
    case 1:
        fighter_forward(m, fighter, 0x300);
        break;
    }
}

/* $20:B174 — S-CPU. État $CE (bas tenu, haut, B, en vol). Version en vol de l'état $A6. */
void gohan_state_ce(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time >= 6 && time < 0x13 && (int16_t)hd_r16(m, fighter + FT_SPEED_Y) < 0)
            hd_add16(m, fighter + FT_SPEED_Y, 0x80);
        if (time == 6) {
            fighter_forward(m, fighter, 0x300);
            hd_w16(m, fighter + FT_SPEED_Y, -0x700);
        } else {
            if (time != 9) {
                if (time == 0x0C) {
                    fighter_forward(m, fighter, -0x100);
                    return;
                }
                if (time != 0x11)
                    return;
            }
            hd_w8(m, fighter + FT_SPEED_X, 0);
            hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
        }
    }
}

/* $20:B1E3 — S-CPU. État $D0 (avant, bas, B, en vol). Plonge en diagonale à la trame $14. Un coup porté saisit l'adversaire
 * (état $D1) ; s'il est en garde (états $72 et $73), le combattant recule par l'état $D6. */
void gohan_state_d0(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time < 0x26) {
            if (time == 0x14) {
                hd_w8(m, fighter + FT_WORK_0, 0);
                fighter_forward(m, fighter, 0x580);
                hd_w16(m, fighter + FT_SPEED_Y, 0x580);
                return;
            }
            if (time < 0x14)
                return;
            if (hd_r8(m, fighter + FT_WORK_0) || (hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                if (fighter_landed_in_flight(m, fighter))
                    state_rest(m, fighter);
                return;
            }
            hd_add8(m, fighter + FT_WORK_0, 1);
            uint8_t other_state = hd_r8(m, other + FT_STATE);
            if (other_state != 0x72 && other_state != 0x73) {
                if (!(hd_r8(m, other + FT_FLAGS_25) & 4)) {
                    hd_clear8(m, fighter + FT_FLAGS_25, 8);
                    fighter_beam_end(m, other);
                    fighter_set_state(m, other, 0x30);
                    fighter_stop(m, other);
                    fighter_set_state(m, fighter, 0xD1);
                    fighter_stop(m, fighter);
                }
                return;
            }
            fighter_set_state(m, fighter, 0xD6);
        }
        fighter_stop_speed(m, fighter);
    }
}

/* $20:B280 — S-CPU. État $D1. Suite de l'état $D0 : l'adversaire est tenu, puis projeté avec 32 de dégât, et le combattant
 * recule par l'état $D6. */
void gohan_state_d1(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x20, .state = 0x75, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = 0, .stun = 4 });
        fighter_set_state(m, fighter, 0xD6);
    } else if (time == 1) {
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        fighter_stop(m, other);
    }
}

/* $20:B2CE — S-CPU. État $D6. Recul en montant, puis retour au repos. */
void gohan_state_d6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 1) {
        fighter_forward(m, fighter, -0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x100);
    }
}

/* $20:B315 — S-CPU. États $D4, $D5 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile,
 * créé par l'animation ; l'état devient $D5 si l'adversaire est plus bas, pour viser vers le bas. */
void gohan_state_d4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_w8(m, fighter + FT_WORK_0, 0);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD5);
    } else if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        state_rest(m, fighter);
    }
}

/* $20:B357 — S-CPU. État $A1 (bas, bas-arrière, arrière, X, au sol). Saute en avant à la trame $0C et redevient libre au sol
 * à partir de la trame $1C. */
void gohan_state_a1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 0x1C) {
        if (fighter_landed(m, fighter))
            state_land(m, fighter);
    } else if (time == 0x0C) {
        fighter_forward(m, fighter, 0x100);
        hd_w16(m, fighter + FT_SPEED_Y, -0x600);
    }
}

/* $20:B38C — S-CPU. État $AE (avant, bas-avant, bas, bas-arrière, arrière, avant, B, au sol). Suite de huit coups, aux
 * trames $18 à $88, en avançant de 3 pixels par trame ; des barrières de lumière s'élargissent entre eux. À partir de la
 * trame $89 vient le coup sauté de l'état $A6. Le corps change de couleur toutes les 4 trames au début, selon la table
 * $20:B417. */
void gohan_state_ae(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_27, 0x20);
        fighter_forward(m, fighter, 0x300);
        hd_w8(m, fighter + FT_WORK_0, 1);
        hd_w8(m, fighter + FT_WORK_1, 0);
        hd_w8(m, fighter + FT_WORK_2, 0);
        hd_w8(m, fighter + FT_WORK_7, 0);
        hd_w8(m, fighter + FT_WORK_4, 0);
        hd_w8(m, fighter + FT_WORK_5, 0);
    } else if (time < 0x89) {
        if (time == 0x18 || time == 0x2A || time == 0x36 || time == 0x48 || time == 0x54 || time == 0x60 || time == 0x78 ||
            time == 0x88) {
            fighter_attack_start(m, fighter);
        } else {
            if (hd_r8(m, beam)) {
                uint8_t size = (uint8_t)(hd_r8(m, beam + BM_SIZE) + 2);
                hd_w8(m, beam + BM_SIZE, size);
                if (size >= 0x20) {
                    hd_w8(m, beam, 0);
                    hd_w8(m, fighter + FT_WORK_7, 0);
                }
            }
            barrier_burst(m, fighter);
        }
    } else {
        barrier_step(m, fighter);
        uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
        if (time2 >= 0x96 && time2 < 0xA2 && (int16_t)hd_r16(m, fighter + FT_SPEED_Y) < 0)
            hd_add16(m, fighter + FT_SPEED_Y, 0x80);
        switch (time2) {
        case 0x8F:
            hd_set8(m, fighter + FT_FLAGS_28, 8);
            fighter_forward(m, fighter, 0x300);
            hd_w16(m, fighter + FT_SPEED_Y, -0x700);
            hd_add8(m, fighter + FT_WORK_7, 1);
            break;
        case 0x91:
            fighter_sound(m, fighter_opponent(fighter), 0x3A);
            break;
        case 0x97:
            hd_w8(m, fighter + FT_SPEED_X, 0);
            hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
            break;
        case 0x9F: {
            fighter_forward(m, fighter, -0x100);
            break;
        }
        default:
            if (time2 == 0xA7) {
                hd_w8(m, fighter + FT_SPEED_X, 0);
                hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
            } else if (time2 == 0xA6) {
                hd_clear8(m, fighter + FT_FLAGS_28, 8);
            } else if (time2 >= 0xA6) {
                if (fighter_landed(m, fighter)) {
                    state_land(m, fighter);
                    if (fighter_turn_check(m, fighter, false))
                        fighter_turn_around(m, fighter);
                }
            }
            break;
        }
    }
    if (hd_r8(m, fighter + FT_WORK_0)) {
        hd_add8(m, fighter + FT_WORK_2, 1);
        uint16_t value3;
        if (hd_r8(m, fighter + FT_WORK_2) < 4) {
            value3 = fighter != PLAYER_1 ? hd_r16(m, 0x20B421u + hd_r8(m, fighter + FT_WORK_1) * 2u)
                : hd_r16(m, 0x20B417u + hd_r8(m, fighter + FT_WORK_1) * 2u);
        } else {
            hd_w8(m, fighter + FT_WORK_2, 0);
            hd_add8(m, fighter + FT_WORK_1, 1);
            uint8_t work = hd_r8(m, fighter + FT_WORK_1);
            if (work >= 5) {
                hd_w8(m, fighter + FT_WORK_0, 0);
                value3 = hd_r16(m, fighter + FT_PALETTE);
            } else {
                value3 = fighter != PLAYER_1 ? hd_r16(m, 0x20B421u + work * 2u) : hd_r16(m, 0x20B417u + work * 2u);
            }
        }
        fighter_palette_load(m, fighter, value3);
    }
}
