#include "objects.h"
#include "game.h"

/* Vrai pour un objet présent et qui peut toucher : bits 6 et 7 mis. */
bool object_active(const hd_machine *m, uint16_t object)
{
    return (hd_r8(m, object) & 0xC0) == 0xC0;
}

/* Famille en bits 0 à 3 et numéro en bits 8 à 15. */
uint16_t object_kind(const hd_machine *m, uint16_t object)
{
    return hd_r16(m, object) & 0xFF0F;
}

/* Première place d'un propriétaire, combattant ou objet : l'original teste le bit 9 de l'adresse. */
static uint16_t first_slot(uint16_t owner)
{
    return (uint16_t)(OBJECTS + ((owner & 0x200) >> 5));
}

/* $0D:D905 — S-CPU et SA-1. Première place libre d'un combattant, ou 0. */
uint16_t object_free_slot(const hd_machine *m, uint16_t owner)
{
    for (uint16_t at = first_slot(owner); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (!hd_r8(m, at))
            return at;
    }
    return 0;
}

/* $0D:D932 — SA-1. À défaut de place libre, celle d'un simple effet, qu'un nouveau peut remplacer. */
uint16_t object_effect_slot(const hd_machine *m, uint16_t owner)
{
    static const uint16_t EFFECTS[] = { 0x0D0A, 0x0E0A, 0x0E09, 0x0F09, 0x1009, 0x1109, 0x1209, 0x1309, 0x1409 };
    for (uint16_t at = first_slot(owner); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        for (unsigned i = 0; i < sizeof EFFECTS / sizeof *EFFECTS; i++) {
            if (object_kind(m, at) == EFFECTS[i])
                return at;
        }
    }
    return 0;
}

/* $0F:B613 — S-CPU et SA-1. Combattant à qui appartient un objet. */
uint16_t object_owner(uint16_t object)
{
    return object & OBJECT_SIZE ? PLAYER_2 : PLAYER_1;
}

/* $0F:B4ED — S-CPU et SA-1. Libère la place d'un objet ; la table $0F:B527 dit lesquels éteignent aussi un rayon. */
void object_destroy(hd_machine *m, uint16_t object)
{
    uint32_t list = 0x0F0000 | hd_r16(m, 0x0FB527 + (hd_r8(m, object) & 15) * 2u);
    if (hd_r8(m, list + hd_r8(m, object + 1u)))
        hd_w8(m, object & OBJECT_SIZE ? I_BEAM_2 + 1 : I_BEAM_1 + 1, 1);
    hd_w8(m, object, 0);
}
