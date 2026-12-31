/* Objets de la famille 8, par numéro : ceux du personnage 8. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"

/* $0F:D55A — S-CPU. Numéro $01, comme celui des familles 3, 6 et 7. */
void object_8_01(hd_machine *m, uint16_t object)
{
    object_drift(m, object);
}

/* $0F:D55D — S-CPU. Numéros $04, $17 : suit le propriétaire dans les états $A5, $B0 et $CE ; dans $A6, $B1 et $CF, seulement
 * pendant l'image de $F0 trames. Une image de quatre trames, puis deux en alternance. */
void object_8_04(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 0, 0);
    if (OWNER_LEFT(m, object, 0xA5, 0xCE, 0xB0, 0xA6, 0xCF, 0xB1))
        return;
    uint16_t owner = object_owner(object);
    int state = hd_r8(m, owner + FT_STATE);
    if ((state == 0xA6 || state == 0xCF || state == 0xB1) && hd_r8(m, owner + FT_FRAME_TIME) != 0xF0) {
        object_destroy(m, object);
        return;
    }
    if (!hd_r8(m, object + OB_IMAGE)) {
        if (!object_aged(m, object, 4))
            return;
        hd_w8(m, object + OB_TIME, 0);
    }
    hd_w8(m, object + OB_IMAGE, ((hd_r8(m, G_FRAME) & 4) >> 2) + 1);
}

/* $0F:D5D5 — S-CPU. Numéro $16 : sur le propriétaire tant qu'il montre l'image $7E ou $85 ; trois images de quatre trames. */
void object_8_16(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 0, 0);
    int shown = hd_r8(m, object_owner(object) + FT_IMAGE);
    if (shown != 0x7E && shown != 0x85) {
        object_destroy(m, object);
        return;
    }
    if (hd_r8(m, G_FRAME) & 3)
        return;
    int image = (hd_r8(m, object + OB_IMAGE) + 1) & 0xFF;
    hd_w8(m, object + OB_IMAGE, image < 3 ? image : 0);
}

/* $0F:D60E — S-CPU. Numéro $02 : sur le propriétaire, une image par étape, pendant neuf étapes (table $0F:D648). */
void object_8_02(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    uint32_t phase = hd_r8(m, object_owner(object) + FT_PHASE);
    if (phase >= 9) {
        object_destroy(m, object);
        return;
    }
    object_on_owner(m, object, 0, 0);
    hd_w8(m, object + OB_IMAGE, hd_r8(m, 0x0FD648 + phase));
}

static void owner_x(hd_machine *m, uint16_t object)
{
    hd_w16(m, object + OB_X, hd_r16(m, object_owner(object) + FT_X_INT));
}

/* $0F:D651 — S-CPU. Numéro $03 : neuf trames, suit en largeur le propriétaire dans les états $0C et $71. */
void object_8_03(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0x0C, 0x71))
        return;
    owner_x(m, object);
    object_expires(m, object, 0x0A);
}

/* $0F:D67F — S-CPU. Numéro $06 : sur le propriétaire dans les états $9A et $C4 ; une image de sept trames, deux de quatre. */
void object_8_06(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 0, 0);
    if (!OWNER_LEFT(m, object, 0xC4, 0x9A))
        object_animate(m, object, hd_r8(m, object + OB_IMAGE) ? 4 : 7, 3, OBJECT_ONCE);
}

/* $0F:D6E6 — S-CPU. Numéro $0A : suit en largeur le propriétaire dans les états $0C et $71, avant l'étape 5 ; dix trames sans fin
 * (table $0F:D72F). */
void object_8_0a(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0x0C, 0x71))
        return;
    owner_x(m, object);
    if (hd_r8(m, object_owner(object) + FT_PHASE) >= 5) {
        object_destroy(m, object);
        return;
    }
    if (hd_r8(m, object + OB_TIME) >= 0x0A)
        hd_w8(m, object + OB_TIME, 0);
    object_image_by_time(m, object, 0x0FD72F);
    hd_add8(m, object + OB_TIME, 1);
}

/* $0F:D739 — S-CPU. Numéro $0B : neuf trames, suit le propriétaire en largeur (table $0F:D76A). */
void object_8_0b(hd_machine *m, uint16_t object)
{
    owner_x(m, object);
    object_play_once(m, object, 0x0FD76A, 0x0A);
}

/* $0F:D774 — S-CPU. Numéro $05 : trois points au-dessus du propriétaire dans les états $AC et $D5, une image par étape, pendant cinq
 * étapes (table $0F:D7B7). */
void object_8_05(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xAC, 0xD5))
        return;
    uint32_t phase = hd_r8(m, object_owner(object) + FT_PHASE);
    if (phase >= 5) {
        object_destroy(m, object);
        return;
    }
    object_on_owner(m, object, 0, -3);
    hd_w8(m, object + OB_IMAGE, hd_r8(m, 0x0FD7B7 + phase));
}

/* $0F:D7C0 — S-CPU. Numéro $08 : 14 trames sur place, dans l'état $92 (table $0F:D7EF). */
void object_8_08(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0x92))
        object_play_once(m, object, 0x0FD7EF, 0x0F);
}

/* $0F:D7FF — S-CPU. Numéro $09 : 14 trames sur place, dans l'état $94 (table $0F:D82E). */
void object_8_09(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0x94))
        object_play_once(m, object, 0x0FD82E, 0x0F);
}

/* $0F:D83E — S-CPU. Numéros $0C, $0D, $0E : file droit pendant 52 trames, éclate à la hauteur $C8. */
void object_8_0c(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x35))
        return;
    if (hd_r8(m, object + OB_Y) >= 0xC8)
        object_become(m, object, 0x028A);
    else
        object_flicker_move(m, object);
}

/* Tête de rayon, tenue pendant l'état $AE, ou $D7 en vol. */
static void beam_head(hd_machine *m, uint16_t object, uint8_t largest)
{
    object_beam_follow(m, object, largest);
    if (!object_head_left(m, object, 0xAE, 0xD7))
        object_move(m, object);
}

/* $0F:D87E — S-CPU. Numéro $0F : la seule des trois que l'arrêt sur image immobilise. */
void object_8_0f(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        beam_head(m, object, 0x11);
}

/* $0F:D88F — S-CPU. Numéro $10. */
void object_8_10(hd_machine *m, uint16_t object)
{
    beam_head(m, object, 0x19);
}

/* $0F:D898 — S-CPU. Numéro $11. */
void object_8_11(hd_machine *m, uint16_t object)
{
    beam_head(m, object, 0x21);
}

/* $0F:D8BE — S-CPU. Numéros $12, $13 : le rayon suit l'objet et grossit de deux points par trame ; à partir de $40, sa taille vibre
 * (table $0F:D939). L'image donne la taille ; dure autant que le rayon et l'état $AF, ou $D8 en vol. */
void object_8_12(hd_machine *m, uint16_t object)
{
    uint32_t beam = beam_of(object_owner(object));
    if (hd_r8(m, I_FREEZE))
        return;
    object_beam_follow(m, object, 0x41);
    object_beam_follow(m, object, 0x41);
    int size = hd_r8(m, beam + BM_SIZE);
    if (size >= 0x40) {
        /* L'octet haut de l'indice est resté dans A : celui de la hauteur de l'objet, 0 tant qu'il est dans le décor. */
        uint32_t at = (uint32_t)hd_r8(m, object + OB_Y + 1u) << 8 | (hd_r8(m, G_FRAME) & 3);
        size = (uint8_t)(0x40 + hd_r8(m, 0x0FD939 + at));
        hd_w8(m, beam + BM_SIZE, size);
    }
    hd_w8(m, object + OB_IMAGE, size >> 2);
    if (!hd_r8(m, beam) || object_owner_left(m, object, hd_r8(m, G_FLIGHT) ? 0xD8 : 0xAF))
        object_destroy(m, object);
}

/* Là où le propriétaire est dessiné. */
static void on_drawing(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    hd_w16(m, object + OB_X, hd_r16(m, owner + FT_X_INT) + hd_r16(m, owner + FT_DRAW_X));
    hd_w16(m, object + OB_Y, hd_r16(m, owner + FT_Y_INT) + hd_r16(m, owner + FT_DRAW_Y));
}

/* $0F:D93D — S-CPU. Numéro $14 : une image par étape du propriétaire, à partir de la deuxième ; c'est lui qui l'enlève. */
void object_8_14(hd_machine *m, uint16_t object)
{
    on_drawing(m, object);
    hd_w8(m, object + OB_IMAGE, hd_r8(m, object_owner(object) + FT_PHASE) - 2);
}

/* $0F:D962 — S-CPU. Numéro $15 : 79 trames sans fin, dans l'état $82 (table $0F:D9AB). */
void object_8_15(hd_machine *m, uint16_t object)
{
    on_drawing(m, object);
    if (!OWNER_LEFT(m, object, 0x82))
        object_play_loop(m, object, 0x0FD9AB, 0x4F);
}
