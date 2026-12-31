#include "situation.h"
#include "fighter.h"
#include "game.h"

enum { GROUND = 0xC8 };

/* Liste d'états terminée par 0, en banque $0D, choisie par personnage. */
static bool state_listed(const hd_machine *m, uint32_t table, uint16_t whose, int state)
{
    uint32_t list = 0x0D0000 | hd_r16(m, table + hd_r8(m, whose) * 2u);
    for (int s; (s = hd_r8(m, list)) != 0; list++) {
        if (s == state)
            return true;
    }
    return false;
}

static bool between(int value, int low, int end) { return value >= low && value < end; }

/* Démonstration, entraînement ou moins de 81 de ki. */
static bool special_allowed(const hd_machine *m, uint16_t fighter)
{
    return hd_r8(m, G_DEMO) || hd_r8(m, G_GAME_TYPE) == 3 || hd_r16(m, fighter + FT_KI) < 0x51;
}

/* $0D:F652 — S-CPU. Les conditions sont dans +$4C, +$4D et +$4E ; les manipulations en exigent certaines. */
void fighter_situation(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    int state = hd_r8(m, fighter + FT_STATE), theirs = hd_r8(m, other + FT_STATE);
    bool attacking = hd_r8(m, fighter + FT_FLAGS_25) & 0x80;
    int flags[3] = { 0, 0, 0x80 };
    if (special_allowed(m, fighter))
        flags[0] |= 0x40;

    if (hd_r8(m, G_FLIGHT)) {
        flags[0] |= 0x10;
        if (theirs != 0x73 && !between(theirs, 0x7E, 0x81))
            flags[0] |= 0x20;
        if (!between(theirs, 0x74, 0x78))
            flags[1] |= 0x10;
        if (state_listed(m, 0x0DF8E7, fighter, state))
            flags[1] |= 0x20;
        else if (state_listed(m, 0x0DF90E, fighter, state))
            flags[1] |= 0x40;
    } else {
        uint16_t y = hd_r16(m, fighter + FT_Y_INT), their_y = hd_r16(m, other + FT_Y_INT);
        if (y == GROUND)
            flags[0] |= 0x01;
        else if (!hd_r8(m, fighter + FT_JUMP_ATTACKS))
            flags[0] |= 0x02;
        flags[0] |= their_y == GROUND ? 0x04 : 0x08;
        if (theirs != 0x0E && theirs != 0x10 && !between(theirs, 0x19, 0x24) && !between(theirs, 0x31, 0x3B))
            flags[0] |= 0x20;                      /* il peut être touché */
        if (their_y >= y)
            flags[0] |= 0x80;
        else
            flags[1] |= 0x01;
        if (hd_r8(m, I_FREEZE)) {
            if (between(theirs, 0x13, 0x21) || between(theirs, 0x74, 0x80))
                flags[1] |= 0x02;                  /* un coup vient de porter */
            else if (between(theirs, 0x0F, 0x13) || between(theirs, 0x72, 0x74))
                flags[1] |= 0x04;                  /* un coup vient d'être bloqué */
        }
        if (!between(theirs, 0x13, 0x22) && theirs != 0x42 && theirs != 0x43)
            flags[1] |= 0x10;
        if (state_listed(m, 0x0DF8E7, fighter, state))
            flags[1] |= attacking ? 0x20 : 0xA0;
        else if (state_listed(m, 0x0DF90E, fighter, state)) {
            flags[1] |= 0x40;
            if (!attacking)
                flags[2] |= 0x01;
        }
        if (!(hd_r8(m, other + FT_FLAGS_25) & 8) && (theirs == 0 || theirs == 3))
            flags[2] |= 0x10;
        /* À portée de prise, si l'autre peut être saisi. */
        if (!hd_r8(m, other + FT_WAKE_TIME) && !hd_r8(m, other + FT_NO_THROW_TIME) && !state_listed(m, 0x0DF931, other, theirs)) {
            int16_t d = (int16_t)(hd_r16(m, fighter + FT_X_INT) - hd_r16(m, other + FT_X_INT));
            uint16_t distance = (uint16_t)(d < 0 ? -d : d);
            uint32_t character = hd_r8(m, fighter) * 2u;
            if (hd_r16(m, 0x0DF95B + character) >= distance)
                flags[2] |= 0x20;
            if (hd_r16(m, 0x0DF96F + character) >= distance)
                flags[2] |= 0x40;
        }
    }
    for (uint32_t i = 0; i < 3; i++)
        hd_w8(m, fighter + FT_SITUATION + i, flags[i]);
}
