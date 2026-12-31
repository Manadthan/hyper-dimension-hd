/* États propres à Goku. Dans les manipulations, le personnage regarde à droite. */
#include "characters.h"
#include "damage.h"
#include "entries.h"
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

/* --- Outils */

/* $20:8F22 — S-CPU. Pendant l'image $A0, la boule grossit d'un point par trame, jusqu'à $3F, et sa palette est rechargée. */
static void wave_brighten(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    if (hd_r8(m, fighter + FT_IMAGE) == 0xA0) {
        palette_load(m, 0x118, 0x1C0);
        hd_set8(m, G_TRANSFERS, 0x80);
        uint8_t size = hd_r8(m, beam + BM_SIZE);
        if ((uint8_t)(size + 1) < 0x40)
            hd_w8(m, beam + BM_SIZE, size + 1);
    }
}

/* $20:8F5E — S-CPU. Taille de la boule tenue, qui change à chaque trame selon la table $20:8F7D. */
static void ball_flicker(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_WORK_C))
        hd_w8(m, beam_of(fighter) + BM_SIZE, hd_r8(m, 0x208F7Du + (hd_r8(m, fighter + FT_STATE_TIME) & 0x0F)));
}

/* $20:8F8D — S-CPU. Une fumée derrière l'adversaire projeté, toutes les 4 trames pendant 32 trames. L'original ne vérifie pas
 * qu'une place est libre. */
static void wave_trail(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (hd_r8(m, fighter + FT_WORK_D)) {
        hd_add8(m, fighter + FT_WORK_D, 1);
        if (!(hd_r8(m, fighter + FT_WORK_D) & 3)) {
            uint16_t other_y = hd_r16(m, other + FT_Y_INT);
            uint16_t object = object_free_slot_or_end(m, fighter);
            object_spawn_over(m, object, 0x02CA, hd_r16(m, other + FT_X_INT), other_y - 0x1C);
            hd_w8(m, object + OB_SPEED_Y, 0);
        }
    }
    if (hd_r8(m, fighter + FT_WORK_D) >= 0x20)
        hd_w8(m, fighter + FT_WORK_D, 0);
}

/* $20:8CCE — S-CPU. L'adversaire projeté retombe, rebondit deux fois en secouant l'image, puis reste au sol. */
static void victim_bounce(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    switch (hd_r8(m, fighter + FT_WORK_0)) {
    case 1:
        if (!(hd_r8(m, other + FT_SPEED_Y + 1u) & 0x80))
            hd_add8(m, fighter + FT_WORK_0, 1);
        break;
    case 2:
        if (fighter_landed(m, other)) {
            object_dust(m, other);
            fighter_sound(m, other, 0x0D);
            hd_w16(m, other + FT_SPEED_Y, -0x300);
            hd_w8(m, G_SHAKE, 8);
            hd_w8(m, 0xE4, 0x82);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 3:
        if (!(hd_r8(m, other + FT_SPEED_Y + 1u) & 0x80) && hd_r8(m, other + FT_Y_INT) >= 0xC8) {
            object_dust(m, other);
            fighter_sound(m, other, 0x0D);
            hd_w16(m, other + FT_SPEED_Y, -0x180);
            hd_w8(m, G_SHAKE, 8);
            hd_w8(m, 0xE4, 0x81);
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
        break;
    case 4:
        if (!(hd_r8(m, other + FT_SPEED_Y + 1u) & 0x80) && hd_r8(m, other + FT_Y_INT) >= 0xC8) {
            object_dust(m, other);
            fighter_sound(m, other, 0x0D);
            fighter_stop(m, other);
            hd_clear8(m, other + FT_FLAGS_26, 0x80);
            hd_w8(m, G_SHAKE, 8);
            hd_w8(m, 0xE4, 0x80);
            hd_w8(m, fighter + FT_WORK_0, 0);
        }
        break;
    }
}

/* $20:8D93 — S-CPU. Boule lancée : visée, vol vers le sol, explosion, bande de lumière qui emplit l'image, puis dégât de 118. */
static void ball_step(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_WORK_1)) {
    case 1:
        hd_w16(m, fighter + FT_WORK_2, (uint16_t)(hd_r16(m, fighter + FT_WORK_2) * 2u));
        hd_w16(m, fighter + FT_WORK_2, (uint16_t)(hd_r16(m, fighter + FT_WORK_2) * 2u));
        hd_w16(m, fighter + FT_WORK_4, (uint16_t)(hd_r16(m, fighter + FT_WORK_4) * 2u));
        hd_w16(m, fighter + FT_WORK_4, (uint16_t)(hd_r16(m, fighter + FT_WORK_4) * 2u));
        hd_add8(m, fighter + FT_WORK_1, 1);
        break;
    case 2: {
        hd_add8(m, fighter + FT_STATE_TIME, -1);
        uint16_t work = hd_r16(m, fighter + FT_WORK_6);
        uint16_t work2 = hd_r16(m, fighter + FT_WORK_2);
        hd_w16(m, fighter + FT_WORK_6, work + work2);
        hd_w8(m, fighter + FT_WORK_8, (uint8_t)(hd_r8(m, fighter + FT_WORK_8) + ((hd_r8(m,
            fighter + FT_FACING) & 0x40) ? 0xFF : 0) + (work + work2 > 0xFFFF)));
        uint16_t work3 = hd_r16(m, fighter + FT_WORK_9);
        uint16_t work4 = hd_r16(m, fighter + FT_WORK_4);
        hd_w16(m, fighter + FT_WORK_9, work3 + work4);
        hd_w8(m, fighter + FT_WORK_B, (uint8_t)(hd_r8(m, fighter + FT_WORK_B) + (work3 + work4 > 0xFFFF)));
        uint16_t value;
        if (fighter == PLAYER_1) {
            hd_w16(m, I_BEAM_1 + BM_SIZE, hd_r8(m, 0x208E63u + (hd_r8(m, fighter + FT_STATE_TIME) & 3)));
            hd_w16(m, I_BEAM_1 + BM_X, hd_r16(m, fighter + FT_WORK_7));
            uint16_t work5 = hd_r16(m, fighter + FT_WORK_A);
            hd_w16(m, I_BEAM_1 + BM_Y, work5);
            value = work5;
        } else {
            hd_w16(m, I_BEAM_2 + BM_SIZE, hd_r8(m, 0x208E63u + (hd_r8(m, fighter + FT_STATE_TIME) & 3)));
            hd_w16(m, I_BEAM_2 + BM_X, hd_r16(m, fighter + FT_WORK_7));
            uint16_t work6 = hd_r16(m, fighter + FT_WORK_A);
            hd_w16(m, I_BEAM_2 + BM_Y, work6);
            value = work6;
        }
        if (value >= 0xC8) {
            hd_w16(m, G_SHAKE, 0x20);
            hd_w16(m, 0xE4, 0x82);
            hd_w16(m, fighter + FT_STATE_TIME, 0x1C6);
            hd_add8(m, fighter + FT_WORK_1, 1);
            hd_w8(m, beam_of(fighter), 5);
        }
        break;
    }
    case 3:
        if (fighter == PLAYER_1) {
            uint8_t value2 = (uint8_t)(hd_r8(m, I_BEAM_1 + BM_SIZE) + 2);
            hd_w8(m, I_BEAM_1 + BM_SIZE, value2);
            if (value2 < 0x70)
                return;
        } else {
            uint8_t value3 = (uint8_t)(hd_r8(m, I_BEAM_2 + BM_SIZE) + 2);
            hd_w8(m, I_BEAM_2 + BM_SIZE, value3);
            if (value3 < 0x70)
                return;
        }
        hd_add8(m, fighter + FT_WORK_1, 1);
        hd_w8(m, I_BEAM_1, 0);
        hd_w8(m, I_BEAM_2, 0);
        break;
    case 4:
        screen_beam_start(m, fighter);
        hd_add8(m, fighter + FT_WORK_1, 1);
        hd_w8(m, G_SHAKE, 0x20);
        hd_w8(m, 0xE4, 0x81);
        break;
    case 5:
        fighter_hover_step(m, fighter);
        if (screen_beam_grow(m, fighter)) {
            hd_w8(m, G_FIGHT_STEP, 0x24);
            hd_add8(m, fighter + FT_WORK_1, 1);
            hd_w16(m, fighter + FT_WORK_E, 0x3C);
            hd_w8(m, G_SHAKE, 0x40);
            hd_w8(m, 0xE4, 0x83);
        }
        break;
    case 6:
        hd_add16(m, fighter + FT_WORK_E, -1);
        if (!hd_r16(m, fighter + FT_WORK_E)) {
            hd_w8(m, G_FIGHT_STEP, 0x21);
            hd_w8(m, I_BEAM_1, 0);
            hd_w8(m, I_BEAM_2, 0);
            hd_w8(m, G_FIGHT_STEP, 0x22);
            hd_w8(m, fighter + FT_WORK_1, 0);
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0x76, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x20, .speed_y = -0x400,
                    .stun = 0 });
            fighter_sound(m, fighter_opponent(fighter), 0x30);
        } else {
            screen_sparks(m, fighter);
        }
        break;
    }
}

/* --- États */

/* $20:8058 — S-CPU. État $3C. Pose de début de combat : palette et tuiles de technique, puis souffle toutes les 8 trames. */
void goku_state_3c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x51, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_body_palette_load(m, fighter, 0x118);
    } else if (time >= 0x41 && !(hd_r8(m, G_FRAME) & 7)) {
        fighter_sound(m, fighter, 0x19);
    }
}

/* $20:8097 — S-CPU. État $3F. Pose de victoire : palette et tuiles de technique, puis souffle toutes les 8 trames. */
void goku_state_3f(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        fighter_extra_graphics_load(m, fighter, 0x51, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_body_palette_load(m, fighter, 0x118);
    } else if (time >= 0x16 && !(hd_r8(m, G_FRAME) & 7)) {
        fighter_sound(m, fighter, 0x19);
    }
}

/* $20:80D6 — S-CPU. État $3E. Attente jusqu'au fondu : l'animation reboucle à la trame $3D. */
void goku_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        hd_w8(m, fighter + FT_STATE_TIME, 0x3D);
    } else if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x51, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_extra_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0x130));
    }
}

/* $20:8116 — S-CPU. État $AB (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki)). Lance un projectile, créé
 * par l'animation. */
void goku_state_ab(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 2)
        fighter_extra_graphics_load(m, fighter, 0x51, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
}

/* $20:813C — S-CPU. États $D4, $D5 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile,
 * créé par l'animation ; l'état devient $D5 si l'adversaire est plus bas, pour viser vers le bas. */
void goku_state_d4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x51, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
    } else if (time == 1) {
        hd_w8(m, fighter + FT_WORK_0, 0);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD5);
    } else if (!(time | hd_r8(m, fighter + FT_STATE_TIME + 1u))) {
        state_rest(m, fighter);
    }
}

/* $20:81E3 — S-CPU. État $9D (? + X, au sol). Saisie : 40 de dégât à la trame $14 et l'adversaire part en arrière. Pour le
 * placer, l'original avance l'étape d'un cran le temps d'un appel. */
void goku_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        hd_set8(m, fighter + FT_FLAGS_27, 2);
        break;
    case 1:
        fighter_palette_restore(m, other);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        fighter_ignore_hit(m, fighter);
        break;
    case 0x14:
        hd_add8(m, fighter + FT_PHASE, 1);
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x2082A5);
        hd_add8(m, fighter + FT_PHASE, -1);
        fighter_sound(m, other, 0x30);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING) ^ 0x40, .speed_x = 0x280,
                .speed_y = -0x800, .stun = 3 });
        return;
    case 0x15:
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING));
        break;
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0x2082A5);
}

/* $20:8358 — S-CPU. État $A0 (avant, arrière, avant, X, au sol). Avance d'un demi-pixel par trame entre les trames $0C et
 * $1E. */
void goku_state_a0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x80);
        break;
    case 0x1E:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:83BB — S-CPU. État $A8 ((R) + B, au sol). Passe derrière l'adversaire dans l'ordre du dessin, puis bondit vers lui à
 * la trame $1C. */
void goku_state_a8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_draw_behind(m, fighter);
        break;
    case 2:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x1C)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 3:
    case 4:
    case 5:
    case 6:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:8447 — S-CPU. États $AA, $D3 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Technique au rayon chargé (le Kamehameha). Tant que A reste tenu la charge continue : relâché avant la trame $14
 * le rayon est court (+$F0 = 1), avant $24 moyen (2), sinon long (0) ; les rangs +$6E et +$6F font choisir à l'animation le
 * projectile de cette taille. L'état attend ensuite la fin de ce projectile ($13, $14 ou $15 de la famille $0A). */
void goku_state_aa(hd_machine *m, uint16_t fighter)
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
        beam_place(m, fighter, 0xFFF6);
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

/* $20:8530 — S-CPU. États $9C, $CC (arrière, bas, bas-arrière, Y, au sol ; arrière, bas, bas-arrière, Y, en vol). Traverse
 * l'écran vers l'avant, 16 pixels par trame de la trame $13 à la trame $1A. */
void goku_state_9c(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x13:
        fighter_forward(m, fighter, 0x1000);
        break;
    case 0x1A:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:8560 — S-CPU. États $9E, $CD (arrière, bas, bas-arrière, B, au sol ; arrière, bas, bas-arrière, B, en vol). Traverse
 * l'écran à reculons, 16 pixels par trame de la trame $13 à la trame $1A. */
void goku_state_9e(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x13:
        fighter_forward(m, fighter, -0x1000);
        break;
    case 0x1A:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:8590 — S-CPU. États $A2, $CB (avant + B, au sol ; avant + B, en vol). Avance à la trame $16, frappe et s'arrête à la
 * trame $1A, puis avance encore entre $20 et $32. */
void goku_state_a2(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 0x16) {
        fighter_forward(m, fighter, 0x200);
    } else {
        if (time == 0x1A) {
            fighter_attack_start(m, fighter);
        } else if (time == 0x20) {
            fighter_forward(m, fighter, 0x100);
            return;
        } else if (time != 0x32) {
            return;
        }
        fighter_stop(m, fighter);
    }
}

/* $20:85E2 — S-CPU. État $A4 (avant, bas, bas-avant, B, au sol). Coup sauté : frappe aux trames $0A et $10, monte à partir
 * de la trame $10 sans pesanteur ordinaire, puis retombe. Le demi-tour est demandé avec la retenue laissée par state_land,
 * nulle ici : l'état $41 remplace l'atterrissage. */
void goku_state_a4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 0x18 && time < 0x2A && (int16_t)hd_r16(m, fighter + FT_SPEED_Y) < 0)
        hd_add16(m, fighter + FT_SPEED_Y, 0x80);
    if (time == 0x10) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x100);
        hd_w16(m, fighter + FT_SPEED_Y, -0x700);
    } else if (time == 0x2A) {
        hd_w8(m, fighter + FT_SPEED_Y, 1);
        hd_clear8(m, fighter + FT_FLAGS_28, 8);
        hd_w8(m, fighter + FT_SPEED_X, 0);
        hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
    } else if (time >= 0x2A) {
        if (fighter_landed(m, fighter)) {
            state_land(m, fighter);
            if (fighter_turn_check(m, fighter, false))
                fighter_turn_around(m, fighter);
        }
    }
    uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
    if (time2 == 0x0A || time2 == 0x10)
        fighter_attack_start(m, fighter);
}

/* $20:8663 — S-CPU. États $A5, $CF (arrière, bas-arrière, bas, bas-avant, avant, B, au sol ; arrière, bas-arrière, bas,
 * bas-avant, avant, B, en vol). Quatre coups en avançant, aux trames $1A, $30 et $46 après le premier ; la vitesse alterne
 * entre 2,4 et 1,25 pixels par trame. */
void goku_state_a5(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0E:
    case 0x1A:
    case 0x30:
    case 0x46:
        fighter_forward(m, fighter, 0x260);
        break;
    case 0x12:
    case 0x20:
    case 0x36:
    case 0x4C:
        fighter_forward(m, fighter, 0x140);
        break;
    }
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 0x1A || time == 0x30 || time == 0x46)
        fighter_attack_start(m, fighter);
}

/* $20:86CF — S-CPU. État $A6 (bas, bas-arrière, arrière, B, au sol). Saute à la trame 8, accélère à la trame $10, frappe à
 * la trame $20. */
void goku_state_a6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 8) {
        switch (time) {
        case 8:
            hd_w8(m, fighter + FT_SPEED_Y + 1u, -7);
            hd_w8(m, fighter + FT_SPEED_Y, 0);
            break;
        case 0x10:
            fighter_forward(m, fighter, 0x400);
            return;
        case 0x20:
            fighter_attack_start(m, fighter);
            break;
        default:
            if (fighter_landed(m, fighter))
                state_land(m, fighter);
            return;
            break;
        }
        fighter_forward(m, fighter, 0x200);
    }
}

/* $20:8727 — S-CPU. État $A7 (bas, bas-avant, avant, Y, au sol). Glisse de 2 pixels par trame en soulevant de la poussière,
 * de la trame 6 à la trame $2C ; frappe à la trame $20. */
void goku_state_a7(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 6) {
        fighter_forward(m, fighter, 0x200);
    } else if (time < 0x2C) {
        if (!(hd_r8(m, G_FRAME) & 3))
            object_dust(m, fighter);
    } else if (time == 0x2C) {
        fighter_stop(m, fighter);
    }
    if (hd_r8(m, fighter + FT_STATE_TIME) == 0x20)
        fighter_attack_start(m, fighter);
}

/* $20:8771 — S-CPU. État $AC (avant, bas, B, en l'air). Plonge en diagonale à partir de la trame $10. Un coup porté (bit 7
 * de +$25 effacé par les collisions) mène à l'état $B1. */
void goku_state_ac(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time != 0x10) {
        if (time < 0x10)
            return;
        if (time >= 0x10) {
            if (!fighter_landed(m, fighter)) {
                if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                    fighter_set_state(m, fighter, 0xB1);
                    fighter_stop_speed(m, fighter);
                }
            } else {
                state_land(m, fighter);
            }
            return;
        }
    }
    hd_set8(m, fighter + FT_FLAGS_28, 8);
    fighter_forward(m, fighter, 0x580);
    hd_w16(m, fighter + FT_SPEED_Y, 0x580);
}

/* $20:87BC — S-CPU. État $B1. Recul après le coup plongeant : rebondit en arrière, puis retombe. */
void goku_state_b1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_clear8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, -0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x700);
    } else if (time == 0x18) {
        hd_w8(m, fighter + FT_SPEED_X + 1u, 0);
        hd_w8(m, fighter + FT_SPEED_X, 0);
    } else {
        if (time >= 0x18 && fighter_landed(m, fighter))
            state_land(m, fighter);
    }
}

/* $20:87FF — S-CPU. État $C8 (bas, bas-avant, avant, X, en vol). Avance en montant à partir de la trame 8. */
void goku_state_c8(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 8) {
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x200);
    }
}

/* $20:882A — S-CPU. État $C9 (avant, arrière, avant, X, en vol). Avance de 1,33 pixel par trame entre les trames $0C et $1E. */
void goku_state_c9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x155);
        break;
    case 0x1E:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:885C — S-CPU. État $CA (bas, bas-arrière, arrière, X, en vol). Avance de 2 pixels par trame entre les trames 8 et $14. */
void goku_state_ca(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x14:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:888E — S-CPU. État $CE (avant, bas, bas-avant, B, en vol). Version en vol de l'état $A4. */
void goku_state_ce(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time >= 0x17) {
            if (time == 0x2A) {
                fighter_stop(m, fighter);
                return;
            }
            if (time < 0x2A && (int16_t)hd_r16(m, fighter + FT_SPEED_Y) < 0)
                hd_add16(m, fighter + FT_SPEED_Y, 0x80);
        }
        if (time == 0x10) {
            fighter_forward(m, fighter, 0x100);
            hd_w16(m, fighter + FT_SPEED_Y, -0x700);
        }
        if (time != 0x0A && time != 0x10)
            return;
        fighter_attack_start(m, fighter);
    }
}

/* $20:88EB — S-CPU. État $D0 (bas, bas-arrière, arrière, B, en vol). Avance en montant, frappe à la trame $20, puis
 * ralentit. */
void goku_state_d0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, -0x200);
        break;
    case 0x20:
        fighter_attack_start(m, fighter);
        break;
    case 0x28:
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x100);
        break;
    }
}

/* $20:8943 — S-CPU. État $D1 (avant, bas, B, en vol). Plonge en diagonale de la trame $10 à la trame $1B ; atteindre le bas
 * du décor fait sauter à la trame $2B. */
void goku_state_d1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 0x10) {
        fighter_forward(m, fighter, 0x580);
        hd_w16(m, fighter + FT_SPEED_Y, 0x580);
    } else if (time >= 0x10) {
        if (time == 0x1B) {
            fighter_stop(m, fighter);
        } else {
            if (time < 0x1B && fighter_landed_in_flight(m, fighter))
                hd_w8(m, fighter + FT_STATE_TIME, 0x2B);
        }
    }
}

/* $20:8988 — S-CPU. État $AD (arrière, bas-arrière, bas, bas-avant, avant, haut-avant, Y, au sol). Téléportation : à l'étape
 * $0C, rejoint l'adversaire à 16 pixels par trame et s'arrête à 40 pixels de lui. S'il est touché à l'étape $11, il est
 * saisi et l'état $AE commence. */
void goku_state_ad(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
    uint8_t phase = hd_r8(m, fighter + FT_PHASE);
    if (phase == 0x0C) {
        uint16_t value = hd_r16(m, fighter + FT_SCREEN_X + 1u);
        uint16_t value2 = hd_r16(m, other + FT_SCREEN_X + 1u);
        uint16_t value3 = (uint16_t)(value - value2);
        if ((int16_t)(value3) >= 0) {
            if (value3 < 0x28) {
                hd_w16(m, fighter + FT_SCREEN_X + 1u, value2 + 0x28);
                hd_w8(m, fighter + FT_STATE_TIME, 0x80);
                hd_add8(m, fighter + FT_PHASE, 1);
                fighter_stop(m, fighter);
            } else {
                hd_w16(m, fighter + FT_SPEED_X, -0x1000);
            }
        } else if (value3 >= 0xFFD8) {
            hd_w16(m, fighter + FT_SCREEN_X + 1u, value2 - 0x28);
            hd_w8(m, fighter + FT_STATE_TIME, 0x80);
            hd_add8(m, fighter + FT_PHASE, 1);
            fighter_stop(m, fighter);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, 0x1000);
        }
    } else if (phase == 0x11 && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
        hd_clear8(m, fighter + FT_FLAGS_25, 8);
        fighter_beam_end(m, other);
        fighter_set_state(m, other, 0x30);
        fighter_stop(m, other);
        fighter_draw_behind(m, other);
        fighter_set_state(m, fighter, 0xAE);
    }
    if (hd_r8(m, fighter + FT_STATE_TIME) < 0x24 && !(hd_r8(m, G_FRAME) & 7))
        fighter_sound(m, fighter, 0x19);
}

/* $20:8A29 — S-CPU. État $AE. Suite de l'état $AD, sur un compteur de 16 bits : l'adversaire est tenu, projeté à la trame
 * $112, puis frappé par une boule de lumière lancée vers lui à la trame $18A ; l'état se termine à la trame $24E par une
 * chute. +$F0 : rebonds de l'adversaire ; +$F1 : étape de la boule ; +$FC : la boule scintille ; +$FD : fumée. */
void goku_state_ae(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    switch (hd_r16(m, fighter + FT_STATE_TIME)) {
    case 1:
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x208AE3);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        fighter_stop(m, other);
        fighter_beam_end(m, other);
        fighter_palette_restore(m, other);
        fighter_set_state(m, other, 0x30);
        fighter_stop(m, other);
        hd_w16(m, other + FT_SPEED_X, 0);
        hd_w16(m, other + FT_SPEED_Y, 0);
        fighter_pose_opponent(m, fighter, hd_r16(m, other + FT_SCREEN_Y + 1u) >= 0xC8 ? 0x208C7E : 0x208C92);
        hd_w8(m, fighter + FT_WORK_0, 0);
        hd_w8(m, fighter + FT_WORK_1, 0);
        hd_w8(m, fighter + FT_WORK_C, 0);
        hd_w8(m, fighter + FT_WORK_D, 0);
        break;
    case 2:
        fighter_set_state(m, other, 0x47);
        fighter_extra_graphics_load(m, fighter, 0x51, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    case 0xC8:
        hd_w8(m, G_FIGHT_STEP, 0x1C);
        hd_add8(m, fighter + FT_WORK_C, 1);
        break;
    case 0x112:
        hd_w8(m, G_FIGHT_STEP, 0x1F);
        hd_add8(m, fighter + FT_WORK_0, 1);
        hd_w8(m, fighter + FT_WORK_C, 0);
        hd_add8(m, fighter + FT_WORK_D, 1);
        hd_w8(m, I_BEAM_1, 0);
        hd_w8(m, I_BEAM_2, 0);
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        fighter_forward(m, fighter, 0x100);
        hd_w16(m, fighter + FT_SPEED_Y, -0x700);
        fighter_sound(m, other, 0x30);
        hd_w8(m, other + FT_SPEED_Y + 1u, -8);
        hd_set8(m, other + FT_FLAGS_26, 0x80);
        hd_w8(m, other + FT_SPEED_X + 1u, (hd_r8(m, other + FT_FACING) & 0x40) ? 3 : -3);
        hd_w8(m, I_FREEZE, 0x8A);
        break;
    case 0x12C:
        fighter_stop(m, fighter);
        break;
    case 0x18A:
        if (fighter == PLAYER_1) {
            uint16_t value = hd_r16(m, I_BEAM_1 + BM_X);
            hd_w16(m, fighter + FT_WORK_7, value);
            uint16_t value2 = hd_r16(m, I_BEAM_1 + BM_Y);
            hd_w16(m, fighter + FT_WORK_A, value2);
        } else {
            uint16_t value3 = hd_r16(m, I_BEAM_2 + BM_X);
            hd_w16(m, fighter + FT_WORK_7, value3);
            uint16_t value4 = hd_r16(m, I_BEAM_2 + BM_Y);
            hd_w16(m, fighter + FT_WORK_A, value4);
        }
        uint16_t x, y;
        direction_vector(m, direction_between(m, hd_r16(m, fighter + FT_WORK_7), hd_r16(m, fighter + FT_WORK_A), hd_r16(m,
            other + FT_X_INT),
            hd_r16(m, other + FT_Y_INT)), 0x200, &x, &y);
        hd_w16(m, fighter + FT_WORK_2, x);
        hd_w16(m, fighter + FT_WORK_4, y);
        hd_w8(m, fighter + FT_WORK_1, 1);
        break;
    case 0x24E:
        hd_clear8(m, fighter + FT_FLAGS_28, 8);
        fighter_set_state(m, fighter, 5);
        hd_w8(m, fighter + FT_STATE_TIME, 0x15);
        hd_w8(m, fighter + FT_PHASE, 3);
        hd_w8(m, fighter + FT_SPEED_Y, 3);
        fighter_forward(m, fighter, -0x200);
        hd_w8(m, beam_of(fighter), 0);
        break;
    }
    victim_bounce(m, fighter);
    ball_step(m, fighter);
    wave_brighten(m, fighter);
    ball_flicker(m, fighter);
    wave_trail(m, fighter);
    uint16_t time = hd_r16(m, fighter + FT_STATE_TIME);
    if (time >= 0x118 && time < 0x12C && (int16_t)hd_r16(m, fighter + FT_SPEED_Y) < 0)
        hd_add16(m, fighter + FT_SPEED_Y, 0x80);
}

/* $20:90A6 — S-CPU. État $C1 (B en vol). Avance de 4 pixels par trame entre les trames 8 et $2E. */
void goku_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x2E:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:90D8 — S-CPU. État $C2 (haut + Y en vol). Avance en montant de 4 pixels par trame entre les trames 6 et $1A. */
void goku_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 6:
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 0x1A:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:9114 — S-CPU. État $C3 (bas + B en vol). Descend de 4 pixels par trame entre les trames $0A et $28. */
void goku_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
        break;
    case 0x28:
        fighter_stop(m, fighter);
        break;
    }
}
