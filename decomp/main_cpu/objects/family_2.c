/* Objets de la famille 2, par numéro : ceux du personnage 2. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"

/* $0F:BF07 — S-CPU. Numéro $02 : accompagne les étapes 2 à 4 des états $AD, $D4 et $D5, une image par étape. */
void object_2_02(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || OWNER_LEFT(m, object, 0xAD, 0xD4, 0xD5))
        return;
    int phase = hd_r8(m, object_owner(object) + FT_PHASE);
    if (phase >= 5) {
        object_destroy(m, object);
        return;
    }
    hd_w8(m, object + OB_IMAGE, phase - 2);
    object_palette_cycle(m, object, 0x0FBF9A);
    object_move(m, object);
}

/* $0F:BF44 — S-CPU. Numéros $03, $04 : file droit pendant 80 trames. */
void object_2_03(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_blink(m, object);
    object_palette_cycle(m, object, 0x0FBF9A);
    object_move(m, object);
}

static void follow_owner_x(hd_machine *m, uint16_t object)
{
    hd_add8(m, object + OB_TIME, 1);
    hd_w16(m, object + OB_X, hd_r16(m, object_owner(object) + FT_SCREEN_X + 1u));
}

/* $0F:BFA4 — S-CPU. Numéro $05 : suit le propriétaire en largeur seulement. L'image est dans les quatre bits hauts du temps, les
 * trames dans les autres : six images de six trames. */
void object_2_05(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    int time = hd_r8(m, object + OB_TIME);
    if (time >= 0x55) {
        object_destroy(m, object);
        return;
    }
    if ((time & 0x0F) >= 6)
        time = (time & 0xF0) + 0x10;
    hd_w8(m, object + OB_TIME, time);
    hd_w8(m, object + OB_IMAGE, time >> 4);
    follow_owner_x(m, object);
}

/* $0F:BFE7 — S-CPU. Numéro $06 : le suit de même ; cinq images de huit trames, la dernière de quatre (table $0F:C023). */
void object_2_06(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    int time = hd_r8(m, object + OB_TIME);
    if (time >= 0x24) {
        object_destroy(m, object);
        return;
    }
    hd_w8(m, object + OB_IMAGE, hd_r8(m, 0x0FC023u + (unsigned)(time >> 3)));
    follow_owner_x(m, object);
}
