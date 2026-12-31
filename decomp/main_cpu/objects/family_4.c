/* Objets de la famille 4, par numéro : ceux du personnage 4. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"

/* $0F:C4E3 — S-CPU. Numéro $02 : six images de quatre trames, dans les états $AF, $D4 et $D5. */
void object_4_02(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0xAF, 0xD4, 0xD5) && !hd_r8(m, I_FREEZE))
        object_animate(m, object, 4, 6, OBJECT_ONCE);
}

/* $0F:C521 — S-CPU. Numéro $03 : deux images de quatre trames. */
void object_4_03(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_animate(m, object, 4, 2, OBJECT_ONCE);
}

/* $0F:C548 — S-CPU. Numéro $04 : file droit pendant 80 trames ; une image sur deux change de couleur à chaque trame. */
void object_4_04(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    bool plain = hd_r8(m, object + OB_TIME) != 1 && hd_r8(m, G_FRAME) & 4;
    if (!plain)
        object_palette_next(m, object, FT_WORK_0, 0x0FC5A3);
    hd_w8(m, object + OB_IMAGE, plain);
    object_move(m, object);
}

/* $0F:C5AD — S-CPU. Numéro $05 : file droit pendant 120 trames ; l'original le fait encore avancer après l'avoir détruit. */
void object_4_05(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_expires(m, object, 0x78);
    object_move(m, object);
}
