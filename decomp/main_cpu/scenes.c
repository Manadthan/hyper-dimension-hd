#include "scenes.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "movement.h"
#include "objects.h"
#include "reactions.h"
#include "sound.h"
#include "states.h"

/* Variables propres aux états, dont le rôle change de l'un à l'autre. */
enum { V0 = 0xF0, V1, V2, V3 };

static uint8_t v(const hd_machine *m, uint16_t fighter, int which) { return hd_r8(m, fighter + (uint32_t)which); }
static uint8_t bump(hd_machine *m, uint16_t fighter, int which)
{
    hd_add8(m, fighter + (uint32_t)which, 1);
    return v(m, fighter, which);
}

/* $0D:EBCC — S-CPU. Compte $0130 trames dans +$70, puis annonce la fin du fondu. */
void ko_fade(hd_machine *m, uint16_t fighter)
{
    hd_add16(m, fighter + FT_KO_TIME, 1);
    if (hd_r16(m, fighter + FT_KO_TIME) >= 0x130) {
        hd_w16(m, G_BRIGHTNESS, 0);
        hd_w16(m, G_BRIGHTNESS + 1, 0);
    }
}

/* --- Prises et techniques subies. Le numéro d'état est donné par la routine de l'adversaire. */

/* $0F:9E77 — S-CPU. Le rayon du combattant, s'il existe, suit sa position. */
void state_beam_follow(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    if (!hd_r8(m, beam))
        return;
    hd_w16(m, beam + 2, hd_r16(m, fighter + FT_X_INT));
    hd_w16(m, beam + 4, hd_r16(m, fighter + FT_Y_INT) - 0x28);
}

/* $0F:A3D5 — S-CPU. Tenu dans un rayon, puis lâché vers l'arrière avec $50 de dégâts. */
void state_released(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        hd_scripted_hit hit = {
            .damage = 0x50, .state = hd_r16(m, G_FLIGHT) ? 0x75 : 0x1B, .facing = hd_r16(m, fighter + FT_FACING) ^ 0x40,
            .speed_x = 0x200, .speed_y = 0xFC00, .stun = 5,
        };
        fighter_scripted_damage(m, fighter_opponent(fighter), &hit);
        hd_w8(m, G_FIGHT_STEP, 0x16);
        return;
    }
    uint32_t beam = beam_of(fighter);
    hd_w8(m, beam + 0x0A, 0x38 + (hd_r8(m, G_FRAME) & 1));
    hd_w16(m, beam + 2, hd_r16(m, fighter + FT_X_INT));
    hd_w16(m, beam + 4, hd_r16(m, fighter + FT_Y_INT) - 0x30);
}

/* $0F:A4B7 — S-CPU. Technique du personnage 3 : monter, frapper le sol, rebondir, retomber. */
void state_dive(hd_machine *m, uint16_t fighter)
{
    switch (hd_r16(m, fighter + FT_STATE_TIME)) {
    case 0x00:
        fighter_set_state(m, fighter, 0x4B);
        break;
    case 0x01:
        fighter_stop(m, fighter);
        break;
    case 0x02:
        hd_w16(m, fighter + FT_SPEED_Y, 0x200);
        break;
    case 0x04:
        hd_w8(m, fighter + FT_STATE_TIME, 0x03);   /* attend le sol */
        if (!fighter_landed(m, fighter))
            break;
        hd_w8(m, fighter + FT_STATE_TIME, 0x17);
        object_dust(m, fighter);
        fighter_sound(m, fighter, 0x0D);
        fighter_stop(m, fighter);
        hd_w16(m, G_SHAKE, 0x8208);
        break;
    case 0x18:
        hd_w16(m, fighter + FT_SPEED_Y, 0xFC00);
        break;
    case 0x1D:
        hd_w8(m, fighter + FT_STATE_TIME, 0x1C);
        if (!fighter_landed(m, fighter))
            break;
        hd_w8(m, fighter + FT_STATE_TIME, 0x20);
        fighter_sound(m, fighter, 0x0D);
        fighter_stop(m, fighter);
        break;
    case 0x28:
        fighter_advance(m, fighter_opponent(fighter));
        break;
    }
}

/* $0F:A560 — S-CPU. Suite : attend que l'adversaire soit relevé. */
void state_dive_end(hd_machine *m, uint16_t fighter)
{
    switch (hd_r16(m, fighter + FT_STATE_TIME)) {
    case 0x00:
        state_rest(m, fighter);
        break;
    case 0x01:
        fighter_stop(m, fighter);
        break;
    case 0x9E:
        hd_w16(m, fighter + FT_STATE_TIME, hd_r8(m, fighter_opponent(fighter) + FT_PHASE) < 0x2A ? 0x9D : 0xA6);
        break;
    }
}

/* $0F:A5A8 — S-CPU. Vaincu par la technique du personnage 1 ($20:DCD6). L'original met le bit 3 de $28 à l'adresse laissée
 * dans Y par la lecture de l'animation, au lieu de celle de l'adversaire : il modifie un octet quelconque. */
void state_carried(hd_machine *m, uint16_t fighter, uint16_t left_in_y)
{
    enum { HEIGHT = 0x58 };
    uint16_t y = hd_r16(m, fighter + FT_Y_INT), other = fighter_opponent(fighter);
    switch (hd_r8(m, fighter + FT_FRAME_TIME)) {
    case 0x00:
        hd_w16(m, fighter + FT_Y_INT, y + 1);
        break;
    case 0xF1:
        if (y >= HEIGHT) {
            hd_w16(m, fighter + FT_Y_INT, y - (hd_r8(m, fighter) == 7 ? 4 : 3));
        } else {
            hd_w16(m, fighter + FT_Y_INT, HEIGHT);
            fighter_advance(m, fighter);
        }
        break;
    case 0xF3:
        hd_add16(m, fighter + FT_Y, 0x80);
        break;
    case 0xF4:
        if (hd_r16(m, fighter + FT_SPEED_Y) & 0x8000)
            break;
        hd_w16(m, fighter + V0, hd_r16(m, fighter + FT_SPEED_X));
        hd_w16(m, fighter + V2, hd_r16(m, fighter + FT_SPEED_Y));
        fighter_stop(m, fighter);
        hd_set8(m, left_in_y + FT_FLAGS_28, 8);
        fighter_advance(m, fighter);
        bump(m, other, V0);
        hd_w8(m, G_FIGHT_STEP, 0x1C);
        break;
    }
}

/* $0F:A64B — S-CPU. Secoué, l'image se déplaçant de 2 pixels. */
void state_shaken(hd_machine *m, uint16_t fighter)
{
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_advance(m, fighter_opponent(fighter));
        fighter_set_state(m, fighter, 0x57);
        return;
    }
    if (time == 1)
        fighter_sound(m, fighter, 0x44);
    hd_w16(m, fighter + FT_DRAW_X, (hd_r8(m, G_FRAME) & 4) >> 1);
}

/* $0F:A92F — S-CPU. Clignote entre les palettes $0115 et $0116, sans changer la palette de combat. */
static void absorbed_blink(hd_machine *m, uint16_t fighter)
{
    fighter_palette_load(m, fighter, hd_r8(m, G_FRAME) & 4 ? 0x116 : 0x115);
    hd_w16(m, G_TRANSFERS, (hd_r16(m, G_TRANSFERS) & ~0x40) | 0x80);
}

/* Fin de l'absorption : la chute, vers l'avant, à la hauteur du sol ou après 16 trames en vol. */
static bool absorbed_released(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, G_FLIGHT))
        return hd_r8(m, fighter + FT_Y_INT) >= 0xC8;
    return bump(m, fighter, V2) >= 0x10 || hd_r8(m, fighter + FT_Y_INT) >= 0xDF;
}

/* $0F:A67F — S-CPU. Pris dans le rayon de l'adversaire, attiré vers lui, puis jeté. +$F0 est l'étape. */
void state_absorbed(hd_machine *m, uint16_t fighter)
{
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    uint16_t other = fighter_opponent(fighter);
    uint32_t beam = beam_of(fighter);
    bool flight = hd_r8(m, G_FLIGHT);
    if (time == 1) {
        hd_w16(m, fighter + V0, 0);
        hd_w16(m, fighter + V2, 0);
        return;
    }
    if (time < 0x60) {
        absorbed_blink(m, fighter);
        return;
    }
    switch (v(m, fighter, V0)) {
    case 0:
        fighter_palette_restore(m, fighter);
        bump(m, fighter, V0);
        fighter_advance(m, other);
        fighter_sound(m, fighter, 0x25);
        break;
    case 1: {                                      /* le rayon s'ouvre */
        uint8_t width = (uint8_t)(hd_r8(m, beam + 0x0A) + 1);
        hd_w8(m, beam + 1, 0);
        if (width < 0x30) {
            hd_w8(m, beam + 0x0A, width);
            break;
        }
        fighter_advance(m, fighter);
        bump(m, fighter, V0);
        hd_w16(m, fighter + FT_Y_INT, hd_r16(m, other + FT_Y_INT) - 0x28);
        break;
    }
    case 2:
        hd_set8(m, fighter + FT_FLAGS_27, 1);
        bump(m, fighter, V0);
        break;
    case 3: {                                      /* il se referme */
        uint8_t width = (uint8_t)(hd_r8(m, beam + 0x0A) - 1);
        if (width >= 8) {
            hd_w8(m, beam + 0x0A, width);
            break;
        }
        hd_w8(m, beam, 0);
        fighter_advance(m, other);
        bump(m, fighter, V0);
        break;
    }
    case 4:                                        /* secoué pendant 48 trames */
        hd_w16(m, fighter + FT_DRAW_X, (hd_r8(m, G_FRAME) & 1) << 1);
        if (bump(m, fighter, V2) < 0x30)
            break;
        hd_w16(m, fighter + FT_DRAW_X, 0);
        hd_w16(m, fighter + V2, 0);
        bump(m, fighter, V0);
        break;
    case 5: {                                      /* attiré au-dessus de l'adversaire */
        uint16_t x = hd_r16(m, fighter + FT_X_INT), gap = (uint16_t)(x - hd_r16(m, other + FT_X_INT));
        if (gap & 0x8000)
            gap = (uint16_t)-gap;
        if (gap < 6)
            hd_add16(m, fighter + V2, 1);
        else
            hd_w16(m, fighter + FT_X_INT, hd_r8(m, other + FT_FACING) & 0x40 ? x + 4 : x - 4);
        if ((uint16_t)(hd_r16(m, other + FT_Y_INT) - 0x45) < hd_r16(m, fighter + FT_Y_INT)) {
            hd_add16(m, fighter + FT_Y_INT, -2);
            break;
        }
        if (!hd_r16(m, fighter + V2))
            break;
        hd_w16(m, fighter + V2, 0);
        bump(m, fighter, V0);
        fighter_advance(m, fighter);
        fighter_advance(m, other);
        break;
    }
    case 7:                                        /* jeté : il touche le sol ou s'éloigne */
        if (!absorbed_released(m, fighter))
            break;
        if (!flight) {
            fighter_sound(m, fighter, 0x4C);
            hd_w16(m, fighter + FT_Y_INT, 0xC8);
            hd_w16(m, fighter + FT_SPEED_Y, 0xF800);
        } else {
            if (v(m, fighter, V2) < 0x10)
                hd_w16(m, fighter + FT_Y_INT, 0xDF);
            hd_w16(m, fighter + FT_SPEED_Y, 0x200);
            hd_w16(m, fighter + V2, 0x200);
        }
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) & 0x40 ? 0x200 : 0xFE00);
        bump(m, fighter, V0);
        break;
    case 8: {
        if (!absorbed_released(m, fighter))
            break;
        hd_clear8(m, fighter + FT_FLAGS_27, 1);
        fighter_sound(m, fighter, 0x30);
        fighter_sound(m, other, 0x0A);
        hd_scripted_hit hit = {
            .damage = 0x37, .state = flight ? 0x75 : 0x1B, .facing = hd_r16(m, other + FT_FACING),
            .speed_x = 0x280, .speed_y = flight ? 0 : 0xF900, .stun = 6,
        };
        fighter_scripted_damage(m, other, &hit);
        uint16_t object = object_free_slot(m, fighter);
        if (object) {
            object_spawn(m, object, 0x178A, hd_r16(m, fighter + FT_X_INT), (uint16_t)(hd_r16(m, fighter + FT_Y_INT) - 8));
            hd_w8(m, G_FIGHT_STEP, 0x16);
        }
        break;
    }
    }
}

/* --- Duel de rayons. L'un tire, l'autre se défend ; chacun choisit sans voir l'autre, et les rôles s'échangent
 * après deux passages. */

/* Après un échange : on recommence, ou bien les rôles changent au deuxième. */
static void duel_again(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    bool swap = bump(m, fighter, V1) >= 2;
    fighter_set_state(m, fighter, swap ? 0xE4 : 0xE5);
    hd_w8(m, fighter + V0, swap ? 0xE0 : 0);
    fighter_set_state(m, other, swap ? 0xE3 : 0xE0);
    hd_w8(m, other + V0, swap ? 0xE5 : 0);
}

static void duel_choose(hd_machine *m, uint16_t fighter, uint8_t waits_for, uint8_t stronger, uint8_t weaker, uint8_t first, uint8_t second)
{
    uint16_t other = fighter_opponent(fighter);
    int frame = hd_r8(m, G_FRAME) & 3;
    switch (v(m, fighter, V0)) {
    case 0:                                        /* l'autre est-il prêt ? */
        if (hd_r8(m, other + FT_STATE) == waits_for)
            bump(m, fighter, V0);
        break;
    case 1:                                        /* appel : la palette clignote */
        if (stronger || weaker) {
            hd_add8(m, fighter + V0, stronger ? 2 : 1);
            fighter_palette_restore(m, fighter);
        } else if (frame == 0) {
            fighter_palette_flash(m, fighter, 0x7FFF, 0x180);
        } else if (frame == 2) {
            fighter_palette_restore(m, fighter);
        }
        break;
    case 2:
    case 3:                                        /* attend le choix de l'autre */
        if (v(m, other, V0) >= 2)
            fighter_set_state(m, fighter, v(m, fighter, V0) == 2 ? first : second);
        break;
    }
}

/* $0F:AA84 — S-CPU. Celui qui tire : A pour un grand tir ($E2), B pour trois petits ($E1). */
void state_duel_attacker(hd_machine *m, uint16_t fighter)
{
    fighter_hover_step(m, fighter);
    duel_choose(m, fighter, 0xE5, hd_r8(m, fighter + FT_HELD_RAW) & 0x80, hd_r8(m, fighter + FT_HELD_RAW + 1u) & 0x80, 0xE2, 0xE1);
}

/* $0F:AB60 — S-CPU. Celui qui se défend : Y dévie les trois petits tirs ($E6), X esquive le grand ($E9). */
void state_duel_defender(hd_machine *m, uint16_t fighter)
{
    fighter_hover_slow(m, fighter);
    duel_choose(m, fighter, 0xE0, hd_r8(m, fighter + FT_HELD_RAW + 1u) & 0x40, hd_r8(m, fighter + FT_HELD_RAW) & 0x40, 0xE6, 0xE9);
}

/* $0F:AB15 — S-CPU. */
void state_duel_move_up(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME)) {
        hd_add8(m, fighter + FT_Y_INT, -1);
        return;
    }
    fighter_set_state(m, fighter, 0xE5);
    hd_w16(m, fighter + V0, 0);
    hd_w16(m, fighter + V2, 0);
}

/* $0F:AB2D — S-CPU. Fin de la scène : le duel reprend, ou bien les deux combattants le quittent. */
void state_duel_move_down(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME)) {
        hd_add8(m, fighter + FT_Y_INT, 1);
    } else if (v(m, fighter, V0) == 0xE0) {
        fighter_set_state(m, fighter, 0xE0);
        hd_w16(m, fighter + V0, 0);
        hd_w16(m, fighter + V2, 0);
    } else {
        fighter_set_state(m, fighter, 0xEC);
        fighter_set_state(m, fighter_opponent(fighter), 0xEC);
    }
}

/* $0F:AD6D — S-CPU. Dégât fixe ; le vaincu tombe (état $EA). */
static void duel_damage(hd_machine *m, uint16_t fighter, uint8_t damage)
{
    damage_apply_modifiers(m, fighter, damage);
    int ki = (int16_t)(hd_r16(m, fighter + FT_KI) - hd_r16(m, fighter + FT_DAMAGE));
    hd_w16(m, fighter + FT_KI, ki > 0 ? ki : 0);
    if (ki > 0)
        return;
    fighter_set_state(m, fighter, 0xEA);
    fighter_knocked_out(m, fighter);
    fighter_sound(m, fighter, 0x0A);
    hd_w16(m, fighter + V0, 0xFE00);
    hd_w16(m, fighter + FT_RECOIL_Y, 0);
    hd_w16(m, fighter + V2, 0);
    hd_w16(m, fighter + V3, 0);
    hd_w16(m, fighter + FT_SPEED_X, 0);
    hd_w16(m, fighter + FT_RECOIL_X, 0);
}

/* Place du tir `index` de l'adversaire, une sur deux. */
static uint32_t shot_at(uint16_t fighter, int index)
{
    return (uint32_t)(OBJECTS + (fighter == PLAYER_1 ? OBJECT_SIZE : 0) + index * 2 * OBJECT_SIZE);
}

/* $0F:ACB1 — S-CPU. Trois tirs reçus, 20 de dégât chacun (table $0F:AD59 : la même valeur pour tous les personnages). */
void state_duel_struck(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    if (hd_r8(m, beam))
        hd_add8(m, beam + 0x0A, 2);
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        duel_again(m, fighter);
        return;
    }
    if (hd_r8(m, fighter + FT_STATE) != 0xE7 || (time != 0x42 && time != 0x56 && time != 0x6A))
        return;
    uint16_t other = fighter_opponent(fighter);
    hd_w8(m, shot_at(fighter, (time - 0x42) / 0x14), 0);
    duel_damage(m, fighter, hd_r8(m, 0x0FAD59 + hd_r8(m, other) * 2u));
}

/* $0F:ABEF — S-CPU. Il dévie les trois tirs dans une direction au hasard ($0F:AC71 : 16 vecteurs). */
void state_duel_deflect(hd_machine *m, uint16_t fighter)
{
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        if (hd_r8(m, fighter_opponent(fighter) + FT_STATE) == 0xE1)
            state_duel_struck(m, fighter);
        else
            fighter_set_state(m, fighter, 0xE8);
        return;
    }
    if (time == 0x40 || time == 0x54 || time == 0x68) {
        uint32_t vector = 0x0FAC71 + (hd_r8(m, G_RANDOM) & 15) * 4u;
        uint32_t shot = shot_at(fighter, (time - 0x40) / 0x14);
        hd_w16(m, shot + OB_SPEED_X, hd_r16(m, vector));
        hd_w16(m, shot + OB_SPEED_Y, hd_r16(m, vector + 2));
    }
    state_duel_struck(m, fighter);
}

/* $0F:ADA4 — S-CPU. Un seul grand tir : 100 de dégât (table $0F:AE00). */
void state_duel_blasted(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    if (!hd_r8(m, beam + 1)) {
        hd_add8(m, beam + 0x0A, 1);
        if (hd_r8(m, beam + 0x0A) >= 0x30)
            hd_add8(m, beam + 1, 1);
    }
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, 0xE4);
        hd_w8(m, fighter + V0, 0x60);
    } else if (time == 0x41) {
        hd_w8(m, fighter == PLAYER_1 ? OBJECTS + OBJECT_SIZE : OBJECTS, 0);
        duel_damage(m, fighter, hd_r8(m, 0x0FAE00 + hd_r8(m, fighter_opponent(fighter)) * 2u));
    }
}

/* $0F:AE14 — S-CPU. Esquive : un pas en arrière, puis retour, si l'autre a choisi le grand tir. */
void state_duel_dodge(hd_machine *m, uint16_t fighter)
{
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        duel_again(m, fighter);
    } else if (time == 1) {
        if (hd_r8(m, fighter_opponent(fighter) + FT_STATE) != 0xE2)
            fighter_set_state(m, fighter, 0xE7);
    } else if (time >= 0x40 && time < 0x60) {
        bool left = hd_r8(m, fighter + FT_FACING) & 0x40;
        hd_add16(m, fighter + FT_X_INT, left == (time >= 0x50) ? 1 : -1);
    }
}

/* $0F:AE9D — S-CPU. Prépare le duel ; les adresses des deux camps sont dans +$F0 et +$F2 du joueur 2, qui seul agit. */
void state_duel_start(hd_machine *m, uint16_t fighter)
{
    if (fighter != PLAYER_2)
        return;
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 2) {
        for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE)
            hd_w8(m, at, 0);
        fighter_extra_graphics_load(m, fighter, 0x33, 0x6C00);
        fighter_extra_palette_load(m, PLAYER_1, 0xE2);
    } else if (!time) {
        uint16_t top = hd_r16(m, PLAYER_2 + V0);
        fighter_set_state(m, top, 0xE0);
        fighter_stop(m, top);
        fighter_set_state(m, hd_r16(m, PLAYER_2 + V2), 0xE3);
    }
}

/* $0F:AF01 — S-CPU. Remet les tuiles de chacun, puis tous deux au repos. */
void state_duel_over(hd_machine *m, uint16_t fighter)
{
    if (fighter != PLAYER_2)
        return;
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        fighter_set_state(m, PLAYER_1, 0x60);
        fighter_set_state(m, PLAYER_2, 0x60);
        break;
    case 2:
        fighter_extra_restore(m, PLAYER_1);
        break;
    case 3:
        fighter_extra_restore(m, PLAYER_2);
        break;
    }
}

/* $0F:AF3D — S-CPU. Les deux combattants s'écartent à la même hauteur, jusqu'à $80 pixels. Le moins fort est en haut. */
void state_duel_approach(hd_machine *m, uint16_t fighter)
{
    if (fighter != PLAYER_2)
        return;
    uint16_t x1 = hd_r16(m, PLAYER_1 + FT_X_INT), x2 = hd_r16(m, PLAYER_2 + FT_X_INT);
    if (hd_r8(m, fighter + FT_STATE_TIME) == 1) {
        uint16_t y = (uint16_t)(hd_r16(m, PLAYER_1 + FT_Y_INT) + hd_r16(m, PLAYER_2 + FT_Y_INT)) >> 1;
        hd_w16(m, PLAYER_1 + FT_Y_INT, y);
        hd_w16(m, PLAYER_2 + FT_Y_INT, y);
        uint16_t left = x1 < x2 ? PLAYER_1 : PLAYER_2, right = fighter_opponent(left);
        hd_w16(m, right + FT_X_INT, hd_r16(m, left + FT_X_INT) + 0x20);
        hd_w16(m, left + FT_SPEED_X, 0xFD00);
        hd_w16(m, right + FT_SPEED_X, 0x300);
        return;
    }
    uint16_t gap = (uint16_t)(x1 - x2);
    if (gap & 0x8000)
        gap = (uint16_t)-gap;
    if (gap < 0x80)
        return;
    hd_w16(m, PLAYER_1 + V0, 0);
    hd_w16(m, PLAYER_1 + V2, 0);
    uint16_t top = hd_r16(m, PLAYER_1 + FT_KI) < hd_r16(m, PLAYER_2 + FT_KI) ? PLAYER_1 : PLAYER_2;
    uint16_t bottom = fighter_opponent(top);
    hd_w16(m, PLAYER_2 + V0, top);
    hd_w16(m, PLAYER_2 + V2, bottom);
    fighter_set_state(m, top, 0xEB);
    fighter_stop(m, top);
    fighter_set_state(m, bottom, 0xEB);
    fighter_stop(m, bottom);
}

/* --- Choc de deux attaques */

/* $0F:B0A7 — S-CPU. +$F1 : 16 trames après un appui sur un bouton d'attaque, sinon décompte. */
static void clash_watch_buttons(hd_machine *m, uint16_t fighter)
{
    if (v(m, fighter, V1))
        hd_add8(m, fighter + V1, -1);
    if (hd_r16(m, fighter + FT_NEW_RAW) & 0xC0C0)
        hd_w8(m, fighter + V1, 0x10);
}

/* Dernière phase : le premier qui appuie sans avoir appuyé trop tôt gagne ; sinon, après 60 trames, repos. */
static void clash_decide(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_SPEED_X, 0);
    hd_w8(m, I_BEAM_1, 0);
    hd_w8(m, I_BEAM_2, 0);
    if (v(m, fighter, V1))
        hd_add8(m, fighter + V1, -1);
    else if (hd_r16(m, fighter + FT_NEW_RAW) & 0xC0C0)
        hd_w8(m, fighter + V2, (fighter >> 8) & 3);
    if (fighter != PLAYER_2)
        return;
    if (bump(m, fighter, V3) >= 0x3C) {
        state_rest(m, PLAYER_1);
        state_rest(m, PLAYER_2);
        return;
    }
    int pressed = v(m, PLAYER_1, V2) | v(m, PLAYER_2, V2);
    if (pressed == 3) {                            /* ensemble : on recommence */
        hd_w8(m, PLAYER_1 + V2, 0);
        hd_w8(m, PLAYER_2 + V2, 0);
    } else if (pressed) {
        uint16_t loser = v(m, PLAYER_2, V2) ? PLAYER_1 : PLAYER_2;
        fighter_advance(m, fighter_opponent(loser));
        fighter_set_state(m, loser, 0xFE);
    }
}

/* $0F:AFF1 — S-CPU. +$F0 compte les échanges ; au quatrième, ou plus tôt au hasard, les deux combattants reculent. */
void state_clash(hd_machine *m, uint16_t fighter)
{
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, hd_r8(m, 0x0FB163 + hd_r8(m, fighter)));
        return;
    }
    bool again = time == 0x40 && v(m, fighter, V0) < 4;
    if (again) {
        bump(m, fighter, V0);
        hd_w8(m, fighter + FT_STATE_TIME, 1);
        hd_w8(m, fighter + FT_SOUNDS_DONE, 0);
        hd_w16(m, fighter + FT_OBJECTS_DONE, 0);
    } else if (time == 1 && fighter == PLAYER_2) { /* face à face, à $1C pixels du milieu */
        uint16_t x1 = hd_r16(m, PLAYER_1 + FT_X_INT), x2 = hd_r16(m, PLAYER_2 + FT_X_INT);
        uint16_t middle = (uint16_t)(x1 + x2) >> 1, right = x1 >= x2 ? PLAYER_1 : PLAYER_2;
        hd_w16(m, right + FT_X_INT, middle + 0x1C);
        hd_w16(m, fighter_opponent(right) + FT_X_INT, middle - 0x1C);
    }
    if (again || time == 1)
        hd_w8(m, beam_of(fighter), 0);
    if (v(m, fighter, V0) < 4) {
        clash_watch_buttons(m, fighter);
        if (fighter != PLAYER_2 || v(m, fighter, V0) < 2 || (hd_r8(m, G_RANDOM) & 7))
            return;
        for (uint32_t each = PLAYER_1; each <= PLAYER_2; each += 0x100) {
            hd_w8(m, each + FT_STATE_TIME, 0x3F);
            hd_w8(m, each + V0, 4);
            hd_w8(m, each + 0x6E, 8);
            hd_w8(m, each + 0x6C, 8);
        }
        return;
    }
    if (hd_r8(m, fighter + FT_STATE_TIME) < 0x51) {
        clash_watch_buttons(m, fighter);
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? 0x200 : 0xFE00);
    } else if (hd_r8(m, fighter + FT_FRAME_TIME) == 0xF0) {
        clash_decide(m, fighter);
    }
}

/* --- Fin du round et reprise */

/* $0F:B21E — S-CPU. Remet les tuiles du joueur 1, puis les deux combattants au repos au temps +$F0. */
void state_reload(hd_machine *m, uint16_t fighter)
{
    if (fighter != PLAYER_2)
        return;
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1)
        fighter_extra_restore(m, PLAYER_1);
    if (time)
        return;
    uint8_t rest = hd_r8(m, G_FLIGHT) ? 0x60 : 0;
    for (int i = 0; i < 2; i++) {
        uint16_t each = i ? PLAYER_2 : PLAYER_1;
        fighter_set_state(m, each, rest);
        hd_w16(m, each + FT_STATE_TIME, hd_r16(m, each + V0));
    }
}

/* $0F:B263 — S-CPU. Affiche le KO, attend que l'objet disparaisse, puis fait saluer le vainqueur ($3E au sol, $82 en vol).
 * Si les deux ont perdu, le fondu est déclaré fini et le bit 5 de $30B0 le signale. */
void state_round_over(hd_machine *m, uint16_t fighter)
{
    if (fighter != PLAYER_2)
        return;
    for (uint32_t each = PLAYER_1; each <= PLAYER_2; each += 0x100) {
        int state = hd_r8(m, each + FT_STATE);
        if (state == 0x3E || state == 0x82)
            return;
    }
    int time = hd_r8(m, fighter + FT_STATE_TIME);
    uint16_t ki1 = hd_r16(m, PLAYER_1 + FT_KI), ki2 = hd_r16(m, PLAYER_2 + FT_KI);
    if (!time)
        return;
    if (time == 1) {
        fighter_extra_graphics_load(m, fighter, 0x34, 0x6B00);
        hd_w8(m, I_BEAM_1, 0);
        hd_w8(m, I_BEAM_2, 0);
    } else if (time == 2) {
        object_spawn_on_screen(m, ki1 | ki2 ? 2 : 1);
    } else if (!hd_r8(m, OBJECTS)) {
        if (!(ki1 | ki2)) {
            hd_set8(m, I_FLAGS, 0x20);
            hd_w16(m, G_BRIGHTNESS, 0);
            return;
        }
        uint16_t winner = ki2 ? PLAYER_2 : PLAYER_1;
        fighter_set_state(m, winner, hd_r8(m, G_FLIGHT) ? 0x82 : 0x3E);
        hd_w16(m, winner + FT_KO_TIME, 0);
        hd_clear8(m, I_FLAGS, 0x20);
    }
}

/* $0F:B31B — S-CPU. Le vainqueur salue jusqu'au fondu. */
void state_victory(hd_machine *m, uint16_t fighter) { ko_fade(m, fighter); }
