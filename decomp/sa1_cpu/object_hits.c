#include "object_hits.h"
#include "collisions.h"
#include "fighter.h"
#include "game.h"
#include "objects.h"

static bool struck(const hd_machine *m, uint16_t victim)       /* sinon, le projectile a été bloqué */
{
    return hd_r8(m, victim + FT_FLAGS_25) & 8;
}

/* L'objet ne touchera plus, mais continue. */
static void spend(hd_machine *m, uint16_t object)
{
    hd_clear8(m, object, 0x40);
}

/* L'objet disparaît, et un effet prend sa place. */
static void burst(hd_machine *m, uint16_t object, uint16_t effect)
{
    object_destroy(m, object);
    sa1_spawn_effect(m, object, effect);
}

/* $2A:99CC — SA-1. Le même, pour les têtes de rayon : si le coup a porté, +$26 bit 7 est mis chez la victime. */
static void burst_beam(hd_machine *m, uint16_t object, uint16_t victim, uint16_t effect)
{
    if (struck(m, victim))
        hd_set8(m, victim + FT_FLAGS_26, 0x80);
    burst(m, object, effect);
}

/* $2A:9A0B — SA-1. Étincelle de coup ou de garde, dans une place de la victime. */
static void spark(hd_machine *m, uint16_t object)
{
    uint16_t victim = object & OBJECT_SIZE ? PLAYER_1 : PLAYER_2, slot = object_free_slot(m, victim);
    if (!slot && struck(m, victim))
        slot = object_effect_slot(m, victim);
    if (slot)
        sa1_spawn_effect(m, slot, struck(m, victim) ? 0x008A : 0x068A);
}

/* $2A:9A37 — SA-1. Le propriétaire oublie le coup qu'il vient de recevoir. */
static void owner_unhurt(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    hd_clear8(m, owner + FT_FLAGS_25, 8);
    hd_set8(m, owner + FT_CONTACTS, 0x40);
}

/* $2A:9A54 — SA-1. Enlève la première tête de rayon de sorte $1506 du combattant que viserait cet objet. */
static void remove_beam_head(hd_machine *m, uint16_t object)
{
    for (uint16_t at = OBJECTS + (object & OBJECT_SIZE ? 0 : OBJECT_SIZE); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (object_kind(m, at) == 0x1506) {
            hd_w16(m, at, 0);
            return;
        }
    }
}

static void beams_off(hd_machine *m)
{
    hd_w8(m, I_BEAM_1, 0);
    hd_w8(m, I_BEAM_2, 0);
}

/* Fin commune des prises à distance : l'original efface ces drapeaux avec un mot, donc aussi le bit 0 de +$26. */
static void seize(hd_machine *m, uint16_t victim, uint8_t state)
{
    fighter_beam_end(m, victim);
    sa1_fighter_set_state(m, victim, state);
    fighter_stop(m, victim);
    hd_clear8(m, victim + FT_FLAGS_25, 0x0C);
    hd_clear8(m, victim + FT_FLAGS_26, 0x01);
    hd_w8(m, victim + FT_CONTACTS, 0xF8);
}

/* Fragment répété : place la victime devant l'autre combattant, à l'écart que donne la table pour son personnage. */
static uint16_t hold(hd_machine *m, uint16_t victim, uint32_t offsets)
{
    uint16_t holder = fighter_opponent(victim);
    offsets += hd_r8(m, victim) * 4u;
    int ahead = hd_r16(m, offsets);
    hd_w16(m, victim + FT_Y_INT, hd_r16(m, holder + FT_Y_INT) + hd_r16(m, offsets + 2));
    hd_w16(m, victim + FT_X_INT, hd_r16(m, holder + FT_X_INT) + (hd_r8(m, holder + FT_FACING) & 0x40 ? -ahead : ahead));
    return holder;
}

static void in_front(hd_machine *m, uint16_t fighter)
{
    if (fighter == PLAYER_1)
        hd_clear8(m, I_FLAGS, 1);
    else
        hd_set8(m, I_FLAGS, 1);
}

/* $2A:9080 — SA-1. Objet $0303. Bloqué, il éclate. Sinon, la victime passe dans l'état $4D, son propriétaire dans l'état $B6, et l'objet
 * devient la boule $0483 à la place de la victime, avec son ombre $0E83 s'il reste une place. */
static void change_into_ball(hd_machine *m, uint16_t object, uint16_t victim)
{
    uint16_t owner = object_owner(object);
    fighter_stop(m, victim);
    object_destroy(m, object);
    hd_clear8(m, owner + FT_FLAGS_25, 8);
    hd_w8(m, owner + FT_FLAGS_26, 0);              /* emporté par une écriture sur 16 bits */
    hd_set8(m, owner + FT_CONTACTS, 0x40);
    hd_w16(m, I_BEAM_1, 0);
    hd_w16(m, I_BEAM_2, 0);
    if (!struck(m, victim)) {
        sa1_spawn_effect(m, object, 0x178A);
        return;
    }
    remove_beam_head(m, object);
    hd_w16(m, object, 0x0483);
    hd_w16(m, object + OB_IMAGE, victim == PLAYER_2 ? 0x0800 : 0x1800);
    hd_w8(m, object + OB_FLAGS, victim == PLAYER_2 ? 0 : hd_r8(m, object + OB_FLAGS) & 2);
    hd_w16(m, object + OB_X, hd_r16(m, victim + FT_X_INT));
    hd_w16(m, object + OB_Y, hd_r16(m, victim + FT_Y_INT) - 0x28);
    hd_w16(m, object + OB_TIME, 0);
    hd_w16(m, object + OB_SPEED_X, 0);
    hd_w16(m, object + OB_SPEED_Y, 0);

    uint16_t shadow = object_free_slot(m, owner);
    if (shadow) {
        hd_w16(m, shadow, 0x0E83);
        hd_w16(m, shadow + OB_IMAGE, hd_r16(m, object + OB_IMAGE));
        hd_w8(m, shadow + OB_FLAGS, hd_r8(m, owner + FT_SPRITE_PALETTE));
        hd_w16(m, shadow + OB_X, hd_r16(m, object + OB_X));
        hd_w16(m, shadow + OB_Y, 0x00C8);
        hd_w16(m, shadow + OB_TIME, 0);
        hd_w16(m, shadow + OB_SPEED_X, 0);
        hd_w16(m, shadow + OB_SPEED_Y, 0);
    }
    seize(m, victim, 0x4D);
    sa1_fighter_set_state(m, owner, 0xB6);
    hd_w16(m, owner + FT_SPEED_X, 0);
}

/* $2A:9275 — SA-1. Objet $0B05 : la victime est saisie (état $30, image propre à son personnage), et l'attaquant passe dans l'état $BA, ou
 * $D3 en vol, où elle n'est jamais au-dessus de la hauteur $70. */
static void grab(hd_machine *m, uint16_t object, uint16_t victim)
{
    fighter_stop(m, victim);
    spend(m, object);
    if (!struck(m, victim))
        return;
    bool flight = hd_r8(m, I_FLIGHT);
    owner_unhurt(m, object);
    sa1_fighter_set_state(m, object_owner(object), hd_r16(m, I_FLIGHT) ? 0xD3 : 0xBA);
    hd_clear8(m, victim + FT_FLAGS_25, 8);
    fighter_beam_end(m, victim);
    sa1_fighter_set_state(m, victim, 0x30);
    hd_set8(m, victim + FT_FLAGS_28, 8);
    hd_w16(m, victim + FT_SPEED_X, 0);
    hd_w16(m, victim + FT_SPEED_Y, 0);
    hd_w16(m, victim + FT_IMAGE, hd_r16(m, (flight ? 0x2A9368u : 0x2A9354u) + hd_r8(m, victim) * 2u));
    uint16_t holder = hold(m, victim, 0x2A937C);
    if (hd_r16(m, I_FLIGHT) && hd_r16(m, victim + FT_Y_INT) <= 0x70)
        hd_w16(m, victim + FT_Y_INT, 0x70);
    in_front(m, holder);
}

/* Objets $0408 ($2A:954C) et $1708 ($2A:9704) : la victime est tirée devant l'attaquant, sans sortir du décor à gauche. */
static bool pull(hd_machine *m, uint16_t object, uint16_t victim, uint8_t state)
{
    beams_off(m);
    fighter_stop(m, victim);
    spend(m, object);
    if (!struck(m, victim))
        return false;
    owner_unhurt(m, object);
    fighter_beam_end(m, victim);
    sa1_fighter_set_state(m, victim, state);
    uint16_t holder = hold(m, victim, 0x2A9604);
    if (hd_r16(m, victim + FT_X_INT) & 0x8000)
        hd_w16(m, victim + FT_X_INT, 0);
    in_front(m, holder);
    return true;
}

/* $2A:8E31 — SA-1. Ce que devient un objet qui a touché, d'après sa sorte notée chez la victime : onze tables, une par famille. Les sortes
 * absentes continuent leur chemin. */
void sa1_object_consequence(hd_machine *m, uint16_t object, uint16_t victim)
{
    int kind = hd_r8(m, victim + FT_HIT_PHASE) << 8 | (hd_r8(m, victim + FT_HIT_STATE) & 0x0F);
    uint16_t owner = object_owner(object);
    switch (kind) {
    case 0x0200: case 0x0300: case 0x0400:
    case 0x0401: case 0x0501: case 0x0601: case 0x0E01:
    case 0x0302: case 0x0402:
    case 0x0603: case 0x0803: case 0x0903: case 0x0A03:
    case 0x0404:
    case 0x0305: case 0x0405: case 0x0A05:
    case 0x0206: case 0x0306: case 0x0406: case 0x0606: case 0x1106: case 0x1306:
    case 0x0507: case 0x0607: case 0x0A07:
    case 0x0C08: case 0x0D08: case 0x0E08:
    case 0x0409: case 0x0509: case 0x0909:
        burst(m, object, 0x028A);
        return;
    case 0x0806: case 0x0906:
        hd_w8(m, owner + FT_WORK_0, 0);
        burst(m, object, 0x028A);
        return;

    case 0x0B01: case 0x0F08: case 0x1709: case 0x130A:        /* têtes de rayon, du plus fin au plus large */
        burst_beam(m, object, victim, 0x028A);
        return;
    case 0x0C01: case 0x0307: case 0x0907: case 0x1008: case 0x1809: case 0x140A:
        burst_beam(m, object, victim, 0x178A);
        return;
    case 0x0D01: case 0x1108: case 0x1909: case 0x150A:
        burst_beam(m, object, victim, 0x188A);
        return;

    case 0x0201: case 0x0701: case 0x0801: case 0x0901:
    case 0x0B06: case 0x0F06: case 0x1006: case 0x1406:
    case 0x0808: case 0x0908: case 0x0809: case 0x210A: case 0x220A:
        spend(m, object);
        spark(m, object);
        return;
    case 0x230A:                                   /* bloqué, celui-ci peut encore toucher */
        if (struck(m, victim))
            spend(m, object);
        spark(m, object);
        return;
    case 0x0505: case 0x0605: case 0x0705:         /* ceux-ci touchent à chaque trame */
        spark(m, object);
        return;

    case 0x0F01: {                                 /* l'éclat prend la place voisine, celle de la victime, occupée ou non */
        uint16_t slot = (uint16_t)(victim == PLAYER_2 ? object + OBJECT_SIZE : object - OBJECT_SIZE);
        object_destroy(m, object);
        sa1_spawn_effect(m, slot, 0x028A);
        hd_w16(m, slot + OB_SPEED_X, 0);
        hd_w16(m, slot + OB_SPEED_Y, 0);
        return;
    }
    case 0x1208: case 0x1308: {                    /* l'original cherche toujours parmi les places du joueur 2 */
        spend(m, object);
        uint16_t slot = object_free_slot(m, PLAYER_2);
        if (!slot)
            slot = object_effect_slot(m, PLAYER_2);
        if (slot)
            sa1_spawn_effect(m, slot, 0x028A);
        return;
    }
    case 0x0B09: case 0x0D09:
        burst(m, object, 0x0C89);
        hd_w16(m, object + OB_IMAGE, owner == PLAYER_1 ? 0x0800 : 0x1800);
        hd_w16(m, object + OB_FLAGS, owner == PLAYER_1 ? 0 : 2);
        return;

    case 0x0303:
        change_into_ball(m, object, victim);
        return;
    case 0x0B05:
        grab(m, object, victim);
        return;
    case 0x1506:                                   /* $2A:9450 : la victime est prise dans le rayon, même si elle se gardait */
        object_destroy(m, object);
        hd_w16(m, beam_of(owner), 0);
        seize(m, object & OBJECT_SIZE ? PLAYER_1 : PLAYER_2, 0x37);
        return;
    case 0x0408:                                   /* cherche la tête de rayon à enlever à partir de la victime : toujours chez le joueur 2 */
        if (pull(m, object, victim, 0x5F)) {
            hd_clear8(m, victim + FT_FLAGS_25, 8);
            hd_add8(m, owner + FT_WORK_3, 1);
            remove_beam_head(m, OBJECTS);
            sa1_fighter_set_state(m, fighter_opponent(victim), hd_r8(m, I_FLIGHT) ? 0xCF : 0xA6);
        }
        return;
    case 0x1708:
        if (pull(m, object, victim, 0x56)) {
            hd_w16(m, victim + FT_SPEED_X, 0);
            hd_w16(m, victim + FT_SPEED_Y, 0);
            sa1_fighter_set_state(m, fighter_opponent(victim), 0xB1);
        }
        return;
    }
    if ((kind & 0xFF) == 0x0A && (kind < 0x1900 || kind == 0x200A || kind >= 0x2400))     /* presque toute la famille commune */
        burst(m, object, 0x018A);
}
