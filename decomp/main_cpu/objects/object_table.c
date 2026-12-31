#include "object_table.h"
#include "game.h"

typedef void (*object_routine)(hd_machine *m, uint16_t object);

static object_routine routine_at(uint32_t address)
{
    static const struct { uint32_t address; object_routine run; } ROUTINES[] = {
#define OBJECT(address, name) { address, name },
        HD_OBJECT_ROUTINES(OBJECT)
#undef OBJECT
    };
    for (unsigned i = 0; i < sizeof ROUTINES / sizeof *ROUTINES; i++) {
        if (ROUTINES[i].address == address)
            return ROUTINES[i].run;
    }
    return 0;                                      /* $0F:B47D, numéro 0 de presque toutes les familles : rien à faire */
}

/* $0F:B789, B968, BED8, C028, C4BE, C9DD, CFC4, C5CB, D514, D9FA et E0D7 — S-CPU, une par famille : la table des routines par numéro.
 * L'original ne vérifie pas le numéro. */
void object_run(hd_machine *m, uint16_t object)
{
    static const struct { uint16_t table; uint8_t count; } FAMILIES[] = {
        { 0xB79F, 10 }, { 0xB97E, 16 }, { 0xBEEE, 7 }, { 0xC03E, 15 }, { 0xC4D4, 6 }, { 0xC9F3, 13 }, { 0xCFDA, 22 }, { 0xC5E1, 11 },
        { 0xD52A, 24 }, { 0xDA10, 27 }, { 0xE0ED, 39 },
    };
    unsigned family = hd_r8(m, object) & 15, number = hd_r8(m, object + OB_NUMBER);
    if (family >= sizeof FAMILIES / sizeof *FAMILIES || number >= FAMILIES[family].count)
        return;
    object_routine run = routine_at(0x0F0000u | hd_r16(m, 0x0F0000u + FAMILIES[family].table + number * 2u));
    if (run)
        run(m, object);
}
