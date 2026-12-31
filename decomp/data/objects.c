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

/* La même recherche, pour les appelants qui ne vérifient pas qu'une place est libre : ils écrivent alors après la dernière. */
uint16_t object_free_slot_or_end(const hd_machine *m, uint16_t owner)
{
    uint16_t at = object_free_slot(m, owner);
    return at ? at : (uint16_t)(first_slot(owner) + (OBJECTS_END - OBJECTS));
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

/* Fragment répété dans l'original : pose un objet immobile dans une place. */
void object_spawn(hd_machine *m, uint16_t object, uint16_t type_number, uint16_t x, uint16_t y)
{
    hd_w16(m, object, type_number);
    hd_w16(m, object + OB_IMAGE, 0);
    hd_w16(m, object + OB_FLAGS, 4);
    hd_w16(m, object + OB_X, x);
    hd_w16(m, object + OB_Y, y);
    hd_w16(m, object + OB_TIME, 0);
}

/* Le même fragment, écrit octet par octet : le second octet des drapeaux reste celui de l'objet précédent. */
void object_spawn_over(hd_machine *m, uint16_t object, uint16_t type_number, uint16_t x, uint16_t y)
{
    uint8_t left = hd_r8(m, object + OB_FLAGS + 1u);
    object_spawn(m, object, type_number, x, y);
    hd_w8(m, object + OB_FLAGS + 1u, left);
}

/* $0D:DE6C — S-CPU. Poussière sous un combattant qui touche le sol, s'il reste une place. */
void object_dust(hd_machine *m, uint16_t fighter)
{
    uint16_t object = object_free_slot(m, fighter);
    if (object)
        object_spawn(m, object, 0x0D8A, hd_r16(m, fighter + FT_X_INT), 0x00C8);
}

/* $0D:EB45 — S-CPU. Objet placé dans l'image, d'après la table $0D:EB88 : 1, double KO ; 2, KO. L'octet
 * haut de la hauteur est remis à 0. */
void object_spawn_on_screen(hd_machine *m, uint8_t which)
{
    uint32_t from = 0x0DEB88 + which * 16u;
    hd_w16(m, OBJECTS, hd_r16(m, from));
    hd_w16(m, OBJECTS + OB_IMAGE, hd_r16(m, from + 2));
    hd_w16(m, OBJECTS + OB_FLAGS, hd_r16(m, from + 4));
    hd_w16(m, OBJECTS + OB_X, hd_r16(m, from + 6) + hd_r16(m, G_CAMERA_X_INT));
    hd_w16(m, OBJECTS + OB_Y, hd_r16(m, from + 9) + hd_r16(m, G_CAMERA_Y_INT));
    hd_w16(m, OBJECTS + 0x0A, 0);
    hd_w16(m, OBJECTS + 0x0C, 0);
    hd_w16(m, OBJECTS + 0x0E, 0);
}
