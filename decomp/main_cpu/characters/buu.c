/* États propres à Buu. Dans les manipulations, le personnage regarde à droite. */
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

/* $10:D81B — S-CPU. Projectiles $17 à $19 de la famille 9, dans la première place seulement. */
static uint16_t shot_in_first_slot(const hd_machine *m, uint16_t fighter)
{
    uint16_t at = fighter == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE, kind = object_kind(m, at);
    return kind == 0x1709 || kind == 0x1809 || kind == 0x1909 ? at : 0;
}

/* $10:DD2B — S-CPU. Donne à chaque fragment ($21 de la famille $0A) sa vitesse : table $10:DD82, dans l'ordre des places. */
static void shots_reposition(hd_machine *m, uint16_t fighter)
{
    uint32_t speeds = 0x10DD82;
    for (uint16_t at = fighter == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE; at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (object_kind(m, at) != 0x210A)
            continue;
        int across = hd_r16(m, speeds);
        hd_w16(m, at + OB_SPEED_X, hd_r8(m, at + OB_FLAGS) & 0x40 ? -across : across);
        hd_w16(m, at + OB_SPEED_Y, hd_r16(m, speeds + 2));
        speeds += 4;
    }
}

/* $10:D52E — S-CPU. Souffle toutes les 64 trames. */
static void flying_sound(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, G_FRAME) & 0x3F))
        fighter_sound(m, fighter, 0x21);
}

/* $10:D53B — S-CPU. En vol, la croix commande la vitesse : 1 vers l'avant et 3 vers l'arrière dans la table des vitesses. */
static void flying_steer(hd_machine *m, uint16_t fighter)
{
    int side = hd_r8(m, fighter + FT_HELD_RAW + 1u) & 3;
    hd_w16(m, fighter + FT_SPEED_X, 0);
    if (side == 1 || side == 2) {
        bool left = side == 2, ahead = left == (bool)(hd_r8(m, fighter + FT_FACING) & 0x40);
        int speed = fighter_speed(m, fighter, ahead ? 1 : 3);
        hd_w16(m, fighter + FT_SPEED_X, left ? -speed : speed);
    }
    hd_w8(m, fighter + FT_STATE_TIME, side == 1 || side == 2 ? 0x16 : 6);
}

/* $10:D511 — S-CPU. Attaque pendant le vol. Dès qu'un des deux n'a plus de ki, le bouton B est tenu pour enfoncé : l'attaque part
 * d'elle-même. */
static bool flying_try_attack(hd_machine *m, uint16_t fighter)
{
    if (!hd_r16(m, PLAYER_1 + FT_KI) || !hd_r16(m, PLAYER_2 + FT_KI))
        hd_w8(m, fighter + FT_NEW_RAW + 1u, 0x80);
    return !(hd_r8(m, fighter + FT_FLAGS_25) & 8) && fighter_try_attack(m, fighter);
}

/* --- États */

/* $10:D0FF — S-CPU. États $0A, $0B, $69, $6A, $6D, $70. Repos animé : l'étape 2 boucle entre les trames 9 et $15 ; quand le
 * combattant se met à marcher, l'animation saute à sa fin. */
void buu_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 3) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE)) {
                if (hd_r8(m, fighter + FT_PHASE) >= 2 && hd_r8(m, fighter + FT_STATE_TIME) >= 0x15)
                    hd_w8(m, fighter + FT_STATE_TIME, 9);
            } else {
                fighter_set_state(m, fighter, state);
                hd_w8(m, fighter + FT_PHASE, 3);
                hd_w8(m, fighter + FT_PHASE + 1u, 3);
                hd_w8(m, fighter + FT_STATE_TIME, 0x15);
            }
        }
    }
}

/* $10:D155 — S-CPU. États $0C, $71. Recharge du ki tant que Y et B sont tenus : à la première trame 0, un objet ($0089) est
 * créé sur le combattant. Relâcher ramène aussitôt au repos. */
void buu_state_0c(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1 && !hd_r8(m, fighter + FT_WORK_0))
        fighter_charge_palette(m, fighter);
    if ((hd_r16(m, fighter + FT_HELD_RAW) & 0xC000) == 0xC000) {
        if (!hd_r8(m, fighter + FT_WORK_0) && !hd_r8(m, fighter + FT_STATE_TIME)) {
            hd_add8(m, fighter + FT_WORK_0, 1);
            uint16_t object = object_free_slot(m, fighter);
            if (object) {
                object_spawn_over(m, object, 0x0089, hd_r16(m, fighter + FT_X_INT), hd_r16(m, fighter + FT_Y_INT));
                hd_w8(m, object + OB_TILES, fighter == PLAYER_1 ? 0 : 0x10);
                hd_w8(m, object + OB_FLAGS, ((fighter == PLAYER_1 ? 0 : 0x10) >> 3) | 0x20 | hd_r8(m, fighter + FT_FACING));
            }
        }
        fighter_charge(m, fighter);
    } else {
        state_rest(m, fighter);
        fighter_palette_restore(m, fighter);
    }
}

/* $10:D1C1 — S-CPU. État $3E. Vaincu : l'animation reboucle à la trame 7 jusqu'à la fin du fondu. */
void buu_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 7);
}

/* $10:D1D9 — S-CPU. État $90 (Y de près). Frappe une seconde fois à la trame $0F. */
void buu_state_90(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 0x0F)
        fighter_attack_start(m, fighter);
}

/* $10:D1EF — S-CPU. État $92 (Y de loin). Deux coups en avançant de 4 pixels par trame ; chaque nouvelle frappe arrête
 * l'élan, aux trames $18 et $26. */
void buu_state_92(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time != 0x12) {
            if (time == 0x18) {
                hd_w16(m, fighter + FT_SPEED_X, 0);
                fighter_attack_start(m, fighter);
                return;
            }
            if (time != 0x20) {
                if (time == 0x26) {
                    hd_w16(m, fighter + FT_SPEED_X, 0);
                    fighter_attack_start(m, fighter);
                }
                return;
            }
        }
        fighter_forward(m, fighter, 0x400);
    }
}

/* $10:D236 — S-CPU. État $93 (B de loin). Avance de la trame 2 à la trame $14 ; vers la gauche, le premier élan est deux
 * fois plus lent (0,6 pixel par trame au lieu de 1,33). */
void buu_state_93(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 2:
        if (hd_r8(m, fighter + FT_FACING) & 0x40)
            hd_w16(m, fighter + FT_SPEED_X, -0x9B);
        else
            hd_w16(m, fighter + FT_SPEED_X, 0x155);
        break;
    case 0x0E:
        fighter_forward(m, fighter, 0x199);
        break;
    case 0x14:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:D291 — S-CPU. État $94 (bas + Y). Frappe une seconde fois à la trame $14. */
void buu_state_94(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest_crouched(m, fighter);
    else if (time == 0x14)
        fighter_attack_start(m, fighter);
}

/* $10:D2A9 — S-CPU. États $97, $98 (B, saut sur place ; Y, saut en avançant). Frappe une seconde fois à la trame $10 pendant
 * le saut, qui reprend ensuite. */
void buu_state_97(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) == 0x10)
        fighter_attack_start(m, fighter);
    if (!fighter_landed(m, fighter)) {
        if (!hd_r16(m, fighter + FT_STATE_TIME)) {
            fighter_jump_attack_count(m, fighter);
            state_jump_begin(m, fighter);
        }
    } else {
        state_land(m, fighter);
    }
}

/* $10:D2D1 — S-CPU. États $B5, $F1 (avant, arrière, avant, A, au sol (5 de ki) ; avant, arrière, avant, A, en vol (5 de
 * ki)). Lance une technique : charge ses tuiles ; le reste vient de l'animation. */
void buu_state_b5(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        hd_w8(m, fighter + FT_WORK_1, 0);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x50, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    }
}

/* $10:D307 — S-CPU. État $9D (avant + X, au sol). Saisie : le combattant se pose sur l'adversaire, le frappe aux trames 6,
 * $12 et $1E, puis le projette avec 58 de dégât en rebondissant en arrière. */
void buu_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, 0x1A);
        fighter_forward(m, fighter, -0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x800);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x3A, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 4 });
    } else {
        if (time == 1) {
            hd_w16(m, fighter + FT_SCREEN_X + 1u, hd_r16(m, other + FT_SCREEN_X + 1u));
            hd_w16(m, fighter + FT_X_INT, hd_r16(m, other + FT_X_INT));
            fighter_palette_restore(m, other);
            fighter_stop(m, other);
            fighter_stop(m, fighter);
            hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
            uint8_t value = hd_r8(m, 0x40);
            hd_w8(m, other + FT_CONTACTS, hd_r8(m, other + FT_CONTACTS) | value);
            hd_w8(m, fighter + FT_CONTACTS, hd_r8(m, fighter + FT_CONTACTS) | value);
        } else if (time == 6 || time == 0x12 || time == 0x1E) {
            fighter_sound(m, other, 0x30);
        }
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x10D3E1);
    }
}

/* $10:D411 — S-CPU. État $A8 (avant + Y, au sol). Avance à partir de la trame 1, moins vite à partir de la trame $0C,
 * jusqu'à la trame $12. */
void buu_state_a8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x155);
        break;
    case 0x12:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:D46C — S-CPU. État $A9 (avant, bas-avant, bas, bas-arrière, arrière, Y, en l'air). Vol libre : la croix commande la
 * vitesse, sans pesanteur. Une attaque y met fin et rend une partie de la vitesse verticale d'avant. */
void buu_state_a9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
            hd_w16(m, fighter + FT_WORK_0, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
            hd_w16(m, fighter + FT_WORK_2, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
        }
        break;
    case 1:
    case 2:
        flying_sound(m, fighter);
        fighter_hover(m, fighter);
        fighter_turn_if_behind(m, fighter);
        flying_steer(m, fighter);
        if (flying_try_attack(m, fighter)) {
            if (hd_r8(m, fighter + FT_STATE) == 0xA9) {
                hd_w8(m, fighter + FT_STATE_TIME, 6);
            } else {
                hd_clear8(m, fighter + FT_FLAGS_28, 8);
                uint16_t value = hd_r16(m, fighter + FT_HELD_RAW + 1u);
                uint16_t value2;
                if (value & 2)
                    value2 = 0xFC00;
                else
                    value2 = (value & 1) ? 0x400 : 0;
                hd_w16(m, fighter + FT_SPEED_X, value2);
                hd_w16(m, fighter + FT_COMMAND_SPEED_X, value2);
                uint16_t work = hd_r16(m, fighter + FT_WORK_2);
                uint16_t work2 = (uint16_t)((int16_t)work < 0 ? -((uint16_t)(-work) >> 2) : work >> 2);
                hd_w16(m, fighter + FT_SPEED_Y, work2);
                hd_w16(m, fighter + FT_COMMAND_SPEED_Y, work2);
            }
        }
        break;
    }
}

/* $10:D5B7 — S-CPU. État $AF (bas, bas-arrière, arrière, A, au sol ; bas, bas-arrière, arrière, B, au sol ; bas,
 * bas-arrière, arrière, Y, au sol). Entrée de la technique : l'état devient $B0. */
void buu_state_af(hd_machine *m, uint16_t fighter)
{
    hd_w8(m, fighter + FT_STATE, 0xB0);
    buu_state_b0(m, fighter);
}

/* $10:D5BB — S-CPU. État $B0 (bas, bas-arrière, arrière, A, au sol ; bas, bas-arrière, arrière, B, au sol ; bas,
 * bas-arrière, arrière, Y, au sol). Crée un objet ($C9, numéro 8) devant le combattant, plus loin selon le bouton : 32
 * pixels pour la manipulation $1D, 64 et 96 pour les deux suivantes. Refaire la commande pendant l'étape 2 en crée un autre,
 * trois au plus. L'original ne vérifie pas qu'un emplacement est libre. */
void buu_state_b0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_STATE_TIME) < 2) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, fighter + FT_WORK_1, 0);
        }
        return;
    case 2:
        if (hd_r8(m, fighter + FT_WORK_1))
            return;
        if (hd_r8(m, fighter + FT_WORK_0) >= 3 || !command_match(m, fighter)) {
            fighter_advance(m, fighter);
            return;
        }
        hd_w8(m, fighter + FT_LATE_COMMAND, 0);
        hd_w8(m, fighter + FT_PHASE, 1);
        hd_w8(m, fighter + FT_STATE_TIME, 0x0E);
        break;
    case 3:
        if (!hd_r8(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        return;
    }
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x0E) {
        int ahead = (uint8_t)(hd_r8(m, fighter + FT_COMMAND) - 0x1D) * 0x20 + 0x20;
        uint16_t object = object_free_slot_or_end(m, fighter);
        if (fighter == PLAYER_1) {
            hd_w8(m, object + OB_TILES, 8);
            hd_w8(m, object + OB_FLAGS, hd_r8(m, fighter + FT_FACING) | 8);
        } else {
            hd_w8(m, object + OB_TILES, 0x18);
            hd_w8(m, object + OB_FLAGS, hd_r8(m, fighter + FT_FACING) | 0x0A);
        }
        hd_w8(m, object, 0xC9);
        hd_w8(m, object + OB_NUMBER, 8);
        hd_w8(m, object + OB_IMAGE, 0);
        hd_w8(m, object + OB_TIME, 0);
        hd_w8(m, object + OB_SPEED_X, 0);
        hd_add8(m, fighter + FT_WORK_0, 1);
        fighter_sound(m, fighter, 8);
        hd_w16(m, object + OB_X, hd_r16(m, fighter + FT_X_INT) + (hd_r8(m, fighter + FT_FACING) & 0x40 ? -ahead : ahead));
        hd_w16(m, object + OB_Y, hd_r16(m, fighter + FT_Y_INT));
        hd_w8(m, fighter + FT_WORK_1, 1);
    }
}

/* $10:D6A5 — S-CPU. États $B4, $F7 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Projectile chargé : relâcher A à la trame $1C ou $28 l'arrête plus petit (numéros $17 à $19) ; à partir de la
 * trame $3D il suit la table $10:D7B4 et part à 4 pixels par trame à la trame $4C. Les cinq places de projectiles du
 * combattant sont vidées à chaque changement de taille. */
void buu_state_b4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_w8(m, fighter + FT_WORK_0, 0);
    } else {
        if (time == 2) {
            fighter_extra_graphics_load(m, fighter, 0x45, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
            fighter_extra_palette_load(m, fighter, 0x107);
        }
        if (!(hd_r8(m, fighter + FT_HELD_RAW) & 0x80))
            hd_w8(m, fighter + FT_WORK_0, 1);
        uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
        if (!time2) {
            state_rest(m, fighter);
            return;
        }
        if (time2 >= 0x4D)
            return;
        if (time2 == 0x4C) {
            uint16_t object = shot_in_first_slot(m, fighter);
            if (object) {
                if (hd_r8(m, fighter + FT_FACING) & 0x40)
                    hd_w16(m, object + OB_SPEED_X, -0x400);
                else
                    hd_w16(m, object + OB_SPEED_X, 0x400);
            }
            return;
        }
        if (time2 >= 0x3D) {
            uint16_t object2 = shot_in_first_slot(m, fighter);
            if (object2) {
                uint16_t time3 = hd_r16(m, fighter + FT_STATE_TIME);
                uint16_t work = hd_r16(m, 0x10D7B4u + (uint16_t)((uint16_t)((time3 & 0xFF) - 0x3D) * 4u));
                uint16_t y = hd_r16(m, fighter + FT_Y_INT);
                hd_w16(m, object2 + OB_X, ((hd_r8(m, fighter + FT_FACING) & 0x40) ? (uint16_t)(-work)
                    : work) + hd_r16(m, fighter + FT_X_INT));
                hd_w16(m, object2 + OB_Y, hd_r16(m, 0x10D7B6u + (uint16_t)((uint16_t)((time3 & 0xFF) - 0x3D) * 4u)) + y);
            }
            return;
        }
        if (time2 != 0x28 && time2 != 0x1C)
            return;
        if (hd_r8(m, fighter + FT_WORK_0)) {
            hd_w8(m, fighter + FT_STATE_TIME, 0x34);
            hd_w8(m, fighter + FT_OBJECTS_DONE, 0x10);
            hd_w8(m, fighter + FT_BEAMS_DONE, 0x10);
            return;
        }
    }
    if (fighter == PLAYER_1) {
        object_destroy(m, 0x3300);
        object_destroy(m, 0x3320);
        object_destroy(m, 0x3340);
        object_destroy(m, 0x3360);
        object_destroy(m, 0x3380);
    } else {
        object_destroy(m, 0x3310);
        object_destroy(m, 0x3330);
        object_destroy(m, 0x3350);
        object_destroy(m, 0x3370);
        object_destroy(m, 0x3390);
    }
}

/* $10:D845 — S-CPU. État $B2 (arrière, bas-arrière, bas, bas-avant, avant, Y, au sol ; arrière, bas-arrière, bas, bas-avant,
 * avant, Y, en l'air). Charge à 6 pixels par trame entre les trames 8 et $24 ; un coup porté fait rebondir en arrière par
 * l'état $1A. */
void buu_state_b2(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    switch (time) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x600);
        break;
    case 0x24:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    default:
        if (time >= 8 && time < 0x24 && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, 0x1A);
            fighter_forward(m, fighter, -0x100);
            hd_w16(m, fighter + FT_SPEED_Y, -0x800);
            hd_w8(m, fighter + FT_STATE_TIME, 8);
        }
        break;
    }
}

/* $10:D8B5 — S-CPU. État $B3 (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki)). Lance un projectile :
 * charge ses tuiles ; l'objet est créé par l'animation. */
void buu_state_b3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_2, 0);
        hd_w8(m, fighter + FT_WORK_3, 0);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x50, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    }
}

/* $10:D8EB — S-CPU. État $B6 ((R) + Y, au sol). Passe derrière l'adversaire dans l'ordre du dessin, puis bondit vers lui à
 * la trame $1E. */
void buu_state_b6(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_draw_behind(m, fighter);
        break;
    case 0x0C:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x1E)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 0x0D:
    case 0x0E:
    case 0x0F:
    case 0x10:
    case 0x11:
    case 0x12:
    case 0x14:
    case 0x15:
    case 0x16:
    case 0x17:
    case 0x18:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    case 0x13:
        fighter_stop(m, fighter);
        break;
    }
}

/* $10:D9A1 — S-CPU. État $B7 (arrière, avant, bas, haut, Y, au sol). Tentative de saisie : un coup porté hors garde mène à
 * l'état $B8 et l'adversaire passe dans l'état $59. */
void buu_state_b7(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_STATE_TIME) < 2)
            hd_w8(m, fighter + FT_WORK_2, 0);
        break;
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 8)
            fighter_sound(m, fighter, 7);
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        if (!hd_r8(m, fighter + FT_WORK_2) && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            hd_add8(m, fighter + FT_WORK_2, 1);
            uint8_t other_state = hd_r8(m, other + FT_STATE);
            if (other_state != 0x10 && other_state != 0x0F && other_state != 0x0E && other_state != 0x0D &&
                !(hd_r8(m, other + FT_FLAGS_25) & 4)) {
                fighter_set_state(m, fighter, 0xB8);
                fighter_stop(m, fighter);
                fighter_sound(m, fighter, 8);
                fighter_stop(m, other);
                fighter_beam_end(m, other);
                fighter_set_state(m, other, 0x59);
            }
        }
        break;
    case 6:
    case 7:
    case 8:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $10:DA49 — S-CPU. État $B8. Suite de l'état $B7 : l'adversaire est porté, puis projeté en l'air avec 100 de dégât à la
 * trame $5E ; quand il retombe, une colonne de lumière monte et se resserre. */
void buu_state_b8(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t beam = beam_of(fighter);
    fighter_hit_palette_end(m, fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time) {
        switch (time) {
        case 1:
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, fighter + FT_WORK_1, 0);
            break;
        case 2:
            fighter_extra_graphics_load(m, fighter, 0x50, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
            break;
        case 0x58:
            shots_reposition(m, fighter);
            break;
        case 0x5E:
            hd_w8(m, G_FIGHT_STEP, 0x16);
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0x64, .state = 0x20, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x180, .speed_y = -0xA00,
                    .stun = 6 });
            hd_set8(m, other + FT_FLAGS_26, 0x80);
            break;
        default:
            if (time >= 0x5E) {
                switch (hd_r8(m, fighter + FT_WORK_0)) {
                case 0:
                    if (fighter_landed(m, other)) {
                        hd_w16(m, beam, 6);
                        uint16_t other_x = hd_r16(m, other + FT_X_INT);
                        hd_w16(m, beam + BM_X, other_x);
                        hd_w16(m, beam + BM_X2, other_x);
                        hd_w16(m, beam + BM_Y, 0xC7);
                        hd_w16(m, beam + BM_Y2, 0xC8);
                        hd_w16(m, beam + BM_SIZE, 0x20);
                        hd_w16(m, beam + 0x0Cu, 0x100);
                        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                            .damage = 0, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0, .speed_y = 0,
                                .stun = 0 });
                        hd_add8(m, fighter + FT_WORK_0, 1);
                        fighter_sound(m, fighter, 0x3A);
                    }
                    break;
                case 1: {
                    uint16_t camera_y = hd_r16(m, G_CAMERA_Y_INT);
                    uint16_t top = hd_r16(m, beam + BM_Y);
                    uint16_t camera_y2 = (uint16_t)(camera_y + 0x20);
                    uint16_t camera_y3 = (uint16_t)(camera_y2 >= 0x0D ? camera_y2 : 0x0D);
                    if (camera_y3 == top) {
                        hd_add8(m, fighter + FT_WORK_0, 1);
                    } else if ((int16_t)(top - 8 - camera_y3) < 0) {
                        hd_w16(m, beam + BM_Y, camera_y3);
                    } else {
                        uint16_t top2 = (uint16_t)(top - 8);
                        hd_w16(m, beam + BM_Y, top2 >= camera_y3 ? top2 : camera_y3);
                    }
                    break;
                }
                case 2: {
                    uint16_t size = (uint16_t)(hd_r16(m, beam + BM_SIZE) - 1);
                    if (!size) {
                        hd_w8(m, beam, 0);
                        fighter_advance(m, fighter);
                        hd_add8(m, fighter + FT_WORK_0, 1);
                        hd_w8(m, beam, 0);
                        state_rest(m, fighter);
                        return;
                    }
                    hd_w16(m, beam + BM_SIZE, size);
                    break;
                }
                }
            }
            break;
        }
        if (hd_r8(m, fighter + FT_STATE_TIME) < 0x5E) {
            fighter_carry_opponent(m, fighter, 0x10DB18);
            fighter_set_state(m, other, 0x59);
            hd_w8(m, other + FT_IMAGE, hd_r8(m, 0x10DB0Eu + hd_r8(m, other)));
        }
        return;
    }
    hd_w8(m, beam, 0);
    state_rest(m, fighter);
}

/* $10:DD92 — S-CPU. État $C0 (Y en vol). Deux coups en avançant de 5 pixels par trame ; chaque nouvelle frappe arrête
 * l'élan, aux trames $2A et $3A. */
void buu_state_c0(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time != 0x0A) {
            if (time == 0x2A) {
                hd_w16(m, fighter + FT_SPEED_X, 0);
                fighter_attack_start(m, fighter);
                return;
            }
            if (time != 0x32) {
                if (time == 0x3A) {
                    hd_w16(m, fighter + FT_SPEED_X, 0);
                    fighter_attack_start(m, fighter);
                }
                return;
            }
        }
        fighter_forward(m, fighter, 0x500);
    }
}

/* $10:DDD9 — S-CPU. État $C1 (B en vol). Avance de 5 pixels par trame entre les trames $0A et $2A. */
void buu_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        fighter_forward(m, fighter, 0x500);
        break;
    case 0x2A:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:DE14 — S-CPU. État $C2 (haut + Y en vol). Monte de 5 pixels par trame entre les trames $0A et $22. */
void buu_state_c2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        hd_w16(m, fighter + FT_SPEED_Y, -0x500);
        break;
    case 0x22:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:DE3E — S-CPU. État $C3 (bas + B en vol). Descend de 5 pixels par trame entre les trames $0A et $22. */
void buu_state_c3(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        hd_w16(m, fighter + FT_SPEED_Y, 0x500);
        break;
    case 0x22:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:DE68 et $10:DECD — S-CPU. États $C4, $C9 (X en vol ; avant, arrière, avant, X, en vol). Avance de 2 pixels par trame
 * entre les trames 8 et $10. */
void buu_state_c4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x10:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $10:DEA3 — S-CPU. État $C8 (bas, bas-avant, avant, X, en vol). Monte de 2 pixels par trame entre les trames $10 et $18. */
void buu_state_c8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x10:
        hd_w16(m, fighter + FT_SPEED_Y, -0x200);
        break;
    case 0x18:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:DF08 — S-CPU. État $CA (bas, bas-arrière, arrière, X, en vol). Descend de 3,2 pixels par trame entre les trames $1C et
 * $21. */
void buu_state_ca(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x1C:
        hd_w16(m, fighter + FT_SPEED_Y, 0x333);
        break;
    case 0x21:
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $10:DF32 — S-CPU. État $D0. Suite d'une charge en l'air : garde la vitesse de +$80 et +$82 ; un coup porté fait rebondir
 * en arrière par l'état $1A. */
void buu_state_d0(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time) {
        if (time < 2) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
            return;
        }
        if (!fighter_landed(m, fighter)) {
            if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
                fighter_set_state(m, fighter, 0x1A);
                fighter_forward(m, fighter, -0x100);
                hd_w16(m, fighter + FT_SPEED_Y, -0x800);
                hd_w8(m, fighter + FT_STATE_TIME, 8);
            }
            return;
        }
    }
    fighter_jump_attack_count(m, fighter);
    state_jump_begin(m, fighter);
}

/* $10:DF85 — S-CPU. États $D1, $D2 (avant, bas, Y, en l'air ; avant, bas, B, en l'air). Technique en l'air ; le saut reprend
 * ensuite avec la vitesse gardée dans +$80 et +$82. */
void buu_state_d1(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
        fighter_jump_attack_count(m, fighter);
        state_jump_begin(m, fighter);
    }
}

/* $10:DF9F — S-CPU. États $F4, $F5 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile
 * ; l'état devient $F4 si l'adversaire est à la même hauteur ou plus haut. */
void buu_state_f4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_2, 0);
        hd_w8(m, fighter + FT_WORK_3, 0);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) >= 0)
            hd_w8(m, fighter + FT_STATE, 0xF4);
        break;
    case 3:
        fighter_extra_graphics_load(m, fighter, 0x50, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        break;
    }
}

/* $10:DFE9 — S-CPU. État $F6 (arrière, bas-arrière, bas, bas-avant, avant, Y, en vol). Charge à 6 pixels par trame entre les
 * trames 8 et $24 ; un coup porté l'arrête. */
void buu_state_f6(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    switch (time) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x600);
        break;
    case 0x24:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    default:
        if (time >= 8 && time < 0x24 && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80))
            hd_w8(m, fighter + FT_STATE_TIME, 0x23);
        break;
    }
}
