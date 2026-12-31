#include "walk.h"
#include "commands.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "objects.h"

enum { FT_JUMP_Y = 0x84, FT_JUMP_X = 0xF0, SPEEDS = 0x3D9D9B };
enum { PAD_RIGHT = 1, PAD_LEFT = 2, PAD_DOWN = 4, PAD_UP = 8, SHOULDERS = 0x30 };

/* Décalages dans la table $3D:9D9B, 32 octets par personnage. En vol, les huit premiers sont décalés de $10. */
enum { FORWARD = 0x01, BACK = 0x03, FAST = 0x04, IN_FLIGHT = 0x10, JUMP_FORWARD = 0x09, JUMP_BACK = 0x0B, HOP_FORWARD = 0x0D,
       HOP_BACK = 0x0F, JUMP_UP = 0x19, HOP_UP = 0x1B };

static bool in_flight(const hd_machine *m) { return hd_r8(m, G_FLIGHT); }
static int pad(const hd_machine *m, uint16_t fighter) { return hd_r8(m, fighter + FT_HELD_RAW + 1u) & 15; }
static bool faster(const hd_machine *m, uint16_t fighter) { return hd_r8(m, fighter + FT_HELD_RAW) & SHOULDERS; }

/* $0D:C4C1 — S-CPU. Vitesse 8.8 d'un personnage. */
uint16_t fighter_speed(hd_machine *m, uint16_t fighter, uint8_t index)
{
    return hd_r16(m, SPEEDS + index + (multiply_8x16(m, 0x20, hd_r16(m, fighter)) & 0xFFFF));
}

static void enter(hd_machine *m, uint16_t fighter, int state)
{
    if (hd_r8(m, fighter + FT_STATE) != state)
        fighter_set_state(m, fighter, (uint8_t)state);
}

static void speeds_clear(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_SPEED_X, 0);
    hd_w16(m, fighter + FT_SPEED_Y, 0);
}

/* $0D:F9CB — S-CPU. Repos ; un combattant accroupi (état 3) se relève par l'état 4. */
void fighter_stand(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE) == 3)
        fighter_set_state(m, fighter, 4);
    else
        enter(m, fighter, in_flight(m) ? 0x60 : 0x00);
    speeds_clear(m, fighter);
}

/* Vrai si l'adversaire ou son projectile, à l'écran en `there`, n'est pas du côté opposé au bord où est le combattant. */
static bool threatens(int there, int here)
{
    return there < 0x40 ? here < 0xC0 : there < 0xC0 || here >= 0x40;
}

/* $0D:FD7A — S-CPU. En reculant, se met en garde si l'adversaire attaque ou si un de ses projectiles est à l'écran. */
bool fighter_try_guard(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter), x = hd_r16(m, fighter + FT_X_INT), other_x = hd_r16(m, other + FT_X_INT);
    int away = x > other_x ? PAD_RIGHT : x < other_x ? PAD_LEFT : in_flight(m) ? 0 : PAD_LEFT | PAD_RIGHT;
    if (!(pad(m, fighter) & away) || (hd_r8(m, fighter + FT_FLAGS_28) & 2))
        return false;
    int here = hd_r8(m, fighter + FT_SCREEN_X + 1u);
    bool threat = false;
    for (uint16_t object = other == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE; object < OBJECTS_END && !threat; object += 2 * OBJECT_SIZE) {
        uint16_t there = (uint16_t)(hd_r16(m, object + OB_X + 0u) - hd_r16(m, G_CAMERA_X_INT));
        threat = (hd_r8(m, object) & 0xC0) == 0xC0 && there < 0x100 && threatens(there, here);
    }
    if (!threat && !((hd_r8(m, other + FT_FLAGS_26) & 0x20) && threatens(hd_r8(m, other + FT_SCREEN_X + 1u), here)))
        return false;
    enter(m, fighter, in_flight(m) ? 0x72 : pad(m, fighter) & PAD_DOWN ? 0x0F : 0x0D);
    return true;
}

static int toward(const hd_machine *m, uint16_t fighter, int speed)
{
    return pad(m, fighter) & PAD_LEFT ? -speed : speed;
}

/* Vitesses du saut, reprises par les états 5 à 9 : une fois et demie la vitesse de la table à l'horizontale. */
static void leap(hd_machine *m, uint16_t fighter, int up, int state, int across)
{
    hd_w16(m, fighter + FT_JUMP_Y, fighter_speed(m, fighter, (uint8_t)up));
    fighter_draw_front(m, fighter);
    fighter_set_state(m, fighter, (uint8_t)state);
    int speed = fighter_speed(m, fighter, (uint8_t)across);
    hd_w16(m, fighter + FT_JUMP_X, toward(m, fighter, speed + (speed >> 1)));
}

static void walk_level(hd_machine *m, uint16_t fighter, bool forward)
{
    if (fighter_tapped_twice(m, fighter)) {
        leap(m, fighter, HOP_UP, forward ? 8 : 9, forward ? HOP_FORWARD : HOP_BACK);
        return;
    }
    bool fast = faster(m, fighter), flight = in_flight(m);
    if (!fast && fighter_try_guard(m, fighter)) {
        speeds_clear(m, fighter);
        return;
    }
    int state = (fast ? 0x0A : 0x01) + (forward ? 0 : 1);
    enter(m, fighter, flight ? state + (fast ? 0x5F : 0x60) : state);
    int index = (forward ? FORWARD : BACK) + (fast ? FAST : 0) + (flight ? IN_FLIGHT : 0);
    hd_w16(m, fighter + FT_SPEED_X, toward(m, fighter, fighter_speed(m, fighter, (uint8_t)index)));
}

/* En vol, haut ou bas sans côté. */
static void fly_vertical(hd_machine *m, uint16_t fighter, bool up)
{
    bool fast = faster(m, fighter);
    enter(m, fighter, (fast ? 0x6B : 0x63) + (up ? 0 : 1));
    int speed = fighter_speed(m, fighter, FORWARD + IN_FLIGHT + (fast ? FAST : 0));
    hd_w16(m, fighter + FT_SPEED_Y, up ? -speed : speed);
}

/* En vol, en diagonale : les trois quarts de la vitesse sur chaque axe. */
static void fly_diagonal(hd_machine *m, uint16_t fighter, bool forward, bool up)
{
    bool fast = faster(m, fighter);
    enter(m, fighter, (fast ? 0x6D : 0x65) + (up ? 0 : 1) + (forward ? 0 : 2));
    int speed = fighter_speed(m, fighter, (uint8_t)((forward ? FORWARD : BACK) + IN_FLIGHT + (fast ? FAST : 0)));
    speed = (speed >> 1) + (speed >> 2);
    hd_w16(m, fighter + FT_SPEED_Y, up ? -speed : speed);
    hd_w16(m, fighter + FT_SPEED_X, toward(m, fighter, speed));
}

static void crouch(hd_machine *m, uint16_t fighter)
{
    speeds_clear(m, fighter);
    enter(m, fighter, 3);
}

/* $0D:F9BD — S-CPU. Suit la croix, par la table $0D:FA0A. Les directions impossibles valent le repos. */
void fighter_try_walk(hd_machine *m, uint16_t fighter)
{
    speeds_clear(m, fighter);
    int direction = pad(m, fighter);
    bool flight = in_flight(m), looks_left = hd_r8(m, fighter + FT_FACING) & 0x40;
    bool forward = looks_left == ((direction & PAD_LEFT) != 0);
    switch (direction) {
    case PAD_RIGHT:
    case PAD_LEFT:
        walk_level(m, fighter, forward);
        break;
    case PAD_DOWN:
        if (flight)
            fly_vertical(m, fighter, false);
        else
            crouch(m, fighter);
        break;
    case PAD_DOWN | PAD_RIGHT:
    case PAD_DOWN | PAD_LEFT:
        if (fighter_try_guard(m, fighter)) {
            speeds_clear(m, fighter);
        } else if (flight) {
            fly_diagonal(m, fighter, forward, false);
        } else if (hd_r8(m, fighter + FT_STATE) != 3) {
            crouch(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 8);  /* déjà accroupi : l'animation commence à la trame 8 */
        }
        break;
    case PAD_UP:
        if (flight) {
            fly_vertical(m, fighter, true);
            break;
        }
        fighter_set_state(m, fighter, 5);
        hd_w16(m, fighter + FT_JUMP_Y, fighter_speed(m, fighter, JUMP_UP));
        hd_w16(m, fighter + FT_JUMP_X, 0);
        fighter_draw_front(m, fighter);
        break;
    case PAD_UP | PAD_RIGHT:
    case PAD_UP | PAD_LEFT:
        if (!flight)
            leap(m, fighter, JUMP_UP, forward ? 6 : 7, forward ? JUMP_FORWARD : JUMP_BACK);
        else if (!faster(m, fighter) && fighter_try_guard(m, fighter))
            speeds_clear(m, fighter);
        else
            fly_diagonal(m, fighter, forward, true);
        break;
    default:
        fighter_stand(m, fighter);
        break;
    }
}
