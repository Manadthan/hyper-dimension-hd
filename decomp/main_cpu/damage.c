#include "damage.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "sound.h"

/* --- Directions : un octet pour un tour complet */

/* $0D:D98A — S-CPU. Direction d'un point vu d'un autre : rapport des écarts, puis table $0D:DA48 (arc tangente). */
uint8_t direction_between(const hd_machine *m, uint16_t from_x, uint16_t from_y, uint16_t to_x, uint16_t to_y)
{
    int16_t dx = (int16_t)(from_x - to_x), dy = (int16_t)(from_y - to_y);
    uint16_t ax = (uint16_t)(dx < 0 ? -dx : dx), ay = (uint16_t)(dy < 0 ? -dy : dy);
    bool steep = !((ay - ax) & 0x8000);
    uint16_t small = (steep ? ax : ay) >> 1, large = (steep ? ay : ax) >> 1;
    uint32_t dividend = (small & 0xFFu) << 8 | small >> 8, divisor = large & 0xFF;
    uint32_t ratio = divisor ? dividend / divisor : 0xFFFF;
    int angle = hd_r8(m, 0x0DDA48 + (ratio < 0x100 ? ratio : 0x100));
    if (dx < 0)
        angle = dy < 0 ? (steep ? 0xC0 - angle : 0x80 + angle) : (steep ? 0x40 + angle : 0x80 - angle);
    else
        angle = dy < 0 ? (steep ? 0xC0 + angle : 0x100 - angle) : (steep ? 0x40 - angle : angle);
    return (uint8_t)(angle - 0x40);
}

/* $0D:DB49 — S-CPU. Composantes d'une vitesse dans une direction ; quart de sinus en $0D:DBBC. */
void direction_vector(const hd_machine *m, uint8_t direction, uint16_t speed, uint16_t *x, uint16_t *y)
{
    uint8_t turned = (uint8_t)(direction + 0x40);
    uint32_t at = (turned & 0x3Fu) * 2;
    int a = (uint16_t)((uint32_t)speed * hd_r16(m, 0x0DDBBC + at) >> 8);
    int b = (uint16_t)((uint32_t)speed * hd_r16(m, 0x0DDBBC + 0x7E - at) >> 8);
    switch (turned >> 6) {
    case 0: *x = (uint16_t)-b; *y = (uint16_t)-a; break;
    case 1: *x = (uint16_t)a; *y = (uint16_t)-b; break;
    case 2: *x = (uint16_t)b; *y = (uint16_t)a; break;
    default: *x = (uint16_t)-a; *y = (uint16_t)b; break;
    }
}

/* --- Réactions */

/* $0D:D708 — S-CPU. Recul d'une réaction : durée, vitesse et vitesse verticale, table $0D:D68A. En vol, le recul s'éloigne
 * de l'adversaire dans la direction qui les sépare. */
void fighter_set_reaction(hd_machine *m, uint16_t victim, uint8_t reaction)
{
    uint32_t entry = 0x0DD68A + reaction * 6u;
    uint16_t other = fighter_opponent(victim), speed = hd_r16(m, entry + 2);
    fighter_stop(m, victim);
    hd_w16(m, victim + FT_RECOIL_X_TIME, hd_r16(m, entry));
    if (!hd_r8(m, G_FLIGHT)) {
        hd_w16(m, victim + FT_SPEED_Y, hd_r16(m, entry + 4));
        hd_w16(m, victim + FT_RECOIL_X, hd_r8(m, other + FT_FACING) & 0x40 ? -speed : speed);
        return;
    }
    hd_w16(m, victim + FT_RECOIL_Y_TIME, hd_r16(m, entry));
    uint16_t x, y;
    uint8_t direction = direction_between(m, hd_r16(m, other + FT_X_INT), hd_r16(m, other + FT_Y_INT),
                                          hd_r16(m, victim + FT_X_INT), hd_r16(m, victim + FT_Y_INT));
    direction_vector(m, direction, speed, &x, &y);
    hd_w16(m, victim + FT_RECOIL_X, x);
    hd_w16(m, victim + FT_RECOIL_Y, y);
}

/* $0D:D7BA — S-CPU. États accroupis, table $0D:D7D8. */
bool fighter_crouched(const hd_machine *m, uint16_t fighter)
{
    for (uint32_t i = 0; i < 3; i++) {
        if (hd_r8(m, 0x0DD7D8 + i) == hd_r8(m, fighter + FT_STATE))
            return true;
    }
    return false;
}

/* $0D:D12E — S-CPU. Dégâts : bonus de l'attaquant, moins celui de la victime. Aucun dégât en démonstration, à
 * l'entraînement ou si le ki de l'attaquant est épuisé. */
void damage_apply_modifiers(hd_machine *m, uint16_t victim, uint8_t damage)
{
    uint16_t attacker = fighter_opponent(victim);
    int total = 0;
    if (!hd_r8(m, G_DEMO) && hd_r8(m, G_GAME_TYPE) != 3 && !(hd_r8(m, attacker + FT_FLAGS_27) & 4))
        total = damage + hd_r8(m, attacker + FT_ATTACK_BONUS) - hd_r8(m, victim + FT_DEFENSE_BONUS);
    hd_w16(m, victim + FT_DAMAGE, total > 0 ? total & 0xFF : 0);
    hd_clear8(m, victim + FT_FLAGS_28, 2);
    fighter_beam_end(m, victim);
    fighter_combo_reset(m, victim);
}

static void react(hd_machine *m, uint16_t victim, int reaction, int state)
{
    fighter_set_reaction(m, victim, (uint8_t)reaction);
    fighter_set_state(m, victim, (uint8_t)state);
    hd_add16(m, victim + FT_STATE_TIME, 1);
}

static bool hurt_box_first(const hd_machine *m, uint16_t victim)
{
    return hd_r8(m, victim + FT_CONTACTS + 1u) & 1;
}

static void react_in_air(hd_machine *m, uint16_t victim)
{
    react(m, victim, 0x0A, hurt_box_first(m, victim) ? 0x75 : 0x77);
}

/* Projeté en l'air : la réaction dépend du coup en cours de l'attaquant. */
static void react_juggled(hd_machine *m, uint16_t victim)
{
    int blow = hd_r16(m, fighter_opponent(victim) + FT_STATE);
    react(m, victim, blow == 0x019C || blow == 0x04A4 ? 0x14 : (blow & 0xFF) == 0xA3 ? 0x13 : 0x0C, 0x1E);
}

static void react_stunned(hd_machine *m, uint16_t victim)
{
    hd_w16(m, victim + FT_STUN, 0x14);
    react(m, victim, 0x12, 0x20);
}

/* Coups qui projettent hors du décor : 0 et 2 vers le haut et le bas, 1 sur le côté. Le changement n'a pas lieu si le combat
 * finit, si les coups sont simultanés, ou si stage_next ne trouve pas de décor voisin. */
static void react_launched(hd_machine *m, uint16_t victim, int way)
{
    static const uint8_t STEP[3] = { 0x4C, 0x45, 0x4C }, STATE[3] = { 0x21, 0x23, 0x25 }, HELD[3] = { 0x12, 0x05, 0x04 };
    if ((int16_t)(hd_r16(m, victim + FT_KI) - hd_r16(m, victim + FT_DAMAGE)) <= 0)
        return;
    int type = hd_r8(m, G_GAME_TYPE);
    bool versus = hd_r16(m, G_DEMO) || type == 0 || type == 2;
    bool blocked = hd_r8(m, I_FLAGS) & (versus ? 0x40 : 0x48);
    if (!blocked) {
        hd_call call = { .a = (uint16_t)way, .x = victim, .wide = true };
        m->hardware->original(m, 0x0DE158, &call);  /* stage_next : PAS ENCORE RECONSTRUIT */
        blocked = call.carry;
    }
    if (blocked) {
        if (hd_r8(m, G_FLIGHT))
            react_in_air(m, victim);
        else
            react(m, victim, HELD[way], 0x1B);
        return;
    }
    int facing = way == 0 ? 0x80 : 0;
    if (way == 1) {
        facing = hd_r8(m, fighter_opponent(victim) + FT_FACING) ^ 0x40;
        hd_w8(m, victim + FT_FACING, facing);
    }
    hd_w8(m, 0x0502, facing);
    hd_w8(m, G_FIGHT_STEP, STEP[way]);
    hd_w16(m, 0x0500, victim == PLAYER_1 ? 0x100 : 0);
    fighter_set_state(m, victim, STATE[way]);
    hd_add16(m, victim + FT_STATE_TIME, 1);
}

/* Projections communes aux trois tables ; vrai si le coup en demande une. */
static bool launched(hd_machine *m, uint16_t victim, int flags)
{
    for (int way = 0; way < 3; way++) {
        if (flags >> way & 1) {
            react_launched(m, victim, way);
            return true;
        }
    }
    return false;
}

static void react_on_ground(hd_machine *m, uint16_t victim, uint32_t data)
{
    int flags = hd_r16(m, data);
    bool first = hurt_box_first(m, victim), low = fighter_crouched(m, victim);
    int flying = hd_r16(m, G_FLIGHT);              /* toujours nul ici, à moins que $0553 ne le soit pas */
    if (flags & 0x0004) {
        fighter_stop(m, victim);
        fighter_set_state(m, victim, low ? 0x18 : !first ? 0x16 : flying ? 0x75 : 0x14);
        hd_add16(m, victim + FT_STATE_TIME, 1);
    } else if (flags & 0x0008) {
        react(m, victim, first ? 2 : 7, low ? 0x17 : !first ? 0x15 : flying ? 0x74 : 0x13);
    } else if (flags & 0x0010) {
        react(m, victim, first ? 3 : 8, low ? 0x18 : !first ? 0x16 : flying ? 0x75 : 0x14);
    } else if (flags & 0x0020) {
        react(m, victim, 0x0F, 0x19);
    } else if (flags & 0x0040) {
        react(m, victim, 4, 0x1B);
    } else if (flags & 0x0080) {
        react(m, victim, 6, low ? 0x43 : 0x42);
    } else if (flags & 0x0400) {
        react_juggled(m, victim);
    } else if (flags & 0x0800) {
        react_stunned(m, victim);
    } else if (flags & 0x1000) {
        react(m, victim, 5, 0x1B);
    } else {
        launched(m, victim, hd_r8(m, data + 2));
    }
}

static void react_jumping(hd_machine *m, uint16_t victim, uint32_t data)
{
    int flags = hd_r8(m, data + 1);
    if (flags & 1)
        react(m, victim, 0x10, 0x1A);
    else if (flags & 2)
        react(m, victim, 4, 0x1B);
    else if (flags & 4)
        react_juggled(m, victim);
    else if (flags & 8)
        react_stunned(m, victim);
    else
        launched(m, victim, hd_r8(m, data + 2));
}

static void react_flying(hd_machine *m, uint16_t victim, uint32_t data)
{
    int flags = hd_r16(m, data + 1);
    if (hd_r8(m, data) & 4) {
        fighter_stop(m, victim);
        fighter_set_state(m, victim, hurt_box_first(m, victim) ? 0x75 : 0x77);
        hd_add16(m, victim + FT_STATE_TIME, 1);
    } else if (flags & 0x20) {
        react(m, victim, 9, hurt_box_first(m, victim) ? 0x74 : 0x76);
    } else if (flags & 0xC0) {
        react_in_air(m, victim);
    } else {
        launched(m, victim, flags >> 8);
    }
}

/* Suite commune de $0D:D189 et $0D:D1DA. `data` : 5 octets, trois de drapeaux, les dégâts et l'étourdissement. */
static void hit_apply(hd_machine *m, uint16_t victim, uint32_t data)
{
    damage_apply_modifiers(m, victim, hd_r8(m, data + 3));
    int stun = (int16_t)(hd_r16(m, victim + FT_STUN) - hd_r8(m, data + 4));
    hd_w16(m, victim + FT_STUN, stun);
    bool flight = hd_r8(m, G_FLIGHT);
    if (stun <= 0) {
        if (!(hd_r8(m, victim + FT_FLAGS_28) & 0x40)) {
            hd_w16(m, victim + FT_STUN, 0x14);
            react(m, victim, flight ? 0x0B : 4, flight ? 0x7F : 0x1D);
            return;
        }
        hd_clear8(m, victim + FT_FLAGS_28, 0x40);
        hd_w16(m, victim + FT_STUN, 0x20);
    }
    if (hd_r8(m, victim + FT_STATE) == 0x1E) {     /* déjà projeté en l'air : trois coups au plus */
        hd_add16(m, victim + FT_JUGGLES, 1);
        if (hd_r8(m, victim + FT_JUGGLES) < 3)
            react_juggled(m, victim);
        else
            react(m, victim, 4, 0x1B);
    } else if (flight) {
        react_flying(m, victim, data);
    } else if (hd_r16(m, victim + FT_Y_INT) < 0xC8) {
        react_jumping(m, victim, data);
    } else {
        react_on_ground(m, victim, data);
    }
}

static uint32_t attack_data(const hd_machine *m, uint16_t victim)
{
    return move_data_find(m, hd_r8(m, fighter_opponent(victim)), hd_r8(m, victim + FT_HIT_STATE), hd_r8(m, victim + FT_HIT_PHASE));
}

/* Table $3D:9624 par famille d'objet, puis par numéro. */
static uint32_t object_data(const hd_machine *m, uint16_t victim)
{
    uint32_t numbers = 0x3D0000 | hd_r16(m, 0x3D9624 + (hd_r8(m, victim + FT_HIT_STATE) & 15) * 2u);
    return 0x3D0000 | hd_r16(m, numbers + hd_r8(m, victim + FT_HIT_PHASE) * 2u);
}

/* $0D:D189 — S-CPU. Coup d'un combattant. L'original calcule une place dans une table de bruits (112 par personnage, puis
 * l'état), mais lit $3D:993B sans cet index : tous les coups font le même bruit. */
void hit_by_fighter(hd_machine *m, uint16_t victim)
{
    fighter_palette_load(m, victim, hd_r16(m, victim + FT_PALETTE));
    fighter_sound(m, victim, hd_r8(m, 0x3D993B));
    fighter_sound(m, victim, 0x30);
    hit_apply(m, victim, attack_data(m, victim));
}

/* $0D:D1DA — S-CPU. Coup d'un projectile. */
void hit_by_object(hd_machine *m, uint16_t victim)
{
    fighter_palette_load(m, victim, hd_r16(m, victim + FT_PALETTE));
    fighter_sound(m, victim, 0x0A);
    fighter_sound(m, victim, 0x30);
    hit_apply(m, victim, object_data(m, victim));
}

/* $0D:D10C — S-CPU. Plus de ki : fin du round, une seule fois. */
void fighter_knocked_out(hd_machine *m, uint16_t fighter)
{
    fighter_sound(m, fighter, 0x31);
    hd_w16(m, fighter + FT_KI, 0);
    if (!(hd_r8(m, I_FLAGS) & 2)) {
        hd_set8(m, I_FLAGS, 2);
        music_queue(m, 0x83);
    }
}

/* Retire FT_DAMAGE au ki ; faux s'il en reste. */
static bool ki_exhausted(hd_machine *m, uint16_t victim)
{
    int left = (int16_t)(hd_r16(m, victim + FT_KI) - hd_r16(m, victim + FT_DAMAGE));
    hd_w16(m, victim + FT_KI, left);
    return left <= 0;
}

/* $0D:D0D0, fin commune des deux suivantes : chute finale. */
static void fall_defeated(hd_machine *m, uint16_t victim)
{
    fighter_sound(m, victim, 0x0A);
    fighter_knocked_out(m, victim);
    fighter_set_reaction(m, victim, 1);
    bool flight = hd_r8(m, G_FLIGHT);
    if (flight) {
        int recoil = hd_r16(m, victim + FT_RECOIL_Y);
        hd_w16(m, victim + FT_WORK_0, recoil ? recoil : 0xFFFF);
        hd_w16(m, victim + FT_RECOIL_Y, 0);
        hd_w16(m, victim + FT_WORK_2, 0);
        hd_w16(m, victim + FT_WORK_3, 0);
    }
    fighter_set_state(m, victim, flight ? 0x7E : 0x1C);
    hd_add8(m, victim + FT_STATE_TIME, 1);
}

/* $0D:D05E — S-CPU. Coup reçu, noté par le SA-1. */
void fighter_hit_result(hd_machine *m, uint16_t victim)
{
    int flags = hd_r8(m, victim + FT_FLAGS_25);
    if (!(flags & 8))
        return;
    hd_w8(m, victim + FT_FLAGS_25, flags & ~0x88);
    hd_w8(m, I_FREEZE, 0x88);
    hd_w8(m, I_FREEZE_TIME, 5);
    if (hd_r8(m, victim + FT_STATE) == 0xFE) {
        hd_w16(m, victim + FT_WORK_0, 0x1770);
        fighter_set_state(m, victim, 0x40);
        fighter_sound(m, victim, 0x0A);
        fighter_sound(m, victim, 0x30);
        return;
    }
    if (!hd_r16(m, victim + FT_KI))
        return;
    if (flags & 4)
        hit_by_object(m, victim);
    else
        hit_by_fighter(m, victim);
    if (ki_exhausted(m, victim))
        fall_defeated(m, victim);
}

/* $0D:CFD1 — S-CPU. Certains coups entament une garde : le huitième des dégâts, ou le seizième. */
static bool guard_exhausted(hd_machine *m, uint16_t victim, uint32_t data)
{
    int flags = hd_r8(m, data + 2);
    if (hd_r16(m, G_DEMO) || (hd_r8(m, G_GAME_TYPE) & 15) == 3 || !(flags & 0x60))
        return false;
    hd_w16(m, victim + FT_DAMAGE, hd_r8(m, data + 3) >> (flags & 0x40 ? 4 : 3));
    return ki_exhausted(m, victim);
}

/* $0D:CF33 — S-CPU. Coup bloqué, noté par le SA-1. */
void fighter_guard_result(hd_machine *m, uint16_t victim)
{
    if (!(hd_r8(m, victim + FT_FLAGS_26) & 1))
        return;
    hd_clear8(m, victim + FT_FLAGS_26, 1);
    hd_w8(m, I_FREEZE, 0x8A);
    hd_w8(m, I_FREEZE_TIME, 5);
    uint32_t data;
    if (hd_r8(m, victim + FT_FLAGS_25) & 4) {
        fighter_sound(m, victim, 0x0A);
        data = object_data(m, victim);
    } else {
        int blow = hd_r8(m, victim + FT_HIT_STATE);
        fighter_sound(m, victim, 0x17);
        if (blow == 0x9A || blow == 0xC4) {        /* contre : le combattant peut riposter */
            hd_set8(m, victim + FT_FLAGS_28, 2);
            return;
        }
        data = attack_data(m, victim);
    }
    if (guard_exhausted(m, victim, data)) {
        fall_defeated(m, victim);
        return;
    }
    fighter_set_reaction(m, victim, hd_r16(m, data) & 0x2088 ? 0x0D : 0x0E);
    hd_w16(m, victim + FT_WORK_0, hd_r16(m, victim + FT_RECOIL_X_TIME));
    int state = 0x0E;
    if (hd_r16(m, G_FLIGHT))
        state = 0x73;
    else if (hd_r16(m, victim + FT_Y_INT) < 0xC8)
        state = 0x12;
    else if (hd_r16(m, victim + FT_HELD_RAW) & 0x0400)
        state = 0x10;
    fighter_set_state(m, victim, (uint8_t)state);
    hd_add16(m, victim + FT_STATE_TIME, 1);
}

/* $0F:B321 — S-CPU. Rend la victime. */
uint16_t fighter_scripted_damage(hd_machine *m, uint16_t attacker, const hd_scripted_hit *hit)
{
    uint16_t victim = fighter_opponent(attacker);
    bool flight = hd_r8(m, G_FLIGHT);
    fighter_palette_load(m, victim, hd_r16(m, victim + FT_PALETTE));
    damage_apply_modifiers(m, victim, (uint8_t)hit->damage);
    int ki = (int16_t)(hd_r16(m, victim + FT_KI) - hd_r16(m, victim + FT_DAMAGE));
    hd_w16(m, victim + FT_KI, ki > 0 ? ki : 0);
    if (ki <= 0) {
        if (flight) {
            int recoil = hd_r16(m, victim + FT_RECOIL_Y);
            hd_w16(m, victim + FT_WORK_0, recoil ? recoil : 0xFFFF);
            hd_w16(m, victim + FT_RECOIL_Y, 0);
            hd_w16(m, victim + FT_WORK_2, 0);
            hd_w16(m, victim + FT_WORK_3, 0);
        }
        fighter_set_state(m, victim, flight ? 0x7E : 0x1C);
        fighter_knocked_out(m, victim);
    } else {
        hd_add16(m, victim + FT_STUN, -hit->stun);
        if ((int16_t)hd_r16(m, victim + FT_STUN) >= 0) {
            fighter_set_state(m, victim, (uint8_t)hit->state);
        } else {
            fighter_set_reaction(m, victim, 4);
            fighter_set_state(m, victim, flight ? 0x7F : 0x1D);
            hd_w16(m, victim + FT_STUN, 0x14);
        }
    }
    int speed = hit->facing & 0x40 ? -hit->speed_x : hit->speed_x;
    hd_w16(m, victim + FT_SPEED_X, speed);
    hd_w16(m, victim + FT_RECOIL_X, speed);
    hd_w16(m, victim + FT_SPEED_Y, hit->speed_y);
    fighter_palette_load(m, victim, hd_r16(m, victim + FT_PALETTE));
    return victim;
}
