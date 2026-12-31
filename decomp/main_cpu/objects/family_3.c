/* Objets de la famille 3, par numéro : ceux du personnage 3. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"
#include "reactions.h"
#include "techniques.h"

/* $0F:C05C — S-CPU. Numéro $01, comme celui des familles 6 à 8 : file droit pendant 63 trames, une image toutes les 16. */
void object_3_01(hd_machine *m, uint16_t object)
{
    object_drift(m, object);
}

/* Posé sur le propriétaire : 21 images de quatre trames, sans fin. */
static void loop_slowly(hd_machine *m, uint16_t object, uint32_t images)
{
    if (!(hd_r8(m, G_FRAME) & 3) && object_aged(m, object, 0x15))
        hd_w8(m, object + OB_TIME, 0);
    object_image_by_time(m, object, images);
}

/* $0F:C080 — S-CPU. Numéro $02 : pendant les états $0C, $3C et $71 (table $0F:C0CE). */
void object_3_02(hd_machine *m, uint16_t object)
{
    object_on_owner(m, object, 0, 0);
    if (!OWNER_LEFT(m, object, 0x0C, 0x3C, 0x71))
        loop_slowly(m, object, 0x0FC0CE);
}

/* $0F:C0E3 — S-CPU. Numéro $0B : pendant l'état $3F (table $0F:C129). */
void object_3_0b(hd_machine *m, uint16_t object)
{
    object_on_owner_screen(m, object);
    if (!OWNER_LEFT(m, object, 0x3F))
        loop_slowly(m, object, 0x0FC129);
}

static void land_at_bc(hd_machine *m, uint16_t object)
{
    hd_w16(m, object + OB_Y - 1u, 0xBC00);
    hd_w16(m, object + OB_SPEED_Y, 0);
}

/* Renvoie l'octet haut d'une vitesse : le signe change, pas la fraction. */
static void bounce(hd_machine *m, uint16_t object, uint32_t speed)
{
    hd_w8(m, object + speed + 1, -hd_r8(m, object + speed + 1));
    object_sound(m, object);
}

/* $0F:C13E — S-CPU. Numéros $04, $05 : boule liée au rayon de l'autre combattant. Selon son étape :
 * 0, ce rayon grossit jusqu'à $30, et ce combattant avance d'une étape ; 1, le rayon maigrit et s'éteint ;
 * 2 et 3, la boule tombe, rebondit une fois et s'immobilise ; 4, elle attend qu'on lui donne une vitesse ; 5, elle retombe ;
 * 6, rien ; 7, elle file en rebondissant sur les quatre bords de l'image. */
void object_3_04(hd_machine *m, uint16_t object)
{
    uint32_t beam = beam_of(object_target(object));
    switch (hd_r8(m, object + OB_TIME)) {
    case 0: {
        int size = (hd_r8(m, beam + BM_SIZE) + 1) & 0xFF;
        hd_w8(m, beam + 1, 0);
        if (size < 0x30) {
            hd_w8(m, beam + BM_SIZE, size);
            break;
        }
        fighter_advance(m, object_target(object));
        hd_add8(m, object + OB_TIME, 1);
        hd_add8(m, object + OB_IMAGE, 1);
        break;
    }
    case 1: {
        int size = (hd_r8(m, beam + BM_SIZE) - 1) & 0xFF;
        if (size >= 8) {
            hd_w8(m, beam + BM_SIZE, size);
            break;
        }
        hd_w8(m, beam, 0);
        hd_add8(m, object + OB_TIME, 1);
        break;
    }
    case 2:
        object_fall(m, object);
        if (hd_r8(m, object + OB_Y) >= 0xBC) {
            hd_w16(m, object + OB_SPEED_Y, -0x400);
            hd_add8(m, object + OB_TIME, 1);
        }
        break;
    case 3:
        object_fall(m, object);
        if (hd_r8(m, object + OB_Y) < 0xBA)
            hd_w8(m, object + OB_IMAGE, 1);
        if (hd_r8(m, object + OB_Y) >= 0xBC) {
            land_at_bc(m, object);
            hd_add16(m, object + OB_TIME, 1);
        }
        break;
    case 4:
        if (hd_r16(m, object + OB_SPEED_Y))
            hd_add8(m, object + OB_TIME, 1);
        break;
    case 5:
        object_fall(m, object);
        if (hd_r8(m, object + OB_Y) >= 0xBC)
            land_at_bc(m, object);
        break;
    case 7: {
        uint16_t x = hd_r16(m, object + OB_X), camera_x = hd_r16(m, G_CAMERA_X_INT), camera_y = hd_r16(m, G_CAMERA_Y_INT);
        if (!(hd_r8(m, object + OB_SPEED_X + 1u) & 0x80)) {
            if ((uint16_t)(camera_x + 0x100 - x) < 0x14) {
                hd_w16(m, object + OB_X, camera_x + 0x101);
                bounce(m, object, OB_SPEED_X);
            }
        } else if ((uint16_t)(x - camera_x) < 0x12) {
            hd_w16(m, object + OB_X, camera_x - 3);
            bounce(m, object, OB_SPEED_X);
        }
        if ((uint16_t)(camera_y + 0x3C) > (uint16_t)(hd_r16(m, object + OB_Y) + camera_y)) {
            hd_w16(m, object + OB_Y, 0x2C);
            bounce(m, object, OB_SPEED_Y);
        }
        if ((uint16_t)(hd_r16(m, object + OB_Y) + camera_y) > 0xAC) {
            hd_w16(m, object + OB_Y, 0xBC);
            bounce(m, object, OB_SPEED_Y);
        }
        object_move(m, object);
        break;
    }
    }
}

/* $0F:C2FC — S-CPU. Numéro $03 : file droit pendant 84 trames dans l'état $AE, six images de quatre trames puis la dernière. */
void object_3_03(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xAE) || object_expires(m, object, 0x55))
        return;
    int image = (hd_r8(m, object + OB_IMAGE) + 1) & 0xFF;
    if (!(hd_r8(m, object + OB_TIME) & 3) && image < 6)
        hd_w8(m, object + OB_IMAGE, image);
    object_move(m, object);
}

/* $0F:C328 — S-CPU. Numéro $06 : se forme sur place pendant quatre images, monte pendant quatre, part en biais, puis file vers
 * l'adversaire en corrigeant sa hauteur. 95 trames en tout. */
void object_3_06(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x60))
        return;
    int image = (hd_r8(m, object + OB_IMAGE) + 1) & 0xFF;
    if (!(hd_r8(m, object + OB_TIME) & 3) && image < 10)
        hd_w8(m, object + OB_IMAGE, image);
    image = hd_r8(m, object + OB_IMAGE);
    if (image < 4) {
        hd_w16(m, object + OB_SPEED_X, 0);
        hd_w16(m, object + OB_SPEED_Y, 0);
    } else if (image < 9) {
        if (image == 8)
            object_speed_ahead(m, object, 0x200);
        hd_w16(m, object + OB_SPEED_Y, -0x200);
    } else {
        object_speed_ahead(m, object, 0x300);
        object_rise_to_target(m, object);
    }
    object_move(m, object);
}

/* $0F:C3C9 — S-CPU. Numéro $07 : tête de rayon, 47 trames. À la fin, l'original écrit toujours dans le rayon du joueur 2. */
void object_3_07(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (object_expires(m, object, 0x30)) {
        hd_w8(m, I_BEAM_2 + BM_SIZE, 1);
        return;
    }
    object_beam_stretch(m, object, 2);
    object_move(m, object);
}

static void fly(hd_machine *m, uint16_t object, int limit)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, limit))
        return;
    object_blink(m, object);
    object_move(m, object);
}

/* $0F:C3ED — S-CPU. Numéros $08, $09 : file droit pendant 63 trames. */
void object_3_08(hd_machine *m, uint16_t object)
{
    fly(m, object, 0x40);
}

/* $0F:C40F — S-CPU. Numéro $0A : file droit pendant 84 trames. */
void object_3_0a(hd_machine *m, uint16_t object)
{
    fly(m, object, 0x55);
}

/* $0F:C431 — S-CPU. Numéros $0C, $0D : avance pendant 18 trames, puis reste là jusqu'à la quarantième. */
void object_3_0c(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x29))
        return;
    if (hd_r8(m, object + OB_TIME) < 0x13)
        object_move(m, object);
}

/* $0F:C454 — S-CPU. Numéro $0E : l'ombre de la boule (sorte $0403), au-dessous d'elle ; trois tailles selon la hauteur. */
void object_3_0e(hd_machine *m, uint16_t object)
{
    uint16_t ball = object_of_kind(m, object_owner(object), 0x0403);
    if (!ball) {
        object_destroy(m, object);
        return;
    }
    uint16_t y = hd_r16(m, ball + OB_Y);
    hd_w16(m, object + OB_X, hd_r16(m, ball + OB_X));
    hd_w8(m, object + OB_IMAGE, y < 0x98 ? 0 : y < 0xB0 ? 1 : 2);
}
