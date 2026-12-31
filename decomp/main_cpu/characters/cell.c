/* États propres à Cell. Dans les manipulations, le personnage regarde à droite. */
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

/* $10:D0CD — S-CPU. Projectile $04 de la famille 7. L'original avance d'une place au lieu de deux : pour le joueur 1 il ne regarde
 * que la première, pour le joueur 2 toutes les places à partir de la deuxième. */
static uint16_t object_find_slot_0407(const hd_machine *m, uint16_t fighter)
{
    uint16_t at = OBJECTS, end = OBJECTS + OBJECT_SIZE;
    if (fighter == PLAYER_2) {
        at = end;
        end = OBJECTS_END;
    }
    for (; at < end; at += OBJECT_SIZE) {
        if (object_kind(m, at) == 0x0407)
            return at;
    }
    return 0;
}

/* $10:C2DF — S-CPU. Balancement de 15 pixels vers le haut puis vers le bas, un pixel par trame. */
static void fighter_float(hd_machine *m, uint16_t fighter)
{
    uint8_t work = hd_r8(m, fighter + FT_WORK_1);
    if (!work) {
        hd_add8(m, fighter + FT_WORK_0, 1);
        if (hd_r8(m, fighter + FT_WORK_0) != 0x0F) {
            hd_add16(m, fighter + FT_DRAW_Y, -1);
            return;
        }
    } else {
        hd_add8(m, fighter + FT_WORK_0, -1);
        if (hd_r8(m, fighter + FT_WORK_0)) {
            hd_add16(m, fighter + FT_DRAW_Y, 1);
            return;
        }
    }
    hd_w8(m, fighter + FT_WORK_1, work ^ 1);
}

/* $10:C711 — S-CPU. Point d'où jaillit l'éclat sur l'adversaire touché, selon son personnage : table $10:C73B. */
static uint16_t blow_x(const hd_machine *m, uint16_t victim)
{
    uint16_t ahead = hd_r16(m, 0x10C73B + hd_r8(m, victim) * 4u);
    return hd_r8(m, victim + FT_FACING) & 0x40 ? ahead : (uint16_t)-ahead;
}
static uint16_t blow_y(const hd_machine *m, uint16_t victim) { return hd_r16(m, 0x10C73D + hd_r8(m, victim) * 4u); }

/* $10:CAF9 — S-CPU. Efface les projectiles du combattant, sans éteindre leurs rayons. Pour le joueur 1, l'original efface aussi le mot
 * qui suit la dernière place. */
static void objects_clear(hd_machine *m, uint16_t fighter)
{
    for (uint16_t at = fighter == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE; at <= OBJECTS_END; at += 2 * OBJECT_SIZE)
        hd_w16(m, at, 0);
}

/* --- États */

/* $10:C10E — S-CPU. États $0A, $0B. Repos animé : l'étape 1 boucle entre les trames 6 et $0C ; quand le combattant se met à
 * marcher, l'animation saute à sa fin. */
void cell_state_0a(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter)) {
        if (hd_r8(m, fighter + FT_PHASE) >= 2) {
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
        } else {
            uint8_t state = hd_r8(m, fighter + FT_STATE);
            fighter_try_walk(m, fighter);
            if (state == hd_r8(m, fighter + FT_STATE)) {
                if (hd_r8(m, fighter + FT_PHASE) && hd_r8(m, fighter + FT_STATE_TIME) >= 0x0C)
                    hd_w8(m, fighter + FT_STATE_TIME, 6);
            } else {
                fighter_set_state(m, fighter, state);
                hd_w8(m, fighter + FT_PHASE, 2);
                hd_w8(m, fighter + FT_PHASE + 1u, 2);
                hd_w8(m, fighter + FT_STATE_TIME, 0x10);
            }
        }
    }
}

/* $10:C162 — S-CPU. État $0C. Recharge du ki tant que Y et B sont tenus : l'étape 4 reboucle à la trame 6 et l'image s'élève
 * de 8 pixels. Relâcher la fait redescendre avec l'animation, puis le repos revient. */
void cell_state_0c(hd_machine *m, uint16_t fighter)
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
        if (hd_r16(m, fighter + FT_DRAW_Y) != 0xFFF8)
            hd_add16(m, fighter + FT_DRAW_Y, -1);
        fighter_charge(m, fighter);
        return;
    }
    hd_add8(m, fighter + FT_WORK_0, 1);
    if (hd_r8(m, fighter + FT_FRAME_TIME) == 0xF0) {
        hd_w8(m, fighter + FT_FRAME_TIME + 1u, 0xFF);
        fighter_palette_restore(m, fighter);
    } else {
        if (hd_r8(m, fighter + FT_PHASE) == 4 && hd_r16(m, fighter + FT_DRAW_Y))
            hd_add16(m, fighter + FT_DRAW_Y, 1);
        if (!hd_r8(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
    }
}

/* $10:C1D6 — S-CPU. État $3C. Pose de début de combat : palettes claires qui s'éteignent entre les trames 1 et $6C ; l'image
 * tremble d'un pixel jusqu'à l'étape 8. */
void cell_state_3c(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 1:
        hd_w16(m, fighter + FT_WORK_0, 1);
        fighter_palette_load(m, fighter, 0x148);
        break;
    case 0x40:
        fighter_palette_load(m, fighter, 0x149);
        break;
    case 0x44:
        fighter_palette_load(m, fighter, 0x14A);
        break;
    case 0x48:
        fighter_palette_load(m, fighter, 0x14B);
        break;
    case 0x64:
        fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0x9C));
        break;
    case 0x68:
        fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0x9E));
        break;
    case 0x6C:
        fighter_palette_restore(m, fighter);
        break;
    }
    if (hd_r8(m, fighter + FT_PHASE) < 8) {
        if (hd_r8(m, G_FRAME) & 1)
            hd_w16(m, fighter + FT_DRAW_X, 0xFFFF);
        else
            hd_w16(m, fighter + FT_DRAW_X, 0);
    }
}

/* $10:C28D — S-CPU. État $3E. Vaincu : à partir de la trame $39 l'image s'élève peu à peu, puis se balance. */
void cell_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME + 1u)) {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 1) {
            hd_w16(m, fighter + FT_WORK_0, 8);
            hd_w16(m, fighter + FT_WORK_2, 0);
            hd_w16(m, fighter + FT_WORK_3, 0xFFF8);
            return;
        }
        if (time < 0x39)
            return;
        if (time < 0x78) {
            uint16_t work = hd_r16(m, fighter + FT_WORK_2);
            hd_add16(m, fighter + FT_WORK_2, -0x40);
            hd_w16(m, fighter + FT_WORK_4, (uint16_t)(hd_r16(m, fighter + FT_WORK_4) - !(work >= 0x40)));
            hd_w16(m, fighter + FT_DRAW_Y, hd_r16(m, fighter + FT_WORK_3));
            return;
        }
    }
    if (!(hd_r8(m, G_FRAME) & 3))
        fighter_float(m, fighter);
}

/* $10:C308 — S-CPU. État $82. Vaincu en vol : l'animation reboucle à la trame $1A jusqu'à la fin du fondu. */
void cell_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 0x1A);
}

/* $10:C316 — S-CPU. État $9D (avant + X, au sol). Saisie : l'adversaire est tenu 28 trames, puis projeté avec 40 de dégât à
 * la trame $1D. L'original lit l'octet $40 au lieu de la constante $40. */
void cell_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    fighter_ignore_hit(m, fighter);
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
    case 0x1D:
        hd_add8(m, fighter + FT_PHASE, 1);
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_hold_opponent(m, fighter, 0x10C3D6);
        hd_add8(m, fighter + FT_PHASE, -1);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x800,
                .stun = 4 });
        fighter_sound(m, other, 0x30);
        return;
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0x10C3D6);
}

/* $10:C48A — S-CPU. États $9A, $9E, $A7, $C4, $CD, $D3 (X ; avant, arrière, avant, A, au sol (5 de ki) ; arrière,
 * bas-arrière, bas, bas-avant, avant, Y, au sol ; X en vol ; arrière, bas-arrière, bas, bas-avant, avant, Y, en vol ; avant,
 * arrière, avant, A, en vol (5 de ki)). Charge les tuiles de la technique ; le reste vient de l'animation. */
void cell_state_9a(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest(m, fighter);
    else if (time == 2)
        fighter_extra_graphics_load(m, fighter, 0x4E, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
}

/* $10:C4E5 — S-CPU. État $A2 ((R) + Y, au sol). Passe derrière l'adversaire dans l'ordre du dessin, puis bondit vers lui à
 * la trame $1E. */
void cell_state_a2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_draw_behind(m, fighter);
        break;
    case 3:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x1E)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 4:
    case 5:
    case 6:
    case 7: {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time != 0x3E) {
            if (time | hd_r8(m, fighter + FT_STATE_TIME + 1u))
                return;
            state_rest(m, fighter);
        }
        fighter_stop(m, fighter);
        break;
    }
    }
}

/* $10:C57B — S-CPU. États $A4, $CB (bas, bas-avant, avant, Y, au sol ; bas, bas-avant, avant, Y, en vol). Quatre coups en
 * avançant de 2 pixels par trame à partir de la trame $0E ; les nouvelles frappes sont aux trames $1A, $2C et $3A. */
void cell_state_a4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_stop(m, fighter);
        state_rest(m, fighter);
    } else if (time == 0x0E) {
        fighter_forward(m, fighter, 0x200);
    } else {
        if (time != 0x1A && time != 0x2C && time != 0x3A)
            return;
        fighter_attack_start(m, fighter);
    }
}

/* $10:C5C1 — S-CPU. États $A5, $CC (avant, bas-avant, bas, bas-arrière, arrière, B, au sol ; avant, bas-avant, bas,
 * bas-arrière, arrière, B, en vol). Pendant l'étape 3, l'image flotte et le corps change de couleur toutes les 4 trames.
 * L'original remplace la demande de transfert de palette (bit 6 de $7A par le bit 7). */
void cell_state_a5(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 0x35) {
        fighter_palette_restore(m, fighter);
    } else if (hd_r8(m, fighter + FT_PHASE) == 3) {
        uint16_t frame = (uint16_t)((hd_r16(m, G_FRAME) & 4) >> 2);
        hd_w16(m, fighter + FT_WORK_0, frame);
        hd_w16(m, fighter + FT_DRAW_Y, frame - 9);
        uint16_t value = hd_r16(m, fighter + FT_PALETTE);
        fighter_palette_load(m, fighter, hd_r16(m, fighter + FT_WORK_0) ? (uint16_t)(value + 0x48) : value);
        hd_clear8(m, G_TRANSFERS, 0x40);
        hd_set8(m, G_TRANSFERS, 0x80);
    }
}

/* $10:C60E — S-CPU. État $A6 (avant, bas-avant, bas, bas-arrière, arrière, Y, au sol). Saisie : l'adversaire flotte, frappé
 * aux trames $22 et $3E avec un éclat (objet $018A), puis projeté avec 43 de dégât à la trame $5A. */
void cell_state_a6(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    fighter_ignore_hit(m, fighter);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_clear8(m, other + FT_FLAGS_25, 8);
        hd_set8(m, other + FT_CONTACTS, 0x40);
        break;
    case 0x5A:
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x2B, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x800,
                .stun = 6 });
        hd_w8(m, other + FT_DRAW_Y, 0);
        hd_w8(m, other + FT_DRAW_Y + 1u, 0);
        return;
    case 0x22: {
        fighter_sound(m, other, 0x30);
        uint16_t object = object_free_slot(m, other);
        if (object) {
            uint16_t value = blow_x(m, other);
            uint16_t value2 = blow_y(m, other);
            object_spawn(m, object, 0x018A, hd_r16(m, other + FT_X_INT) + value, hd_r16(m, other + FT_Y_INT) + value2);
            hd_w8(m, object + 0x0D, 0);
            hd_w16(m, object + OB_SPEED_Y, 0);
        }
        break;
    }
    case 0x3E: {
        fighter_sound(m, other, 0x30);
        uint16_t object2 = object_free_slot(m, other);
        if (object2) {
            uint16_t value3 = blow_x(m, other);
            uint16_t value4 = blow_y(m, other);
            object_spawn(m, object2, 0x018A, hd_r16(m, other + FT_X_INT) + value3, hd_r16(m, other + FT_Y_INT) + value4);
            hd_w8(m, object2 + 0x0D, 0);
            hd_w16(m, object2 + OB_SPEED_Y, 0);
        }
        break;
    }
    default:
        if (hd_r8(m, fighter + FT_PHASE) == 1) {
            if (hd_r16(m, other + FT_Y_INT) < 0x78)
                fighter_advance(m, fighter);
            else
                hd_add16(m, other + FT_Y_INT, -1);
        }
        break;
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    if (hd_r8(m, fighter + FT_STATE_TIME) < 0x5A)
        fighter_hover_step(m, other);
}

/* $10:C763 — S-CPU. États $A8, $CE (avant, arrière, avant, B, au sol ; avant, arrière, avant, B, en vol). Lance une
 * technique : charge ses tuiles et sa palette ; le reste vient de l'animation. */
void cell_state_a8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x4E, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_extra_palette_load(m, fighter, 0xF6);
        break;
    }
}

/* $10:C7B8 — S-CPU. États $A9, $CF (avant, bas, Y, en l'air ; avant, bas, Y, en vol). Technique en l'air : le saut reprend
 * ensuite avec la vitesse gardée dans +$80 et +$82. */
void cell_state_a9(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_COMMAND_SPEED_X));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_COMMAND_SPEED_Y));
        if (!hd_r8(m, G_FLIGHT)) {
            fighter_jump_attack_count(m, fighter);
            state_jump_begin(m, fighter);
        } else {
            state_rest(m, fighter);
        }
        break;
    case 1:
        fighter_extra_palette_load(m, fighter, 0xF6);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x4E, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_extra_palette_load(m, fighter, 0xF6);
        break;
    }
}

/* $10:C811 — S-CPU. États $AA, $D0 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Kamehameha, comme $20:8447 ; seul le point de départ du rayon change. */
void cell_state_aa(hd_machine *m, uint16_t fighter)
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
        beam_place(m, fighter, 0xFFFC);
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

/* $10:C8FA — S-CPU. État $AB (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki)). Lance un projectile :
 * charge ses tuiles et sa palette ; l'objet est créé par l'animation. */
void cell_state_ab(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x4E, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_extra_palette_load(m, fighter, 0xF6);
    }
}

/* $10:C929 — S-CPU. État $AC (avant, arrière, avant, arrière, avant, Y, au sol). Suite de huit coups, aux trames $3A à $A4,
 * en avançant de 2 pixels par trame. À la trame $A7, une colonne de lumière monte du sol, s'élargit en clignotant, puis se
 * resserre. */
void cell_state_ac(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, fighter_opponent(fighter));
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    switch (time) {
    case 0:
        fighter_stop(m, fighter);
        state_rest(m, fighter);
        break;
    case 1:
        hd_set8(m, fighter + FT_FLAGS_27, 0x20);
        hd_w8(m, beam, 0);
        hd_w8(m, fighter + FT_WORK_0, 0);
        break;
    case 0x12:
    case 0x1E:
        fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0x48));
        break;
    case 0x16:
        fighter_palette_load(m, fighter, 0x14B);
        break;
    case 0x22:
        fighter_palette_restore(m, fighter);
        break;
    case 0x2A:
        fighter_forward(m, fighter, 0x200);
        break;
    default:
        if (time == 0x3A || time == 0x4A || time == 0x5A || time == 0x6A || time == 0x7A || time == 0x8A) {
            fighter_attack_start(m, fighter);
        } else if (time == 0xA4) {
            fighter_attack_start(m, fighter);
            fighter_stop(m, fighter);
        } else if (time == 0xA7) {
            hd_w16(m, beam, 4);
            hd_w16(m, beam + BM_Y, 0xC7);
            hd_w16(m, beam + BM_Y2, 0xC8);
            hd_w16(m, beam + BM_SIZE, 0);
            hd_w16(m, beam + 0x0Cu, 0x100);
            hd_w16(m, fighter + FT_WORK_2, 0);
            beam_widen(m, fighter, 0x26);
            objects_clear(m, fighter);
            hd_w16(m, G_SHAKE, 0x8220);
        } else if (time >= 0xA7) {
            if (time >= 0xAB) {
                if (time == 0xAB) {
                    beam_widen(m, fighter, 0x26);
                    if (!beam_narrow(m, fighter)) {
                        hd_add8(m, fighter + FT_WORK_0, 1);
                        if (hd_r8(m, fighter + FT_WORK_0) & 1)
                            hd_w8(m, beam, 4);
                        else
                            hd_w8(m, beam, 0);
                    } else {
                        fighter_advance(m, fighter);
                        hd_w8(m, beam, 0);
                    }
                }
            } else {
                beam_widen(m, fighter, 0x26);
                if (!beam_grow(m, fighter)) {
                    hd_add8(m, fighter + FT_WORK_0, 1);
                    if (hd_r8(m, fighter + FT_WORK_0) & 1)
                        hd_w8(m, beam, 4);
                    else
                        hd_w8(m, beam, 0);
                } else {
                    fighter_advance(m, fighter);
                }
            }
        }
        break;
    }
    uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
    if (time2 >= 0x2A && time2 < 0xA4 && !(time2 & 3))
        object_dust(m, fighter);
}

/* $10:CB1A — S-CPU. État $AD (bas, bas-arrière, arrière, bas-arrière, bas, bas-avant, avant, Y, au sol). Trois colonnes de
 * lumière montent du sol l'une après l'autre, à 38, 70 puis 102 pixels du combattant ; +$F0 compte leurs étapes. */
void cell_state_ad(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, fighter_opponent(fighter));
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_27, 0x20);
        hd_w8(m, beam, 0);
        hd_w8(m, fighter + FT_WORK_0, 0);
    } else {
        if (time != 0x12) {
            if (time == 0x16) {
                fighter_palette_load(m, fighter, 0x14B);
                return;
            }
            if (time != 0x1E) {
                if (time == 0x22) {
                    fighter_palette_restore(m, fighter);
                } else {
                    switch (hd_r8(m, fighter + FT_WORK_0)) {
                    case 0:
                        if (time < 0x3B)
                            return;
                        break;
                    case 2:
                        beam_widen(m, fighter, 0x26);
                        if (beam_grow(m, fighter))
                            hd_add8(m, fighter + FT_WORK_0, 1);
                        return;
                    case 3:
                        beam_widen(m, fighter, 0x26);
                        if (beam_shrink(m, fighter)) {
                            hd_w8(m, beam, 0);
                            objects_clear(m, fighter);
                            fighter_advance(m, fighter);
                            hd_add8(m, fighter + FT_WORK_0, 1);
                        }
                        return;
                    case 4:
                        hd_w16(m, beam, 4);
                        hd_w16(m, beam + BM_Y, 0xC7);
                        hd_w16(m, beam + BM_Y2, 0xC8);
                        hd_w16(m, beam + BM_SIZE, 0);
                        hd_w16(m, beam + 0x0Cu, 0x100);
                        hd_w16(m, fighter + FT_WORK_2, 0);
                        beam_widen(m, fighter, 0x46);
                        hd_add8(m, fighter + FT_WORK_0, 1);
                        return;
                    case 5:
                        beam_widen(m, fighter, 0x46);
                        if (beam_grow(m, fighter))
                            hd_add8(m, fighter + FT_WORK_0, 1);
                        return;
                    case 6:
                        beam_widen(m, fighter, 0x46);
                        if (beam_shrink(m, fighter)) {
                            hd_w8(m, beam, 0);
                            objects_clear(m, fighter);
                            fighter_advance(m, fighter);
                            hd_add8(m, fighter + FT_WORK_0, 1);
                        }
                        return;
                    case 7:
                        hd_w16(m, beam, 4);
                        hd_w16(m, beam + BM_Y, 0xC7);
                        hd_w16(m, beam + BM_Y2, 0xC8);
                        hd_w16(m, beam + BM_SIZE, 0);
                        hd_w16(m, beam + 0x0Cu, 0x100);
                        hd_w16(m, fighter + FT_WORK_2, 0);
                        beam_widen(m, fighter, 0x66);
                        hd_add8(m, fighter + FT_WORK_0, 1);
                        return;
                    case 8:
                        beam_widen(m, fighter, 0x66);
                        if (beam_grow(m, fighter))
                            hd_add8(m, fighter + FT_WORK_0, 1);
                        return;
                    case 9:
                        beam_widen(m, fighter, 0x66);
                        if (beam_shrink(m, fighter)) {
                            hd_w8(m, beam, 0);
                            objects_clear(m, fighter);
                            fighter_advance(m, fighter);
                            hd_add8(m, fighter + FT_WORK_0, 1);
                        }
                        return;
                    case 0x0A:
                        return;
                    }
                    hd_w16(m, beam, 4);
                    hd_w16(m, beam + BM_Y, 0xC8);
                    hd_w16(m, beam + BM_Y2, 0xC8);
                    hd_w16(m, beam + BM_SIZE, 0);
                    hd_w16(m, beam + 0x0Cu, 0x100);
                    hd_w16(m, fighter + FT_WORK_2, 0);
                    beam_widen(m, fighter, 0x26);
                    hd_w16(m, G_SHAKE, 0x8220);
                    hd_add8(m, fighter + FT_WORK_0, 1);
                    hd_add8(m, fighter + FT_WORK_0, 1);
                }
                return;
            }
        }
        fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0x48));
    }
}

/* $10:CDC5 et $10:CDF7 — S-CPU. États $C0, $C1 (Y en vol ; B en vol). Avance de 4 pixels par trame entre les trames $0C et
 * $34. */
void cell_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x34:
        fighter_stop(m, fighter);
        break;
    }
}

/* $10:CE29 — S-CPU. État $C2 (haut + Y en vol). Monte de 4 pixels par trame à partir de la trame 6. */
void cell_state_c2(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_stop(m, fighter);
        state_rest(m, fighter);
    } else if (time == 6) {
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
    }
}

/* $10:CE4C — S-CPU. État $C3 (bas + B en vol). Descend de 4 pixels par trame à partir de la trame 6. */
void cell_state_c3(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_stop(m, fighter);
        state_rest(m, fighter);
    } else if (time == 6) {
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
    }
}

/* $10:CE6F — S-CPU. État $C8 (bas, bas-avant, avant, X, en vol). Avance en montant à partir de la trame 8, de moins en moins
 * vite. */
void cell_state_c8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        fighter_stop(m, fighter);
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x300);
        hd_w16(m, fighter + FT_SPEED_Y, -0x300);
        break;
    case 0x17:
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x200);
        break;
    case 0x27:
        fighter_forward(m, fighter, 0x100);
        hd_w16(m, fighter + FT_SPEED_Y, -0x100);
        break;
    }
}

/* $10:CEE4 — S-CPU. État $CA (bas, bas-arrière, arrière, X, en vol). Avance en descendant à partir de la trame $14, de moins
 * en moins vite. */
void cell_state_ca(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        fighter_stop(m, fighter);
        state_rest(m, fighter);
        break;
    case 0x14:
        fighter_forward(m, fighter, 0x300);
        hd_w16(m, fighter + FT_SPEED_Y, 0x300);
        break;
    case 0x1A:
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, 0x200);
        break;
    case 0x20:
        fighter_forward(m, fighter, 0x100);
        hd_w16(m, fighter + FT_SPEED_Y, 0x100);
        break;
    }
}

/* $10:CF59 — S-CPU. État $D1 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile à la
 * trame $12 ; l'état devient $D2 si l'adversaire est plus bas. Le code du combattant crée lui-même l'objet, à la place du
 * précédent ($04 de la famille 7) s'il existe encore. */
void cell_state_d1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        fighter_extra_palette_load(m, fighter, 0xF6);
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_w8(m, fighter + FT_STATE, 0xD2);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x4E, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_extra_palette_load(m, fighter, 0xF6);
        break;
    case 0x12: {
        uint16_t object = object_find_slot_0407(m, fighter);
        uint16_t value;
        if (!object) {
            uint16_t object2 = object_free_slot(m, fighter);
            if (!object2)
                return;
            value = object2;
        } else {
            value = object;
        }
        hd_w16(m, value, 0xAE7);
        hd_w16(m, value + 2u, 0);
        if (value & 0x10)
            hd_w16(m, value + 3u, 0x218);
        else
            hd_w16(m, value + 3u, 8);
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, value + 6u, hd_r16(m, fighter + FT_X_INT) - 0x10);
            hd_w16(m, value + 0x0Cu, 0xFD00);
        } else {
            hd_w16(m, value + 6u, hd_r16(m, fighter + FT_X_INT) + 0x10);
            hd_w16(m, value + 0x0Cu, 0x300);
        }
        hd_w16(m, value + 9u, hd_r16(m, fighter + FT_Y_INT) - 0x58);
        hd_w16(m, value + 4u, (hd_r8(m, fighter + FT_FACING) & 0x40) | hd_r16(m, value + 4u));
        hd_w16(m, value + 0x0Eu, 0xFD00);
        break;
    }
    }
}

/* $10:D027 — S-CPU. État $D2. Version de l'état $D1 vers le bas. */
void cell_state_d2(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x4E, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
        fighter_extra_palette_load(m, fighter, 0xF6);
        break;
    case 0x12: {
        uint16_t object = object_find_slot_0407(m, fighter);
        uint16_t value;
        if (!object) {
            uint16_t object2 = object_free_slot(m, fighter);
            if (!object2)
                return;
            value = object2;
        } else {
            value = object;
        }
        hd_w16(m, value, 0xAE7);
        hd_w16(m, value + 2u, 0);
        if (value & 0x10)
            hd_w16(m, value + 3u, 0x8218);
        else
            hd_w16(m, value + 3u, 0x8008);
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, value + 6u, hd_r16(m, fighter + FT_X_INT) - 0x20);
            hd_w16(m, value + 0x0Cu, 0xFD00);
        } else {
            hd_w16(m, value + 6u, hd_r16(m, fighter + FT_X_INT) + 0x20);
            hd_w16(m, value + 0x0Cu, 0x300);
        }
        hd_w16(m, value + 9u, hd_r16(m, fighter + FT_Y_INT) - 0x28);
        hd_w16(m, value + 4u, (hd_r8(m, fighter + FT_FACING) & 0x40) | hd_r16(m, value + 4u));
        hd_w16(m, value + 0x0Eu, 0x300);
        break;
    }
    }
}
