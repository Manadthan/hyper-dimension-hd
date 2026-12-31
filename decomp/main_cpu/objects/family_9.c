/* Objets de la famille 9, par numéro : ceux du personnage 9. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"
#include "graphics.h"

/* $0F:DA46 — S-CPU. Numéro $00 : sur le propriétaire pendant l'état $0C, ou $71 en vol ; cinq images de quatre trames, sans fin.
 * L'original ne copie que l'octet bas de la position. */
void object_9_00(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    if (object_owner_left(m, object, hd_r8(m, G_FLIGHT) ? 0x71 : 0x0C)) {
        object_destroy(m, object);
        return;
    }
    hd_w8(m, object + OB_X, hd_r8(m, owner + FT_X_INT));
    hd_w8(m, object + OB_Y, hd_r8(m, owner + FT_Y_INT));
    object_animate(m, object, 4, 5, 0);
}

/* $0F:DA85 — S-CPU. Numéro $01 : morceau lancé qui tourne sur lui-même et retombe ; une fois au sol (étape 1), revient vers le
 * propriétaire d'un point par trame et, à moins de 24 points, disparaît en mettant à $E9 le temps de son état. */
void object_9_01(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    int frame = hd_r8(m, G_FRAME);
    if (hd_r8(m, object + OB_TIME) != 1) {
        uint16_t speed = hd_r16(m, object + OB_SPEED_Y);
        if (!(frame & 7))
            hd_w8(m, object + OB_FLAGS, hd_r8(m, object + OB_FLAGS) ^ 0xC0);
        hd_w8(m, object + OB_IMAGE, speed & 0x8000 ? 0 : 1);
        object_move_x(m, object);
        if (!(speed & 0x8000) && (uint16_t)(speed + hd_r16(m, object + OB_Y - 1u)) >= 0xC800) {
            hd_w16(m, object + OB_Y - 1u, 0xC800);
            hd_w16(m, object + OB_SPEED_Y, 0);
            hd_add16(m, object + OB_TIME, 1);
            return;
        }
        object_fall_y(m, object);
        return;
    }
    uint16_t owner = object_owner(object), x = hd_r16(m, owner + FT_X_INT);
    hd_clear8(m, object + OB_FLAGS, 0xC0);
    if (frame & 0x0F)
        hd_w8(m, object + OB_IMAGE, ((frame & 0x10) >> 4) + 2);
    hd_add16(m, object + OB_X, x < hd_r16(m, object + OB_X) ? -1 : 1);
    if (hd_distance(x, hd_r16(m, object + OB_X)) < 0x18) {
        object_destroy(m, object);
        hd_w16(m, owner + FT_STATE_TIME, 0xE9);
    }
}

/* $0F:DB60 — S-CPU. Numéros $02, $03, $04, $05, $0A : file droit pendant 80 trames ; une image sur deux change de couleur à chaque
 * trame. */
void object_9_02(hd_machine *m, uint16_t object)
{
    if (object_expires(m, object, 0x50))
        return;
    bool colored = hd_r8(m, object + OB_TIME) == 1 || hd_r8(m, G_FRAME) & 4;
    if (colored)
        object_palette_next(m, object, FT_WORK_2, 0x0FDBAE);
    hd_w8(m, object + OB_IMAGE, colored);
    object_move(m, object);
}

/* $0F:DBB8 — S-CPU. Numéros $06, $07, $1A : 21 trames sur place, dans les états $B3, $F4 et $F5 (table $0F:DBF1). */
void object_9_06(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0xB3, 0xF4, 0xF5))
        object_play_once(m, object, 0x0FDBF1, 0x16);
}

/* $0F:DC08 — S-CPU. Numéro $0D : comme le numéro $0B, mais devient le $0C en touchant le sol. */
void object_9_0d(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (hd_r16(m, object + OB_Y) < 0xC8) {
        object_9_0b(m, object);
        return;
    }
    hd_w16(m, object, 0x0C89);
    hd_w16(m, object + OB_SPEED_X, 0);
    hd_w16(m, object + OB_SPEED_Y, 0);
    hd_w16(m, object + OB_TIME, 0);
}

/* $0F:DC2D — S-CPU. Numéro $0B : file droit pendant 63 trames, huit images de huit trames. */
void object_9_0b(hd_machine *m, uint16_t object)
{
    if (object_expires(m, object, 0x40))
        return;
    if (hd_r8(m, object + OB_TIME) < 2)
        fighter_extra_palette_load(m, object_owner(object), 0x0106);
    hd_w8(m, object + OB_IMAGE, hd_r8(m, object + OB_TIME) >> 3);
    object_move(m, object);
}

/* $0F:DC65 — S-CPU. Numéro $0C : dix trames, trois images de quatre trames. */
void object_9_0c(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x0B))
        return;
    hd_w8(m, object + OB_IMAGE, hd_r8(m, object + OB_TIME) >> 2);
    object_move(m, object);
}

/* $0F:DC87 — S-CPU. Numéro $09 : file droit pendant 80 trames. */
void object_9_09(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_blink(m, object);
    object_move(m, object);
}

/* $0F:DCAC — S-CPU. Numéro $08 : 23 trames sur place, dans les états $AF et $B0 (table $0F:DCEE) ; en disparaissant, remet à 0
 * l'octet +$F1 du propriétaire. */
void object_9_08(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (OWNER_LEFT(m, object, 0xAF, 0xB0) || object_expires(m, object, 0x18))
        hd_w8(m, object_owner(object) + FT_WORK_1, 0);
    else
        object_image_by_time(m, object, 0x0FDCEE);
}

/* $0F:DD07 — S-CPU. Numéro $0E. Les numéros $0E à $16 sont les morceaux attachés à la tête de rayon ($17, $18 ou $19) : chacun a sa
 * place autour d'elle, et une table des durées de ses images. */
void object_9_0e(hd_machine *m, uint16_t object)
{
    object_follow(m, object, -0x10, -0x2A, 0x0FDD4D, 7);
}

/* $0F:DD54 — S-CPU. Numéro $0F. */
void object_9_0f(hd_machine *m, uint16_t object)
{
    object_follow(m, object, 0x19, -0x23, 0x0FDD9A, 8);
}

/* $0F:DDA2 — S-CPU. Numéro $10. */
void object_9_10(hd_machine *m, uint16_t object)
{
    object_follow(m, object, 5, 0x20, 0x0FDDE8, 7);
}

/* $0F:DDEF — S-CPU. Numéro $11. */
void object_9_11(hd_machine *m, uint16_t object)
{
    object_follow(m, object, -0x2C, -3, 0x0FDE35, 5);
}

/* $0F:DE3A — S-CPU. Numéro $12. */
void object_9_12(hd_machine *m, uint16_t object)
{
    object_follow(m, object, 0x16, -0x0B, 0x0FDE80, 6);
}

/* $0F:DE86 — S-CPU. Numéro $13. */
void object_9_13(hd_machine *m, uint16_t object)
{
    object_follow(m, object, 0x0E, 0x0F, 0x0FDECC, 6);
}

/* $0F:DED2 — S-CPU. Numéro $14. */
void object_9_14(hd_machine *m, uint16_t object)
{
    object_follow(m, object, -0x19, -4, 0x0FDF18, 5);
}

/* $0F:DF1D — S-CPU. Numéro $15. */
void object_9_15(hd_machine *m, uint16_t object)
{
    object_follow(m, object, 0x10, 0, 0x0FDF58, 6);
}

/* $0F:DF5E — S-CPU. Numéro $16. */
void object_9_16(hd_machine *m, uint16_t object)
{
    object_follow(m, object, -0x10, 2, 0x0FDF9D, 6);
}

/* Tête de rayon, tenue pendant l'état $B4, ou $F7 en vol. */
static void beam_head(hd_machine *m, uint16_t object, uint8_t largest, uint32_t sizes, uint8_t base)
{
    if (hd_r8(m, I_FREEZE) || object_head_left(m, object, 0xB4, 0xF7))
        return;
    object_beam_pulse(m, object, largest, sizes, base);
    object_move(m, object);
}

/* $0F:DFD8 — S-CPU. Numéro $17 : le rayon le plus fin. */
void object_9_17(hd_machine *m, uint16_t object)
{
    beam_head(m, object, 0x15, 0x0FE029, 0x0E);
}

/* $0F:E02D — S-CPU. Numéro $18. */
void object_9_18(hd_machine *m, uint16_t object)
{
    beam_head(m, object, 0x1D, 0x0FE07E, 0x16);
}

/* $0F:E082 — S-CPU. Numéro $19 : le plus large. */
void object_9_19(hd_machine *m, uint16_t object)
{
    beam_head(m, object, 0x2D, 0x0FE0D3, 0x26);
}
