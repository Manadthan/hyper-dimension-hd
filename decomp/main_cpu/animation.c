#include "animation.h"
#include "fighter.h"
#include "game.h"
#include "objects.h"
#include "sound.h"
#include "states.h"

static int mirrored(const hd_machine *m, uint32_t at, int flip)
{
    return flip ? -hd_r16(m, at) : hd_r16(m, at);
}

/* Commande $B0 : un objet décrit par 14 octets, dans une place libre du combattant. */
static void animation_object(hd_machine *m, uint16_t fighter, uint32_t from)
{
    uint16_t object = object_free_slot(m, fighter);
    if (!object)
        return;
    hd_add16(m, fighter + FT_OBJECTS_DONE, 1);
    bool second = fighter != PLAYER_1;
    int flip = hd_r16(m, fighter + FT_FACING) & 0x40, image = hd_r16(m, from + 2), flags = hd_r16(m, from + 4);
    if (image & 0x8000)
        image = (image & 0x7FFF) + (second ? 0x1000 : 0);          /* tuiles du combattant */
    if (flags & 0x80)
        flags = (flags & 0x7F) | (second ? 2 : 0);                 /* palette du combattant */
    hd_w16(m, object, hd_r16(m, from));
    hd_w16(m, object + OB_IMAGE + 0u, image);
    hd_w16(m, object + OB_FLAGS + 0u, flags | flip);
    hd_w16(m, object + OB_X + 0u, mirrored(m, from + 5, flip) + hd_r16(m, fighter + FT_X_INT));
    hd_w16(m, object + OB_Y + 0u, hd_r16(m, from + 7) + hd_r16(m, fighter + FT_Y_INT));
    hd_w16(m, object + OB_TIME + 0u, hd_r16(m, from + 9));
    hd_w16(m, object + OB_SPEED_X + 0u, mirrored(m, from + 10, flip));
    hd_w16(m, object + OB_SPEED_Y + 0u, hd_r16(m, from + 12));
}

/* Commande $B1 : un rayon, décrit par 7 octets. */
static void animation_beam(hd_machine *m, uint16_t fighter, uint32_t from)
{
    uint32_t beam = fighter == PLAYER_1 ? I_BEAM_1 : I_BEAM_2;
    int x = mirrored(m, from + 1, hd_r16(m, fighter + FT_FACING) & 0x40) + hd_r16(m, fighter + FT_X_INT);
    int y = hd_r16(m, from + 3) + hd_r16(m, fighter + FT_Y_INT);
    hd_add16(m, fighter + FT_BEAMS_DONE, 1);
    hd_w16(m, beam, hd_r8(m, from));
    hd_w16(m, beam + 2, x);
    hd_w16(m, beam + 6, x);
    hd_w16(m, beam + 4, y);
    hd_w16(m, beam + 8, y);
    hd_w16(m, beam + 10, hd_r8(m, from + 5));
    hd_w16(m, beam + 12, hd_r8(m, from + 6) << 4);
}

static void next_image(hd_machine *m, uint16_t fighter)
{
    hd_add16(m, fighter + FT_PHASE + 0u, 1);
    hd_add16(m, fighter + FT_PHASE + 1u, 1);
}

/* $01:85FD — S-CPU. Relit depuis le début le programme d'animation de l'état et choisit l'image du moment. Une image tient
 * 3 octets, durée puis numéro ; les commandes, à partir de $80, changent les attributs ou lancent une fois objets et sons.
 * L'état $30 n'a pas d'animation. Rend la position où la lecture s'arrête : l'original la laisse dans Y, et un état au moins
 * ($20:E56F) s'en sert ensuite sans avoir fixé Y. */
uint16_t animation_step(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE) == 0x30)
        return 0;
    int now = hd_r16(m, fighter + FT_STATE_TIME);
    if (!now)
        hd_w8(m, fighter + FT_DRAW_FLIP, 0);
    hd_w16(m, fighter + FT_PHASE, 0);
    uint32_t table = hd_r24(m, 0x0188DE + hd_r8(m, fighter + FT_ANIMATION_SET) * 3u), bank = table & 0xFF0000;
    uint32_t script = bank | hd_r16(m, table + hd_r8(m, fighter + FT_STATE) * 2u);
    uint16_t elapsed = 0, thrown = 0;
    for (uint32_t at = script;;) {
        int op = hd_r8(m, at);
        if (op == 0x00) {
            hd_w16(m, fighter + FT_STATE_TIME, 0);
            return (uint16_t)(at - script);
        }
        if (op >= 0xF0) {                          /* image tenue jusqu'à ce que +$4B dépasse ce numéro */
            hd_w8(m, fighter + FT_FRAME_TIME, op);
            if (op >= hd_r8(m, fighter + FT_FRAME_TIME + 1u)) {
                hd_w16(m, fighter + FT_IMAGE, hd_r16(m, at + 1));
                return (uint16_t)(at - script + 1);
            }
            hd_w8(m, fighter + FT_FRAME_TIME, 0);
            next_image(m, fighter);
            at += 3;
            continue;
        }
        switch (op) {
        case 0x80: {                               /* prise : suite d'images de l'adversaire, selon son personnage */
            uint16_t other = (uint16_t)(at - script + 1 + hd_r16(m, fighter_opponent(fighter)) * 2);
            thrown = hd_r16(m, script + other);
            at += 0x15;
            continue;
        }
        case 0x90:
            return (uint16_t)(at - script);
        case 0xA0:
            if (hd_r8(m, at + 1) == hd_r8(m, fighter + FT_SOUNDS_DONE)) {
                hd_add16(m, fighter + FT_SOUNDS_DONE, 1);
                fighter_sound(m, fighter, hd_r8(m, at + 2));
            }
            at += 3;
            continue;
        case 0xA1:
            if (hd_r8(m, at + 1) == hd_r8(m, fighter + FT_VOICES_DONE)) {
                hd_add16(m, fighter + FT_VOICES_DONE, 1);
                voice_play(m, fighter, hd_r8(m, at + 2));
            }
            at += 3;
            continue;
        case 0xB0:
            if (hd_r8(m, at + 1) == hd_r8(m, fighter + FT_OBJECTS_DONE))
                animation_object(m, fighter, at + 2);
            at += 16;
            continue;
        case 0xB1:
            if (hd_r8(m, at + 1) == hd_r8(m, fighter + FT_BEAMS_DONE))
                animation_beam(m, fighter, at + 2);
            at += 9;
            continue;
        case 0xC0:
            hd_w8(m, fighter + FT_CONTACTS, hd_r8(m, at + 1));
            at += 2;
            continue;
        case 0xD0:
            hd_w16(m, fighter + FT_DRAW_X, mirrored(m, at + 1, hd_r16(m, fighter + FT_FACING) & 0x40));
            hd_w16(m, fighter + FT_DRAW_Y, hd_r16(m, at + 3));
            at += 5;
            continue;
        case 0xE0:
            hd_w8(m, fighter + FT_DRAW_FLIP, hd_r8(m, at + 1));
            at += 2;
            continue;
        default:
            break;
        }
        elapsed = (uint16_t)(elapsed + op + (op >= 0x80));     /* la retenue de la dernière comparaison s'ajoute */
        uint16_t last = (uint16_t)(elapsed - 1);
        if (last < now) {
            next_image(m, fighter);
            at += 3;
            continue;
        }
        bool over = false;
        if (last == now) {
            hd_add16(m, fighter + FT_PHASE + 1u, 1);
            over = !hd_r8(m, at + 3);              /* dernière image : l'animation recommencera */
        }
        hd_w16(m, fighter + FT_STATE_TIME, over ? 0 : now + 1);
        int image = hd_r16(m, at + 1);
        uint16_t place = (uint16_t)(at - script + 1);
        if (image == 0xEEEE)
            return place;
        hd_w16(m, fighter + FT_IMAGE, image);
        if (!thrown)
            return place;
        uint16_t other = fighter_opponent(fighter);
        hd_w16(m, other + FT_IMAGE, hd_r16(m, (bank | thrown) + (uint16_t)(place - 0x15)));
        return other;
    }
}

/* $01:8597 — S-CPU. Une trame d'un combattant : animation, puis comportement de son état. */
void fighter_animate(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_FLAGS_26) & 4) {
        hd_clear8(m, fighter + FT_FLAGS_26, 4);
        hd_w16(m, fighter + FT_DRAW_X, 0);
        hd_w16(m, fighter + FT_DRAW_Y, 0);
        hd_w8(m, fighter + FT_DRAW_FLIP, 0);
        hd_w8(m, fighter + FT_CONTACTS, 0);
    }
    if (!(hd_r8(m, I_SOUND) & 0x80)) {
        sound_effect_queue(m, hd_r8(m, I_SOUND));
        hd_set8(m, I_SOUND, 0x80);
    }
    if (hd_r8(m, fighter + FT_FLAGS_27) & 2) {
        hd_clear8(m, fighter + FT_FLAGS_27, 2);
        hd_w8(m, fighter + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
    }
    /* Pendant un changement de décor, un seul des deux bouge. */
    int step = hd_r8(m, G_FIGHT_STEP) & 0x3F;
    if (((step >= 5 && step < 8) || (step >= 12 && step < 15)) && (fighter & 0x100) != hd_r16(m, 0x0500))
        return;
    uint16_t place = animation_step(m, fighter);
    fighter_run_state(m, fighter, place);
    fighter_counter_check(m, fighter);
}
