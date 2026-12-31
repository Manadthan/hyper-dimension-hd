/* Objets de la famille 7, par numéro : ceux du personnage 7. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"
#include "sound.h"

/* $0F:C5F7 — S-CPU. Numéro $01, comme celui des familles 3, 6 et 8. */
void object_7_01(hd_machine *m, uint16_t object)
{
    object_drift(m, object);
}

/* $0F:C5FA — S-CPU. Numéro $03 : retenu au bord de l'image jusqu'au sol, puis avance par bonds de 2 points par trame, avec une trame
 * d'arrêt entre deux. Quatre étapes, dans les bits bas de l'image : arrivée, arrêt, bond, arrêt. */
void object_7_03(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_palette_alternate(m, object);
    int step = hd_r8(m, object + OB_IMAGE) & 0x0F;
    if (step & 1) {
        if (object_aged(m, object, 2)) {
            hd_w8(m, object + OB_TIME, 0);
            object_speed_ahead(m, object, 0x200);
            hd_w16(m, object + OB_SPEED_Y, -0x400);
            hd_w8(m, object + OB_IMAGE, step == 3 ? 2 : hd_r8(m, object + OB_IMAGE) + 1);
        }
        return;
    }
    if (step == 2)
        object_fall(m, object);
    if (hd_r8(m, object + OB_Y) >= 0xC8) {
        hd_w16(m, object + OB_Y - 1u, 0xC800);
        hd_w16(m, object + OB_SPEED_X, 0);
        hd_w16(m, object + OB_SPEED_Y, 0);
        hd_add8(m, object + OB_IMAGE, 1);
    }
    if (step == 0)
        object_keep_on_screen(m, object);
    object_move(m, object);
}

/* $0F:C6FD — S-CPU. Numéro $04 : trois images de six trames, tenues par le propriétaire dans les états $AB, $D1 et $D2. */
void object_7_04(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    uint16_t owner = object_owner(object);
    hd_w16(m, object + OB_Y, hd_r16(m, owner + FT_Y_INT) - 0x2F);
    if (OWNER_LEFT(m, object, 0xAB, 0xD1, 0xD2))
        return;
    object_on_owner(m, object, hd_r8(m, owner + FT_STATE) == 0xAB ? -3 : -8, -0x2F);
    object_animate(m, object, 6, 3, OBJECT_ONCE);
}

/* $0F:C785 — S-CPU. Numéro $05 : file droit pendant 80 trames. */
void object_7_05(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_blink(m, object);
    object_move(m, object);
}

/* $0F:C7AA — S-CPU. Numéro $02 : accompagne les états $9A, $A7, $C4 et $CD ; première image à l'étape 1, la seconde ensuite. */
void object_7_02(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || OWNER_LEFT(m, object, 0x9A, 0xC4, 0xA7, 0xCD))
        return;
    hd_w8(m, object + OB_IMAGE, hd_r8(m, object_owner(object) + FT_PHASE) == 1 ? 0 : 1);
}

/* $0F:C7DF — S-CPU. Numéro $06 : file droit, deux images ; éclate au sol avec le son $0A, ou disparaît en bas de l'image en vol. */
void object_7_06(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    int floor = hd_r8(m, G_FLIGHT) ? 0xDF : 0xC8;
    if (hd_r8(m, object + OB_Y) <= floor) {
        if (object_aged(m, object, 6)) {
            hd_w8(m, object + OB_TIME, 0);
            hd_w8(m, object + OB_IMAGE, hd_r8(m, object + OB_IMAGE) ^ 1);
        }
        object_move(m, object);
        return;
    }
    hd_w8(m, object + OB_Y, floor - 8);
    object_destroy(m, object);
    if (hd_r8(m, G_FLIGHT))
        return;
    fighter_sound(m, object_owner(object), 0x0A);
    hd_w16(m, object, 0x028A);
    hd_w16(m, object + OB_IMAGE, 0);
    hd_w16(m, object + OB_FLAGS, 4);
    hd_w16(m, object + OB_TIME, 0);
}

/* $0F:C840 — S-CPU. Numéro $07 : 26 trames sur le propriétaire dans les états $A5 et $CC (table $0F:C883). */
void object_7_07(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 0, 0);
    if (!OWNER_LEFT(m, object, 0xA5, 0xCC))
        object_play_once(m, object, 0x0FC883, 0x1B);
}

/* $0F:C8A1 — S-CPU. Numéro $08 : le même, 31 trames (table $0F:C8E4). */
void object_7_08(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 0, 0);
    if (!OWNER_LEFT(m, object, 0xA5, 0xCC))
        object_play_once(m, object, 0x0FC8E4, 0x20);
}

/* $0F:C907 — S-CPU. Numéro $09 : retenu au bord de l'image pendant 16 trames au plus, ou jusqu'à la hauteur $DF, puis file à deux
 * points par trame en ondulant. */
void object_7_09(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_palette_alternate(m, object);
    if (hd_r8(m, object + OB_IMAGE) & 0x0F) {
        object_waver(m, object);
        object_move(m, object);
        return;
    }
    object_keep_on_screen(m, object);
    bool ready = object_aged(m, object, 0x10);
    if (!ready && hd_r8(m, object + OB_Y) >= 0xDF) {
        hd_w16(m, object + OB_Y, 0x00DF);
        ready = true;
    }
    if (ready) {
        object_speed_ahead(m, object, 0x200);
        hd_w16(m, object + OB_SPEED_Y, 0);
        hd_add8(m, object + OB_IMAGE, 1);
    }
    object_move(m, object);
}

/* $0F:C9BE — S-CPU. Numéro $0A : file droit, sans limite de temps ; deux images de six trames. */
void object_7_0a(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_animate(m, object, 6, 2, 0);
    object_move(m, object);
}
