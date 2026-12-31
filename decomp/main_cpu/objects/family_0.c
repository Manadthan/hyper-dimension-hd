/* Objets de la famille 0, par numéro : ceux du personnage 0. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"

/* $0F:B7BE — S-CPU. Numéros $02, $03 : file droit pendant 80 trames, couleurs changeantes. */
void object_0_02(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_palette_blink(m, object);
    object_move(m, object);
}

/* $0F:B803 — S-CPU. Numéro $04 : file droit pendant 80 trames, deux images. */
void object_0_04(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_blink(m, object);
    object_move(m, object);
}

/* L'objet reste sur le propriétaire tant que celui-ci est dans cet état, avant l'étape `end`, dont il suit les images. */
static void on_owner_until(hd_machine *m, uint16_t object, uint8_t state, int end, int first)
{
    if (hd_r8(m, I_FREEZE))
        return;
    uint16_t owner = object_owner(object);
    int phase = hd_r8(m, owner + FT_PHASE);
    if (phase >= end || hd_r8(m, owner + FT_STATE) != state) {
        object_destroy(m, object);
        return;
    }
    hd_w8(m, object + OB_IMAGE, phase + first);
    object_on_owner_screen(m, object);
}

/* $0F:B828 — S-CPU. Numéro $05 : accompagne les étapes 2 à 5 de l'état $3C. */
void object_0_05(hd_machine *m, uint16_t object)
{
    on_owner_until(m, object, 0x3C, 6, -2);
}

/* $0F:B862 — S-CPU. Numéro $06 : en mode 1 seulement, posé sur le propriétaire tant qu'il est au repos (état 0 ou $60) ; 27 images
 * de quatre trames, sans fin (table $0F:B8B2). */
void object_0_06(hd_machine *m, uint16_t object)
{
    if ((hd_r8(m, G_MODE) & 0x7F) != 1) {
        object_destroy(m, object);
        return;
    }
    object_on_owner(m, object, 0, 0);
    if (OWNER_LEFT(m, object, 0x00, 0x60))
        return;
    if (!(hd_r8(m, G_FRAME) & 3) && object_aged(m, object, 0x1B))
        hd_w8(m, object + OB_TIME, 0);
    object_image_by_time(m, object, 0x0FB8B2);
}

/* $0F:B8CD — S-CPU. Numéro $07 : accompagne l'état $3E, une image par étape à partir de la troisième. */
void object_0_07(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE) && !OWNER_LEFT(m, object, 0x3E))
        hd_w8(m, object + OB_IMAGE, hd_r8(m, object_owner(object) + FT_PHASE) - 3);
}

/* $0F:B8F2 — S-CPU. Numéro $08 : suit le propriétaire dans l'état $AE, pendant les trois premières images de huit. */
void object_0_08(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || OWNER_LEFT(m, object, 0xAE))
        return;
    object_on_owner(m, object, 0, 0);
    int image = hd_r8(m, object_owner(object) + FT_IMAGE) & 7;
    if (image >= 3)
        object_destroy(m, object);
    else
        hd_w8(m, object + OB_IMAGE, image);
}

/* $0F:B92E — S-CPU. Numéro $09 : accompagne les étapes 0 à 2 de l'état $3F. */
void object_0_09(hd_machine *m, uint16_t object)
{
    on_owner_until(m, object, 0x3F, 3, 1);
}
