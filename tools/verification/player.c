#include "player.h"
#include "game.h"

uint64_t random_state = 0x9E3779B97F4A7C15u;
uint32_t next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return (uint32_t)(random_state >> 16);
}

/* Manettes au hasard : une direction et des boutons tenus quelques trames. */
uint16_t random_pad(uint16_t previous)
{
    uint32_t r = next_random();
    if (r % 6)
        return previous;
    uint16_t direction = (uint16_t)((r >> 8 & 15) << 8), buttons = (uint16_t)(r >> 12 & 0xC0F0);
    return (uint16_t)((direction & 0x300) == 0x300 || (direction & 0xC00) == 0xC00 ? buttons : r & 0x40 ? direction : direction | buttons);
}

static void hold(player *p, uint16_t pad, int frames)
{
    while (frames-- > 0 && p->count < 160)
        p->pads[p->count++] = pad;
}

static void choose_command(const hd_machine *m, uint16_t fighter, player *p)
{
    uint32_t entries = 18;
    uint32_t list = 0x3D0000u + hd_r16(m, 0x0DF5CFu + (hd_r8(m, fighter) & 15) * 2u) + 0x9EEFu;
    if (hd_r8(m, G_FLIGHT)) {
        list += 0xC8;
        entries = 16;
    } else if (hd_r16(m, fighter + FT_Y_INT) < 0xC8) {
        list += 0x88;
        entries = 8;
    }
    int command = 0x80, needed = 0;
    for (int tries = 0; tries < 24; tries++) {
        uint32_t entry = list + (tries || next_random() % 2 ? next_random() : p->favorite) % entries * 8;
        int situation = (int)hd_r24(m, fighter + FT_SITUATION) | 0x6000;
        needed = (int)hd_r24(m, entry);
        command = hd_r8(m, entry + 4);
        if (!(command & 0x80) && ((needed & situation) == needed || tries >= 20))
            break;
    }
    p->count = p->next = 0;
    if (command & 0x80)
        return;
    uint32_t sequence = 0x0D0000u | hd_r16(m, 0x0DF2E6u + (uint32_t)command * 2);
    int first = hd_r16(m, sequence), steps = 0;
    while (hd_r16(m, sequence + 2u * (uint32_t)(steps + 1)))
        steps++;
    hold(p, 0, 2);
    if (needed & 0x6000) {
        hold(p, next_random() % 2 ? 0x4000 : 0x8000, 1);
        hold(p, 0, (int)(next_random() % 16));
    }
    for (; steps; steps--) {
        int step = hd_r16(m, sequence + 2u * (uint32_t)steps);
        if (step & 0x0001)
            hold(p, (uint16_t)(step & 0x0F00), hd_r16(m, G_CHARGE_TIME) + 3);
        else if (step & 0x0004)
            hold(p, (uint16_t)(step & 0xC0C0), 1);
        else
            hold(p, (uint16_t)(step & 0x0F00), 2);
    }
    int side = first & 0x0008 ? first & 0x0F30 : 0;
    if (first & 0x1000)
        side = first & 0x0F30 & -(first & 0x0F30);      /* une seule des directions admises */
    hold(p, (uint16_t)((first & 0xC0C0) | side), next_random() % 3 ? 1 + (int)(next_random() % 12) : 40);
}

uint16_t player_pad(const hd_machine *m, uint16_t fighter, player *p)
{
    if (p->next >= p->count && !p->rest--) {
        choose_command(m, fighter, p);
        p->approach = next_random() % 2 ? 60 : 0;
        p->rest = next_random() % 4 ? (int)(next_random() % 70) : 0;
    }
    if (p->next >= p->count)
        return p->last = random_pad(p->last);
    int ahead = (int16_t)(hd_r16(m, (fighter ^ 0x0300u) + FT_X_INT) - hd_r16(m, fighter + FT_X_INT));
    if (p->approach && p->approach-- && (ahead > 0x1C || ahead < -0x1C))
        return p->last = ahead > 0 ? 0x0100 : 0x0200;
    p->approach = 0;
    uint16_t pad = p->pads[p->next++];
    if (hd_r8(m, fighter + FT_FACING) & 0x40)            /* « avant » est à gauche ; L et R changent aussi */
        pad = (uint16_t)((pad & 0xFCCF) | (pad & 0x0110) << 1 | (pad & 0x0220) >> 1);
    return p->last = pad;
}
