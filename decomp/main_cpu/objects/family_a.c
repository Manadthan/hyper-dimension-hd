/* Objets de la famille 10, par numéro : communs à tous les personnages. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"
#include "sound.h"

static uint16_t scattered(hd_machine *m, uint16_t from)
{
    random_step(m);
    uint16_t seed = hd_r16(m, G_RANDOM), far = (uint16_t)((seed & 7) + 4);
    return (uint16_t)(from + (seed & 0x8000 ? ~far : far));
}

/* $0F:E1A9 — S-CPU, fragment. À la deuxième image, l'explosion en ouvre une autre à une distance de 4 à 12 points, tirée au hasard. Le
 * rang de chacune est dans l'octet bas de sa vitesse. */
static void explosion_spread(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, object + OB_IMAGE) != 1 || hd_r8(m, object + OB_TIME))
        return;
    hd_add8(m, object + OB_SPEED_X, 1);
    uint16_t slot = object_free_slot(m, object_owner(object));
    if (!slot)
        return;
    hd_w16(m, slot, hd_r16(m, object));
    hd_w16(m, slot + OB_IMAGE, 0);
    hd_w16(m, slot + OB_FLAGS, hd_r16(m, object + OB_FLAGS));
    hd_w16(m, slot + OB_X, scattered(m, hd_r16(m, object + OB_X)));
    hd_w16(m, slot + OB_Y, scattered(m, hd_r16(m, object + OB_Y)));
    hd_w8(m, slot + OB_TIME, 0);
    hd_w8(m, slot + OB_SPEED_X, hd_r8(m, object + OB_SPEED_X));
}

/* $0F:E13B — S-CPU. Numéro $00 : quatre images de quatre trames. */
void object_a_00(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_animate(m, object, 4, 4, OBJECT_ONCE);
}

/* $0F:E162 — S-CPU. Numéro $01 : sept images (durées en $0F:E191). */
void object_a_01(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_animate_by(m, object, 0x0FE191, 7, OBJECT_ONCE);
}

/* Le bit 7 de l'arrêt sur image n'arrête pas les explosions. */
static bool explosion_frozen(const hd_machine *m)
{
    int freeze = hd_r8(m, I_FREEZE);
    return freeze && !(freeze & 0x80);
}

/* $0F:E278 — S-CPU. Numéro $02 : explosion simple, sept images (durées en $0F:E2A9). */
void object_a_02(hd_machine *m, uint16_t object)
{
    if (!explosion_frozen(m))
        object_animate_by(m, object, 0x0FE2A9, 7, OBJECT_ONCE);
}

/* $0F:E198 — S-CPU. Numéro $17 : explosion qui en ouvre une seconde. */
void object_a_17(hd_machine *m, uint16_t object)
{
    if (explosion_frozen(m))
        return;
    if (!hd_r8(m, object + OB_SPEED_X))
        explosion_spread(m, object);
    object_a_02(m, object);
}

/* $0F:E234 — S-CPU. Numéro $18 : explosion qui en ouvre deux, l'une après l'autre. À sa première trame, si l'adversaire est vaincu
 * ou projeté (états $1B, $1C, $75, $77 et $7E), le combat passe à l'étape $16, sauf s'il en est à $16 ou $17. */
void object_a_18(hd_machine *m, uint16_t object)
{
    int rank = hd_r8(m, object + OB_SPEED_X);
    if (explosion_frozen(m))
        return;
    if (!(hd_r8(m, object + OB_IMAGE) | hd_r8(m, object + OB_TIME) | rank)) {
        int state = hd_r8(m, object_target(object) + FT_STATE), step = hd_r8(m, G_FIGHT_STEP);
        if ((state == 0x1B || state == 0x1C || state == 0x75 || state == 0x77 || state == 0x7E) && step != 0x16 && step != 0x17)
            hd_w8(m, G_FIGHT_STEP, 0x16);
    }
    if (rank < 2)
        explosion_spread(m, object);
    object_a_02(m, object);
}

static void fly(hd_machine *m, uint16_t object, int limit)
{
    if (!object_expires(m, object, limit))
        object_flicker_move(m, object);
}

/* $0F:E2B0 — S-CPU. Numéro $20 : file droit pendant 52 trames ; au sol, éclate à la hauteur $C8 (sorte $028A, son 8). */
void object_a_20(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (hd_r8(m, G_FLIGHT) || hd_r16(m, object + OB_Y) < 0xC8) {
        fly(m, object, 0x35);
        return;
    }
    fighter_sound(m, object_owner(object), 8);
    hd_w16(m, object, 0x028A);
    hd_w16(m, object + OB_IMAGE, 0);
    hd_w16(m, object + OB_Y, 0xC0);
    hd_w8(m, object + OB_TIME, 0);
}

/* $0F:E302 — S-CPU. Numéro $21 : file droit, sans limite de temps ; sept images, les cinq dernières en boucle (durées en
 * $0F:E329). */
void object_a_21(hd_machine *m, uint16_t object)
{
    object_animate_by(m, object, 0x0FE329, 7, 2);
    object_move(m, object);
}

/* $0F:E330 — S-CPU. Numéro $22 : à côté du propriétaire dans l'état $AC, jusqu'à la trame $AA ; toutes les 16 trames, sa marque « a
 * touché » est remise. Mêmes images que le numéro $21 (durées en $0F:E384). */
void object_a_22(hd_machine *m, uint16_t object)
{
    if (!(hd_r8(m, G_FRAME) & 0x0F))
        hd_set8(m, object, 0x40);
    if (OWNER_LEFT(m, object, 0xAC))
        return;
    if (hd_r8(m, object_owner(object) + FT_STATE_TIME) > 0xAA) {
        object_destroy(m, object);
        return;
    }
    object_place_beside(m, object);
    object_animate_by(m, object, 0x0FE384, 7, 2);
}

/* $0F:E3C5 — S-CPU. Numéro $23 : de part et d'autre du propriétaire dans l'état $AD ; quatre images, les deux dernières en boucle
 * (durées en $0F:E417). En disparaissant, éteint le rayon. */
void object_a_23(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xAD)) {
        hd_w8(m, beam_of(object_owner(object)), 0);
        return;
    }
    object_place_around(m, object);
    object_animate_by(m, object, 0x0FE417, 4, 2);
}

/* $0F:E47D — S-CPU. Numéros $03, $04, $05, $24, $25, $26 : boule d'énergie, file droit pendant 52 trames. */
void object_a_03(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        fly(m, object, 0x35);
}

/* $0F:E494 — S-CPU. Numéro $10 : tête d'un rayon qu'elle tire. */
void object_a_10(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_beam_stretch(m, object, 9);
    object_flicker_move(m, object);
}

/* $0F:E4A5 et $0F:E4B6 — S-CPU. Numéros $11, $12 : tête d'un rayon qui la suit. */
void object_a_11(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_beam_follow(m, object, 0x21);
    object_flicker_move(m, object);
}

/* $0F:E4C7 — S-CPU. Numéro $0F : file droit pendant 87 trames. */
void object_a_0f(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        fly(m, object, 0x58);
}

/* $0F:E520 — S-CPU. Numéro $06 : cinq images de trois trames. */
void object_a_06(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_animate(m, object, 3, 5, OBJECT_ONCE);
}

/* $0F:E559 — S-CPU. Numéros $0D, $0E : quatre images de six trames. */
void object_a_0d(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_animate(m, object, 6, 4, OBJECT_ONCE);
}

/* Vrai si le propriétaire a quitté l'état où il tient ce rayon : un par personnage, et un autre en vol. */
static bool beam_released(const hd_machine *m, uint16_t object)
{
    int character = hd_r8(m, object_owner(object));
    if (hd_r8(m, G_FLIGHT))
        return object_owner_left(m, object, character == 7 ? 0xD0 : 0xD3);
    return object_owner_left(m, object, character == 2 ? 0xAC : character == 4 ? 0xAE : 0xAA);
}

static void held_beam_head(hd_machine *m, uint16_t object, uint8_t largest)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_beam_stretch(m, object, largest);
    if (beam_released(m, object)) {
        object_destroy(m, object);
        return;
    }
    object_blink(m, object);
    object_move(m, object);
}

/* $0F:E580 et $0F:E591 — S-CPU. Numéros $13, $14 : tête du rayon tenu, fin. */
void object_a_13(hd_machine *m, uint16_t object)
{
    held_beam_head(m, object, 5);
}

/* $0F:E5A2 — S-CPU. Numéro $15 : tête du rayon tenu, large. */
void object_a_15(hd_machine *m, uint16_t object)
{
    held_beam_head(m, object, 9);
}

/* $0F:E613 — S-CPU. Numéro $16 : départ du rayon tenu, 24 points devant les personnages 0 et 7, 32 devant les autres ; le rayon commence
 * six points plus loin. Huit images de quatre trames, dont trois en boucle tant que le rayon est là. */
void object_a_16(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    object_palette_blink(m, object);
    if (beam_released(m, object)) {
        object_destroy(m, object);
        return;
    }
    uint16_t owner = object_owner(object);
    uint32_t beam = beam_of(owner);
    int character = hd_r8(m, owner), ahead = character == 0 || character == 7 ? 0x18 : 0x20;
    bool left = hd_r8(m, owner + FT_FACING) & 0x40;
    uint16_t x = (uint16_t)(hd_r16(m, owner + FT_X_INT) + (left ? -ahead : ahead));
    hd_w16(m, object + OB_X, x);
    hd_w16(m, beam + (left ? BM_X2 : BM_X), x + (left ? -6 : 6));

    if (!object_aged(m, object, 4))
        return;
    hd_w8(m, object + OB_TIME, 0);
    hd_add8(m, object + OB_IMAGE, 1);
    int image = hd_r8(m, object + OB_IMAGE);
    if (image >= 5 && hd_r8(m, beam) && !hd_r8(m, beam + 1))
        hd_w8(m, object + OB_IMAGE, 2);
    else if (image >= 8)
        object_destroy(m, object);
}

/* $0F:E752 — S-CPU. Numéros $19, $1A, $1B : file droit pendant 63 trames, une image toutes les quatre (table $0F:E77A). */
void object_a_19(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x40))
        return;
    hd_w8(m, object + OB_IMAGE, hd_r8(m, 0x0FE77Au + (hd_r8(m, object + OB_TIME) >> 2)));
    object_move(m, object);
}

/* $0F:E78A — S-CPU. Numéro $1C : trois images de huit trames. */
void object_a_1c(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_animate(m, object, 8, 3, OBJECT_ONCE);
}

/* $0F:E7B1 — S-CPU. Numéro $1D : 16 trames, une seule image. */
void object_a_1d(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        object_expires(m, object, 0x11);
}

/* $0F:E7C9 — S-CPU. Numéro $1E : descend pendant 15 trames (hauteurs en $0F:E837, un mot par trame), change d'image à la
 * trame $40 et, à la trame $60, disparaît en mettant les deux combattants dans l'état $FA. */
void object_a_1e(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    hd_add8(m, object + OB_TIME, 1);
    uint32_t time = hd_r8(m, object + OB_TIME);
    if (time == 0x60) {
        object_destroy(m, object);
        fighter_enter_duel_end(m, PLAYER_1);
        fighter_enter_duel_end(m, PLAYER_2);
    } else if (time == 0x40) {
        sound_effect_queue(m, 0x3A);
        hd_add8(m, object + OB_IMAGE, 1);
    } else if (time < 0x10) {
        if (time == 1)
            sound_effect_queue(m, 0x4D);
        hd_w8(m, object + OB_Y, hd_r8(m, 0x0FE837 + time * 2));
    }
}

/* $0F:E857 — S-CPU. Numéro $1F : 79 trames, son 9 à la première. Créé avec une image autre que la première, il change d'image et
 * rejoue ce son à la trame $18. */
void object_a_1f(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    int time = hd_r8(m, object + OB_TIME);
    bool second = time == 0x18 && hd_r8(m, object + OB_IMAGE);
    if (second)
        hd_add8(m, object + OB_IMAGE, 1);
    if (second || time == 1)
        sound_effect_queue(m, 9);
}
