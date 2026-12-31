/* Objets de la famille 5, par numéro : ceux du personnage 5. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"
#include "graphics.h"
#include "sound.h"

#include <stdlib.h>

/* Palettes de la table $0F:CA97, l'une après l'autre. */
static void cycle_colors(hd_machine *m, uint16_t object)
{
    object_palette_cycle(m, object, 0x0FCA97);
}

/* $0F:CA0D — S-CPU. Numéros $01, $02, $08 : tenu par le propriétaire dans les états $BD, $D6 et $D7, 26 trames ; 42 points
 * au-dessus de ses pieds, 6 devant. */
void object_5_01(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 6, -0x2A);
    if (OWNER_LEFT(m, object, 0xBD, 0xD6, 0xD7) || object_expires(m, object, 0x1B))
        return;
    hd_w8(m, object + OB_IMAGE, hd_r8(m, object + OB_TIME) >> 2);
    cycle_colors(m, object);
}

/* $0F:CAA1 — S-CPU. Numéros $03, $04 : file droit pendant 80 trames. */
void object_5_03(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_blink(m, object);
    cycle_colors(m, object);
    object_move(m, object);
}

/* Tête de rayon, huit points derrière son bord ; disparaît quand le propriétaire quitte l'état $BC, ou $D5 en vol. */
static void beam_head(hd_machine *m, uint16_t object, void (*animate)(hd_machine *, uint16_t))
{
    object_beam_stretch_from(m, object, 0, 8);
    animate(m, object);
    cycle_colors(m, object);
    if (object_owner_left(m, object, hd_r8(m, G_FLIGHT) ? 0xD5 : 0xBC))
        object_destroy(m, object);
    else
        object_move(m, object);
}

/* $0F:CACA — S-CPU. Numéro $05. */
void object_5_05(hd_machine *m, uint16_t object)
{
    beam_head(m, object, object_alternate_12);
}

/* $0F:CAF4 — S-CPU. Numéro $06. */
void object_5_06(hd_machine *m, uint16_t object)
{
    beam_head(m, object, object_cycle_3);
}

/* $0F:CB22 — S-CPU. Numéro $07. */
void object_5_07(hd_machine *m, uint16_t object)
{
    beam_head(m, object, object_cycle_4);
}

/* $0F:CB68 — S-CPU. Numéro $09 : retombe, rebondit une fois, reste au sol 16 trames et remet à 0 le compteur du propriétaire ;
 * seulement dans les états $B7 et $B8. */
void object_5_09(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xB7, 0xB8))
        return;
    int bounces = hd_r8(m, object + OB_IMAGE);
    if (bounces < 2) {
        object_fall(m, object);
        if (hd_r16(m, object + OB_Y) < 0xC8)
            return;
        hd_w16(m, object + OB_Y - 1u, 0xC800);
        hd_w16(m, object + OB_SPEED_Y, bounces ? 0 : -0x300);
        hd_add8(m, object + OB_IMAGE, 1);
    } else if (object_expires(m, object, 0x10)) {
        hd_w8(m, object_owner(object) + FT_WORK_0, 0);
    }
}

/* $0F:CC1A — S-CPU. Numéro $0A : file pendant 80 trames ; toutes les quatre, sa hauteur se corrige vers l'adversaire. */
void object_5_0a(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    object_blink(m, object);
    if (!(hd_r8(m, G_FRAME) & 3))
        object_rise_to_target(m, object);
    object_move(m, object);
}

/* $0F:CC83 — S-CPU. Numéro $0C : plusieurs entourent l'adversaire. Étapes 0 et 1, chacun gagne la place que lui donne son rang ;
 * 2, il attend le signal ; 3 et 4, il fond sur lui et éclate. À l'étape 3, l'original lit le côté où regarde un
 * combattant à une adresse restée dans Y ($0F:CDA7) : le C lit celui du propriétaire, ce qui ne compte que contre le personnage 3. */
void object_5_0c(hd_machine *m, uint16_t object)
{
    uint16_t target = object_target(object), owner = object_owner(object);
    uint16_t dx = 0, dy = 0;
    int step = hd_r8(m, object + OB_TIME);
    object_blink(m, object);
    if (step < 2) {                                /* autour de l'adversaire, à la place que donne le rang de l'objet */
        uint32_t offsets = 0x0FCE86 + (((uint32_t)object & 0xE0) >> 3);
        dx = hd_r16(m, offsets);
        dy = hd_r16(m, offsets + 2);
    }
    if (step == 2)
        return;
    if (step >= 5) {
        object_destroy(m, object);
        return;
    }
    object_target_place(m, object, &dx, &dy);
    if (hd_r8(m, (step == 4 ? target : owner) + FT_FACING) & 0x40)
        dx = (uint16_t)-dx;
    uint16_t x = (uint16_t)(hd_r16(m, target + FT_X_INT) + dx), y = (uint16_t)(hd_r16(m, target + FT_Y_INT) + dy);
    if (step == 0 || step == 3) {
        object_aim(m, object, x, y);
        hd_add8(m, object + OB_TIME, 1);
        return;
    }
    int far_x = abs((int16_t)(x - hd_r16(m, object + OB_X))), far_y = abs((int16_t)(y - hd_r16(m, object + OB_Y)));
    if (far_x >= (step == 1 ? 8 : 0x18) || far_y >= (step == 1 ? 8 : 0x10)) {
        object_move(m, object);
    } else if (step == 1) {
        hd_w16(m, object + OB_SPEED_X, 0);
        hd_w16(m, object + OB_SPEED_Y, 0);
        hd_add8(m, object + OB_TIME, 1);
    } else {
        object_destroy(m, object);
        fighter_sound(m, target, 0x0A);
        fighter_sound(m, target, 0x30);
        object_become(m, object, 0x028A);
    }
}

/* $0F:CEE8 — S-CPU. Numéro $0B : 11 points devant le propriétaire dans les états $B9, $BA, $D3 et $DA ; 49 trames d'animation sans fin
 * (table $0F:CF72) et huit palettes de durées propres (tables $0F:CFA4 et $0F:CFB4). */
void object_5_0b(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    hd_w16(m, object + OB_X, hd_r16(m, owner + FT_X_INT) + (hd_r8(m, owner + FT_FACING) & 0x40 ? -0x0B : 0x0B));
    if (OWNER_LEFT(m, object, 0xB9, 0xBA, 0xD3, 0xDA))
        return;
    object_play_loop(m, object, 0x0FCF72, 0x31);
    int left = (hd_r8(m, owner + FT_WORK_1) - 1) & 0xFF;
    if (left) {
        hd_w8(m, owner + FT_WORK_1, left);
        return;
    }
    unsigned rank = (hd_r8(m, owner + FT_WORK_0) + 1u) & 7;
    hd_w8(m, owner + FT_WORK_0, (int)rank);
    hd_w16(m, owner + FT_WORK_1, hd_r16(m, 0x0FCFA4 + rank * 2));
    fighter_extra_palette_load(m, owner, hd_r16(m, 0x0FCFB4 + rank * 2));
}
