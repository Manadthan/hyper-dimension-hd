#include "reactions.h"
#include "commands.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "movement.h"
#include "objects.h"
#include "sound.h"
#include "states.h"
#include "walk.h"

enum { GROUND_LOW = 0xC8 };        /* octet bas de la hauteur du sol */

/* --- Outils */

/* Fragment répété dans l'original, par exemple en $0F:A0E0 — S-CPU. */
void fighter_turn_around(hd_machine *m, uint16_t fighter) { hd_w8(m, fighter + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40); }

/* Fragment répété dans l'original, par exemple en $0F:A0D5 — S-CPU. Se retourne aussitôt, sans animation. */
void fighter_turn_if_behind(hd_machine *m, uint16_t fighter)
{
    if (fighter_turn_check(m, fighter, true))
        fighter_turn_around(m, fighter);
}

/* Fragment répété dans l'original, par exemple en $0F:A547 — S-CPU. L'animation passe à l'étape suivante : les durées $F0 et
 * plus attendent ce signal. */
void fighter_advance(hd_machine *m, uint16_t fighter)
{
    hd_w8(m, fighter + FT_FRAME_TIME + 1u, hd_r8(m, fighter + FT_FRAME_TIME) + 1);
}

/* Fragment répété dans l'original, par exemple en $0F:A161 — S-CPU. */
void fighter_palette_restore(hd_machine *m, uint16_t fighter)
{
    fighter_palette_load(m, fighter, hd_r16(m, fighter + FT_PALETTE));
}

/* $0D:EBB8 — S-CPU. Vaincu à terre : la fin du round peut suivre. */
void fighter_down(hd_machine *m, uint16_t fighter)
{
    hd_set8(m, fighter + FT_FLAGS_28, 0x20);
    hd_clear8(m, I_FLAGS, 2);
    fighter_draw_behind(m, fighter);
}

/* $0D:EC12 — S-CPU. Rebond : le quart de la vitesse de chute, borné à -$0200, et l'image tremble. */
void fighter_bounce(hd_machine *m, uint16_t fighter)
{
    uint16_t up = (uint16_t)-(hd_r16(m, fighter + FT_LANDING_SPEED) >> 2);
    if (up > 0xFE00)
        up = 0xFE00;
    hd_w16(m, fighter + FT_SPEED_Y, up);
    hd_w16(m, G_SHAKE, 0x8108);                    /* l'original prévoit aussi $8008, pour une valeur jamais atteinte */
}

static void slow_down(hd_machine *m, uint32_t speed)
{
    int value = (int16_t)hd_r16(m, speed);
    if (value > 0)
        value = value > 0x40 ? value - 0x40 : 0;
    else if (value < 0)
        value = value < -0x40 ? value + 0x40 : 0;
    hd_w16(m, speed, value);
}

/* $0D:EC5F — S-CPU. Glissade : vitesse et recul horizontaux perdent $40 par trame. */
void fighter_friction(hd_machine *m, uint16_t fighter)
{
    slow_down(m, fighter + FT_RECOIL_X);
    slow_down(m, fighter + FT_SPEED_X);
}

/* $0F:A10D — S-CPU. Retour à la position accroupie, animation déjà avancée ($0F:A124 donne le temps par personnage). */
void state_rest_crouched(hd_machine *m, uint16_t fighter)
{
    fighter_set_state(m, fighter, 0x03);
    fighter_stop(m, fighter);
    hd_w8(m, fighter + FT_STATE_TIME, hd_r8(m, 0x0FA124 + hd_r8(m, fighter)));
}

/* Bit 7 de +$26 : la palette varie depuis un coup. La fin de la réaction la rétablit. */
static void hit_palette_end(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, fighter + FT_FLAGS_26) & 0x80))
        return;
    hd_clear8(m, fighter + FT_FLAGS_26, 0x80);
    fighter_palette_restore(m, fighter);
}

/* --- Charge du ki */

/* $0F:A020 — S-CPU. Un son toutes les 8 trames, 5 de ki toutes les 26 ; suite commune des états de charge. */
void fighter_charge(hd_machine *m, uint16_t fighter)
{
    int frame = hd_r8(m, G_FRAME), character = hd_r8(m, fighter);
    if (!(frame & 7))
        fighter_sound(m, fighter, character == 8 ? 0x46 : character == 9 ? 0x17 : 0x19);
    if (frame & 1)
        return;
    if (hd_r16(m, fighter + 0x66u) == 12) {
        uint16_t ki = (uint16_t)(hd_r16(m, fighter + FT_KI) + 5), most = hd_r16(m, fighter + FT_KI_MAX);
        hd_w16(m, fighter + FT_KI, ki < most ? ki : most);
        hd_w16(m, fighter + 0x66u, 0xFFFF);
    }
    hd_add16(m, fighter + 0x66u, 1);
}

/* $0F:A072 — S-CPU. Palette de charge, huit numéros après la palette normale. */
void fighter_charge_palette(hd_machine *m, uint16_t fighter)
{
    fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 8));
}

/* --- États sans action */

/* $0F:9E75, $0F:A3BE, $0F:A3CF, $0F:A3D1, $0F:A3D3, $0F:A4B5, $0F:A67D, $0F:AB13, $0F:AFEF, $0F:B21C — S-CPU. Rien : seule
 * l'animation agit, ou bien l'adversaire qui tient ce combattant. */
void state_idle(hd_machine *m, uint16_t fighter)
{
    (void)m;
    (void)fighter;
}

/* $0F:A954 — S-CPU. Attaquer, charger ou bouger. */
void state_acting(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !fighter_try_charge(m, fighter))
        fighter_try_walk(m, fighter);
}

static bool state_over(const hd_machine *m, uint16_t fighter)
{
    return !hd_r16(m, fighter + FT_STATE_TIME);
}

/* $0F:AA54, $0F:AA6C, $0F:AA78, $20:BDF8, $20:BE04 — S-CPU. Coup simple : retour au repos à la fin de l'animation. */
void state_ending(hd_machine *m, uint16_t fighter)
{
    if (state_over(m, fighter))
        state_rest(m, fighter);
}

/* $0F:AA60 — S-CPU. La même chose, accroupi. */
void state_ending_crouched(hd_machine *m, uint16_t fighter)
{
    if (state_over(m, fighter))
        state_rest_crouched(m, fighter);
}

/* $20:BABA — S-CPU. Coup donné en sautant : réception, ou suite du saut. */
void state_ending_jump(hd_machine *m, uint16_t fighter)
{
    if (fighter_landed(m, fighter)) {
        state_land(m, fighter);
    } else if (state_over(m, fighter)) {
        hd_add8(m, fighter + FT_JUMP_ATTACKS, 1);            /* $0F:B16D */
        state_jump_begin(m, fighter);
    }
}

/* --- Garde et saut */

/* $0F:A081 — S-CPU. Garde tenue : libre d'agir après 4 trames. */
void state_guarding(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 4)
        state_acting(m, fighter);
}

/* $0F:A099 — S-CPU. Copie de $0F:A081. */
void state_guarding_crouched(hd_machine *m, uint16_t fighter) { state_guarding(m, fighter); }

static void guard_start(hd_machine *m, uint16_t fighter, uint8_t next)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_stop(m, fighter);
        fighter_guard_clear(m, fighter);
        fighter_set_state(m, fighter, next);
        fighter_stop(m, fighter);
        hd_w8(m, fighter + FT_NO_THROW_TIME, 4);
    }
    fighter_turn_if_behind(m, fighter);
}

/* $0F:A0B1 — S-CPU. Coup bloqué debout ou en vol, puis garde tenue. */
void state_guard_start(hd_machine *m, uint16_t fighter) { guard_start(m, fighter, hd_r8(m, G_FLIGHT) ? 0x72 : 0x0D); }

/* $0F:A0E4 — S-CPU. Accroupi. */
void state_guard_crouched_start(hd_machine *m, uint16_t fighter) { guard_start(m, fighter, 0x0F); }

/* $0F:B174 — S-CPU. État de saut, pris après l'appel des jambes : phase et temps propres à chaque personnage. */
void state_jump_begin(hd_machine *m, uint16_t fighter)
{
    static const struct { uint8_t phase, time; } STARTS[10] = {
        { 4, 0x22 }, { 2, 0x1C }, { 4, 0x22 }, { 3, 0x20 }, { 2, 0x22 }, { 1, 0x10 }, { 5, 0x38 }, { 2, 0x1B }, { 2, 0x14 }, { 4, 0x1F },
    };
    int character = hd_r8(m, fighter);
    fighter_set_state(m, fighter, 0x05);
    hd_w8(m, fighter + FT_PHASE, STARTS[character].phase);
    hd_w8(m, fighter + FT_PHASE + 1u, STARTS[character].phase);
    hd_w8(m, fighter + FT_STATE_TIME, STARTS[character].time);
}

/* $0F:A12E — S-CPU. Coup bloqué en l'air, puis suite du saut. */
void state_jump_start(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME)) {
        fighter_turn_if_behind(m, fighter);
        return;
    }
    fighter_stop(m, fighter);
    fighter_guard_clear(m, fighter);
    state_jump_begin(m, fighter);
}

/* --- Coups reçus */

/* $0F:A14C — S-CPU. Debout ou en vol. */
void state_hit(hd_machine *m, uint16_t fighter)
{
    if (!state_over(m, fighter))
        return;
    fighter_stop(m, fighter);
    hit_palette_end(m, fighter);
    state_rest(m, fighter);
}

/* $0F:A16E — S-CPU. Accroupi. */
void state_hit_crouched(hd_machine *m, uint16_t fighter)
{
    if (!state_over(m, fighter))
        return;
    fighter_stop(m, fighter);
    hit_palette_end(m, fighter);
    state_rest_crouched(m, fighter);
}

/* $0F:AA21 — S-CPU. Coup fort en vol : étourdi pendant 300 trames. */
void state_hit_flying(hd_machine *m, uint16_t fighter)
{
    if (!state_over(m, fighter))
        return;
    fighter_stop(m, fighter);
    hd_w16(m, fighter + FT_WORK_0, 300);
    fighter_set_state(m, fighter, 0x84);
    hd_set8(m, fighter + FT_FLAGS_28, 0x40);
    hit_palette_end(m, fighter);
}

/* --- Chutes. +$F0 non nul fait passer du relevé à l'étourdissement. */

static bool rising_speed(const hd_machine *m, uint16_t fighter) { return hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80; }

/* Encore en montée : l'animation attend. */
static void hold_while_rising(hd_machine *m, uint16_t fighter)
{
    if (!rising_speed(m, fighter))
        hd_w8(m, fighter + FT_STATE_TIME, 0x20);
}

static void hit_the_ground(hd_machine *m, uint16_t fighter, uint8_t sound)
{
    object_dust(m, fighter);
    fighter_sound(m, fighter, sound);
}

static void get_up(hd_machine *m, uint16_t fighter, uint8_t stunned)
{
    if (hd_r8(m, fighter + FT_STATE_TIME))
        return;
    hd_w8(m, fighter + FT_WORK_0, stunned);
    fighter_set_state(m, fighter, 0x1F);
}

/* Redescendu au niveau du sol après un rebond. */
static bool fell_back(const hd_machine *m, uint16_t fighter)
{
    return !rising_speed(m, fighter) && hd_r8(m, fighter + FT_Y_INT) >= GROUND_LOW;
}

static void fall_and_bounce(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) > 0x30)
        hd_w8(m, fighter + FT_STATE_TIME, 0x30);
    if (!fighter_landed(m, fighter))
        return;
    hit_the_ground(m, fighter, 0x0D);
    fighter_bounce(m, fighter);
    hd_w8(m, fighter + FT_STATE_TIME, 0x40);
}

static void knocked_back(hd_machine *m, uint16_t fighter, int last_phase)
{
    int phase = hd_r8(m, fighter + FT_PHASE);
    if (phase == 0) {
        hold_while_rising(m, fighter);
    } else if (phase == last_phase) {
        get_up(m, fighter, 0);
    } else if (phase == 1) {
        if (!fighter_landed(m, fighter))
            return;
        hit_the_ground(m, fighter, 0x0D);
        fighter_stop(m, fighter);
        hd_w8(m, fighter + FT_STATE_TIME, 0x40);
    }
}

/* $0F:A190 — S-CPU. Renversé : chute sans rebond. */
void state_knocked_back(hd_machine *m, uint16_t fighter) { knocked_back(m, fighter, 2); }

/* $10:AEB6 — S-CPU. Personnage 6, dont l'animation a deux phases de plus. */
void state_knocked_back_6(hd_machine *m, uint16_t fighter) { knocked_back(m, fighter, 4); }

/* $0F:A1E0 — S-CPU. Touché en l'air, il retombe sur ses pieds. */
void state_falling(hd_machine *m, uint16_t fighter)
{
    if (!fighter_landed(m, fighter))
        return;
    state_land(m, fighter);
    fighter_turn_if_behind(m, fighter);
    if (!state_try_attack(m, fighter))
        fighter_try_walk(m, fighter);
}

/* $0F:A217 — S-CPU. Projeté : un rebond, puis à terre. */
void state_thrown(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        hold_while_rising(m, fighter);
        break;
    case 1:
        fall_and_bounce(m, fighter);
        break;
    case 2:
    case 3:
        if (!fell_back(m, fighter))
            break;
        hit_the_ground(m, fighter, 0x0C);
        fighter_stop(m, fighter);
        hd_w8(m, fighter + FT_STATE_TIME, 0x64);
        break;
    case 4:
        fighter_friction(m, fighter);
        get_up(m, fighter, 0);
        break;
    }
}

/* $0F:A203 — S-CPU. Le même, l'image retournée la moitié du temps pendant la chute. */
void state_thrown_spinning(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_PHASE) < 4 && (hd_r8(m, G_FRAME) & 7) < 4)
        hd_w8(m, fighter + FT_DRAW_FLIP, hd_r8(m, fighter + FT_DRAW_FLIP) ^ 0x40);
    state_thrown(m, fighter);
}

/* Vaincu ($1C) ou étourdi ($1D) : deux rebonds. Le vaincu reste à terre, l'étourdi se relève vers l'état $40.
 * `rebound` est le rebond qui efface le bit 1 de $30B0, mis par le KO. */
static void knocked_down(hd_machine *m, uint16_t fighter, int rebound, int last_phase)
{
    int phase = hd_r8(m, fighter + FT_PHASE);
    if (phase == 0) {
        hold_while_rising(m, fighter);
    } else if (phase == 1) {
        fall_and_bounce(m, fighter);
    } else if (phase < 6) {
        int bounce = phase / 2;                    /* phases 2 et 3, puis 4 et 5 */
        if (!fell_back(m, fighter))
            return;
        hit_the_ground(m, fighter, 0x0D);
        if (bounce == rebound)
            hd_clear8(m, I_FLAGS, 2);
        if (bounce == 1)
            hd_w16(m, fighter + FT_SPEED_Y, 0xFE80);
        else
            fighter_stop(m, fighter);
        hd_w8(m, fighter + FT_STATE_TIME, bounce == 1 ? 0x64 : 0x88);
    } else if (phase <= last_phase) {
        fighter_friction(m, fighter);
        if (hd_r8(m, fighter + FT_STATE) != 0x1C)
            get_up(m, fighter, 1);
        else if (hd_r8(m, fighter + FT_STATE_TIME) >= 0xA8)
            fighter_down(m, fighter);
    }
}

/* $0F:A297 — S-CPU. */
void state_knocked_down(hd_machine *m, uint16_t fighter) { knocked_down(m, fighter, 1, 6); }

/* $10:AF8E — S-CPU. Personnage 6. */
void state_knocked_down_6(hd_machine *m, uint16_t fighter) { knocked_down(m, fighter, 2, 8); }

/* $0F:A35E — S-CPU. Se relever, avec le droit d'attaquer à partir d'une phase propre au personnage ($0F:A3B4).
 * Avant l'étourdissement, l'original écrit 4 dans $7A et non dans +$7A comme pour l'autre cas : un index oublié. */
void state_getting_up(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_WORK_0)) {
        if (hd_r8(m, fighter + FT_STATE_TIME))
            return;
        hd_w16(m, fighter + FT_WORK_0, 300);
        fighter_set_state(m, fighter, 0x40);
        hd_set8(m, fighter + FT_FLAGS_28, 0x40);
        hd_w8(m, 0x7A, 4);
        return;
    }
    bool attacked = false;
    if (hd_r8(m, 0x0FA3B4 + hd_r8(m, fighter)) < hd_r8(m, fighter + FT_PHASE)) {
        fighter_turn_if_behind(m, fighter);
        attacked = state_try_attack(m, fighter);
    }
    if (!attacked) {
        if (hd_r8(m, fighter + FT_STATE_TIME))
            return;
        state_rest(m, fighter);
    }
    hd_w8(m, fighter + FT_WAKE_TIME, 4);
    hd_w8(m, fighter + FT_NO_THROW_TIME, 4);
}

/* $0F:A3C0 — S-CPU. L'image descend d'un pixel après la première phase. */
void state_blinking(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_DRAW_Y, hd_r16(m, fighter + FT_PHASE) ? 0xFFFF : 0);
}

/* $0F:A451 — S-CPU. Réception d'un saut : on peut attaquer aussitôt, ou sauter de nouveau (haut). */
void state_landing(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME)) {
        state_rest(m, fighter);
        return;
    }
    fighter_turn_if_behind(m, fighter);
    if (!state_try_attack(m, fighter) && (hd_r8(m, fighter + FT_HELD_RAW + 1u) & 8))
        fighter_try_walk(m, fighter);
}

/* $0F:A47F — S-CPU. Étourdi : +$F0 trames, deux de moins pour chaque trame où un bouton est enfoncé. */
void state_stunned(hd_machine *m, uint16_t fighter)
{
    hd_add16(m, fighter + FT_WORK_0, hd_r16(m, fighter + FT_NEW_RAW) ? -3 : -1);
    if ((int16_t)hd_r16(m, fighter + FT_WORK_0) <= 0)
        state_rest(m, fighter);
}

/* $0F:A47B — S-CPU. */
void state_stunned_flying(hd_machine *m, uint16_t fighter)
{
    fighter_hover_step(m, fighter);
    state_stunned(m, fighter);
}

/* $0F:A499 — S-CPU. Demi-tour, écourté dès qu'un bouton est tenu. */
void state_turning(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r16(m, fighter + FT_HELD_RAW) | hd_r16(m, fighter + FT_NEW_RAW)) && !state_over(m, fighter))
        return;
    hd_w8(m, fighter + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
    state_rest(m, fighter);
}

/* --- Vaincu en vol : il tombe hors de l'image */

/* $0F:A9B2 — S-CPU. +$F0 est une vitesse (8.8, signée) qui augmente de `weight` ; +$F2 à +$F4 la hauteur perdue. */
static void sink(hd_machine *m, uint16_t fighter, uint16_t weight)
{
    enum { DEPTH = 0x180 };
    uint16_t speed = hd_r16(m, fighter + FT_WORK_0);
    if (!speed) {
        if (hd_r16(m, fighter + FT_WORK_3) < DEPTH)
            hd_w16(m, fighter + FT_WORK_0, 1);
        return;
    }
    uint32_t sum = (uint32_t)speed + hd_r16(m, fighter + FT_WORK_2);
    if (speed & 0x8000) {
        if (sum < 0x10000)
            hd_add16(m, fighter + FT_WORK_4, -1);
    } else if (sum >= 0x10000) {
        hd_add16(m, fighter + FT_WORK_4, 1);
    }
    hd_w16(m, fighter + FT_WORK_2, (int)(sum & 0xFFFF));
    uint16_t depth = hd_r16(m, fighter + FT_WORK_3);
    hd_w16(m, fighter + FT_DRAW_Y, depth);
    if ((depth & 0x8000) || depth < DEPTH) {
        speed = (uint16_t)(speed + weight);
        hd_w16(m, fighter + FT_WORK_0, speed ? speed : 1);
        return;
    }
    hd_w16(m, fighter + FT_WORK_3, DEPTH);
    hd_w16(m, fighter + FT_DRAW_Y, DEPTH);
    hd_w16(m, fighter + FT_WORK_0, 0);
    hd_w16(m, fighter + FT_SPEED_X, 0);
    hd_w16(m, fighter + FT_RECOIL_X, 0);
    fighter_down(m, fighter);
    hd_clear8(m, I_FLAGS, 2);
    hd_set8(m, fighter + FT_FLAGS_28, 0x80);
    uint16_t other = fighter_opponent(fighter);
    if (hd_r16(m, other + FT_KI))
        fighter_set_state(m, other, 0x60);
}

/* $0F:A9A4 — S-CPU. */
void state_sinking(hd_machine *m, uint16_t fighter) { sink(m, fighter, 0x30); }

/* $0F:A966 — S-CPU. Vaincu dans un duel de rayons : le rayon s'éteint en 48 trames. */
void state_sinking_dead(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    if (hd_r8(m, beam)) {
        hd_add8(m, beam + 0x0A, 1);
        if (hd_r8(m, beam + 0x0A) >= 0x30)
            hd_w8(m, beam, 0);
    }
    sink(m, fighter, 0x20);
    int16_t depth = (int16_t)hd_r16(m, fighter + FT_DRAW_Y);
    if (hd_r16(m, fighter + FT_STATE_TIME) >= 0x11 && depth < 0x180)
        hd_w16(m, fighter + FT_DRAW_Y, depth - 0x38);
}
