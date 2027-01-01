#include "palettes.h"
#include "game.h"

enum { KEPT = 0x0300, SCRIPTS = 0x1A10 };

static void send_later(hd_machine *m) { hd_set8(m, G_TRANSFERS, 0x80); }

/* $02:88BF — S-CPU. */
void palettes_keep(hd_machine *m, uint16_t from, uint16_t to)
{
    uint32_t at = from;
    do {
        hd_w16(m, KEPT + at, hd_r16(m, G_PALETTES + at));
        at += 2;
    } while (at < to);
}

/* $02:896F — S-CPU. Couleurs de la copie, chaque composante multipliée par `level` / 16. */
void palettes_scale(hd_machine *m, uint16_t from, uint16_t to, uint8_t level)
{
    uint32_t at = from, factor = (uint8_t)(level << 4);
    m->hardware->write(m, 0x4207, 0);                 /* débordement : le diviseur, 16 en $4206, est écrit sur deux octets */
    do {
        uint32_t color = hd_r16(m, KEPT + at), scaled = 0;
        for (int shift = 0; shift < 15; shift += 5)
            scaled |= (color >> shift & 31) * factor >> 8 << shift;
        hd_w16(m, G_PALETTES + at, (int)scaled);
        hd_spend(m, 5);                               /* trois multiplications */
        at += 2;
    } while (at < to);
    send_later(m);
}

/* $02:890C — S-CPU. */
bool palettes_fade_in(hd_machine *m, uint16_t from, uint16_t to)
{
    uint8_t level = hd_r8(m, G_FADE_STEP);
    if (level != 15) {
        palettes_scale(m, from, to, level);
        hd_w8(m, G_FADE_STEP, level + 1);
        return false;
    }
    uint32_t at = from;
    do {
        hd_w16(m, G_PALETTES + at, hd_r16(m, KEPT + at));
        at += 2;
    } while (at < to);
    send_later(m);
    return true;
}

/* $02:8940 — S-CPU. */
bool palettes_fade_out(hd_machine *m, uint16_t from, uint16_t to)
{
    uint8_t level = hd_r8(m, G_FADE_STEP);
    if (level) {
        palettes_scale(m, from, to, level);
        hd_w8(m, G_FADE_STEP, level - 1);
        return false;
    }
    uint32_t at = from;
    do {
        hd_w16(m, G_PALETTES + at, 0);
        at += 2;
    } while (at < to);
    send_later(m);
    return true;
}

/* Une suite : 6 octets. La table commence par le nombre d'images et l'image où l'on revient, l'adresse des durées et sa banque ;
 * viennent ensuite les palettes à changer, 6 octets chacune : taille (0 termine), destination, première image sur 24 bits. */
enum { SC_FLAGS = 0, SC_DELAY = 1, SC_INDEX = 2, SC_TABLE = 3, SCRIPT_SIZE = 6 };

void palette_script_start(hd_machine *m, unsigned which, uint8_t flags, uint32_t table)
{
    uint32_t script = SCRIPTS + which * SCRIPT_SIZE;
    hd_w8(m, script + SC_FLAGS, flags);
    hd_w8(m, script + SC_DELAY, 0);
    hd_w8(m, script + SC_INDEX, 0);
    hd_w16(m, script + SC_TABLE, (uint16_t)table);
    hd_w8(m, script + SC_TABLE + 2, (int)(table >> 16));
}

static void script_next(hd_machine *m, uint32_t script)
{
    uint32_t bank = (uint32_t)hd_r8(m, script + SC_TABLE + 2) << 16, table = bank | hd_r16(m, script + SC_TABLE);
    uint8_t flags = hd_r8(m, script + SC_FLAGS), index = hd_r8(m, script + SC_INDEX), count = hd_r8(m, table);
    hd_w8(m, script + SC_DELAY, hd_r8(m, hd_r24(m, table + 2) + index));
    uint8_t image = flags & SCRIPT_BACK ? (uint8_t)(count + ~index) : index;
    for (uint32_t entry = table + 5; hd_r8(m, entry); entry += 6) {
        uint32_t size = hd_r8(m, entry), to = G_PALETTES + hd_r16(m, entry + 1);
        uint32_t from = (uint32_t)hd_r8(m, entry + 5) << 16 | (uint16_t)(hd_r16(m, entry + 3) + size * image);
        for (uint32_t i = 0; i < size; i += 2)
            hd_w16(m, to + i, hd_r16(m, from + i));
    }
    if (++index == count) {
        if (!(flags & SCRIPT_LOOP))
            hd_w8(m, script + SC_FLAGS, flags & ~SCRIPT_ON);
        index = hd_r8(m, table + 1);
    }
    hd_w8(m, script + SC_INDEX, index);
    send_later(m);
}

/* $02:93B4 — S-CPU. Une trame des deux suites. */
void palette_scripts_step(hd_machine *m)
{
    for (uint32_t script = SCRIPTS; script < SCRIPTS + 2 * SCRIPT_SIZE; script += SCRIPT_SIZE) {
        if (!(hd_r8(m, script + SC_FLAGS) & SCRIPT_ON))
            continue;
        hd_add8(m, script + SC_DELAY, -1);
        if (hd_r8(m, script + SC_DELAY) & 0x80)
            script_next(m, script);
    }
}
