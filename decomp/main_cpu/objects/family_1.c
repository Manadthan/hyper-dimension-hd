/* Objets de la famille 1, par numéro : ceux du personnage 1. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"
#include "sound.h"
#include "techniques.h"

/* Palettes 1 à 5 de la table $0F:BAAC, l'une après l'autre. */
static void cycle_colors(hd_machine *m, uint16_t object)
{
    object_palette_cycle(m, object, 0x0FBAAC);
}

/* $0F:B9BC — S-CPU. Numéro $02 : 65 trames d'animation (table $0F:BA07) pendant les états $A9 et $D3. Toutes les 32 trames, sa
 * marque « a touché » est remise. */
void object_1_02(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xA9, 0xD3))
        return;
    if (!(hd_r8(m, G_FRAME) & 0x1F))
        hd_set8(m, object, 0x40);
    if (!hd_r8(m, I_FREEZE))
        object_play_once(m, object, 0x0FBA07, 0x42);
}

/* $0F:BA49 — S-CPU. Numéro $03 : lueur de trois trames, dans les états $AD, $D6 et $D7. */
void object_1_03(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xAD, 0xD6, 0xD7) || hd_r8(m, I_FREEZE) || object_expires(m, object, 4))
        return;
    hd_w8(m, object + OB_IMAGE, 0);
    cycle_colors(m, object);
}

/* $0F:BAB6 — S-CPU. Numéros $04, $05 : file droit, sans limite de temps (table $0F:BAE5). */
void object_1_04(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_play_loop(m, object, 0x0FBAE5, 0x0A);
    cycle_colors(m, object);
    object_move(m, object);
}

static void fly(hd_machine *m, uint16_t object)
{
    object_play_loop(m, object, 0x0FBB49, 4);
    cycle_colors(m, object);
    object_move(m, object);
}

/* $0F:BAEF — S-CPU. Numéro $06 : file droit ; au sol, éclate à la hauteur $B8 (sorte $028A). */
void object_1_06(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (!hd_r8(m, G_FLIGHT) && hd_r8(m, object + OB_Y) >= 0xB8)
        object_become(m, object, 0x028A);
    else
        fly(m, object);
}

/* $0F:BB4D — S-CPU. Numéro $07 : autour de la poitrine du propriétaire dans les états $AB et $D2, 26 trames (table $0F:BBD6), avec
 * le son $19 toutes les trois trames. */
void object_1_07(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xAB, 0xD2) || hd_r8(m, I_FREEZE) || object_expires(m, object, 0x1B))
        return;
    int time = hd_r8(m, object + OB_TIME);
    if (time == 1)
        object_palette_smoke(m, object);
    if (time <= 0x19 && time % 3 == 1)
        fighter_sound(m, object_owner(object), 0x19);
    object_on_owner(m, object, 0, -0x28);
    object_image_by_time(m, object, 0x0FBBD6);
}

static void smoke(hd_machine *m, uint16_t object, uint32_t images, int count)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, count))
        return;
    if (hd_r8(m, object + OB_TIME) == 1)
        object_palette_smoke(m, object);
    object_image_by_time(m, object, images);
}

/* $0F:BBF1 — S-CPU. Numéro $08 : 16 trames immobiles dans les états $9E et $CC. */
void object_1_08(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0x9E, 0xCC))
        smoke(m, object, 0x0FBC3A, 0x11);
}

/* $0F:BC4C — S-CPU. Numéro $09 : 21 trames immobiles dans les états $A8 et $CE. */
void object_1_09(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0xA8, 0xCE))
        smoke(m, object, 0x0FBC95, 0x16);
}

/* $0F:BCAB — S-CPU. Numéro $0A : départ du rayon, aux mains du propriétaire dans les états $AC, $B5, $B6 et $D5. L'octet du temps
 * compte les trames dans ses quatre bits hauts et l'étape dans les autres : deux images d'ouverture, trois en boucle tant que la
 * tête du rayon existe, puis deux de fermeture. */
void object_1_0a(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    bool left = hd_r8(m, owner + FT_FACING) & 0x40;
    object_on_owner(m, object, 0x12, -0x2E);
    hd_w16(m, beam_of(owner) + (left ? BM_X2 : BM_X), hd_r16(m, owner + FT_X_INT) + (left ? -0x1A : 0x1A));
    if (OWNER_LEFT(m, object, 0xAC, 0xD5, 0xB5, 0xB6))
        return;
    object_palette_blink(m, object);

    int time = hd_r8(m, object + OB_TIME), step = time & 0x0F, image = (hd_r8(m, object + OB_IMAGE) + 1) & 0xFF;
    if (step < 5 && !object_head_present(m, object)) {
        if (step < 2) {
            object_destroy(m, object);
        } else {
            hd_w8(m, object + OB_IMAGE, 5);
            hd_w8(m, object + OB_TIME, 5);
        }
        return;
    }
    if (((time + 0x10) & 0xFF) < 0x40) {
        hd_w8(m, object + OB_TIME, time + 0x10);
    } else if (step >= 5 && image >= 7) {
        object_destroy(m, object);
    } else if (step >= 2 && step < 5 && image >= 5) {
        hd_w8(m, object + OB_IMAGE, 2);
        hd_w8(m, object + OB_TIME, 2);
    } else {
        hd_w8(m, object + OB_IMAGE, image);
        hd_w8(m, object + OB_TIME, step + 1);
    }
}

/* Tête du rayon : tire son bord avec elle, et disparaît quand le propriétaire quitte les états $AC et $B5, ou $D5 et $B6 en vol. */
static void beam_head(hd_machine *m, uint16_t object)
{
    object_palette_blink(m, object);
    bool flight = hd_r8(m, G_FLIGHT);
    if (object_owner_left(m, object, flight ? 0xD5 : 0xAC) && object_owner_left(m, object, flight ? 0xB6 : 0xB5))
        object_destroy(m, object);
    else
        object_move(m, object);
}

/* $0F:BDE5 — S-CPU. Numéro $0B : tête du rayon le plus fin. */
void object_1_0b(hd_machine *m, uint16_t object)
{
    object_beam_stretch(m, object, 8);
    object_image_from_frame(m, object);
    beam_head(m, object);
}

/* $0F:BDFD — S-CPU. Numéro $0C : tête du rayon le plus large. */
void object_1_0c(hd_machine *m, uint16_t object)
{
    object_beam_stretch(m, object, 0x0C);
    object_cycle_image(m, object, 5);
    beam_head(m, object);
}

/* $0F:BE1D — S-CPU. Numéro $0D : une troisième. */
void object_1_0d(hd_machine *m, uint16_t object)
{
    object_beam_stretch(m, object, 7);
    object_cycle_image(m, object, 6);
    beam_head(m, object);
}

/* $0F:BE95 — S-CPU. Numéros $0E, $0F : comme le numéro $06, mais éclate à la hauteur $B8 en vol aussi. */
void object_1_0e(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (hd_r8(m, object + OB_Y) >= 0xB8)
        object_become(m, object, 0x028A);
    else
        fly(m, object);
}
