#include "techniques.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "objects.h"
#include "reactions.h"
#include "sound.h"

/* --- Combattant */

/* Fragment répété dans l'original : vitesse horizontale vers l'avant, ou à reculons si elle est négative. */
void fighter_forward(hd_machine *m, uint16_t fighter, int speed)
{
    hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) & 0x40 ? -speed : speed);
}

/* $10:C0CA, et $10:C0DF pour l'adversaire — S-CPU. Fin du changement de palette causé par un coup : la palette revient. */
void fighter_hit_palette_end(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, fighter + FT_FLAGS_26) & 0x80))
        return;
    hd_clear8(m, fighter + FT_FLAGS_26, 0x80);
    fighter_palette_load(m, fighter, hd_r16(m, fighter + FT_PALETTE));
}

/* $10:C0FD — S-CPU. Efface le coup reçu, et marque les corps comme séparés pour les collisions. */
void fighter_ignore_hit(hd_machine *m, uint16_t fighter)
{
    hd_clear8(m, fighter + FT_FLAGS_25, 8);
    hd_set8(m, fighter + FT_CONTACTS, 0x40);
}

/* $10:C0BE — S-CPU. Palette de technique $29. */
void fighter_technique_palette(hd_machine *m, uint16_t fighter) { fighter_extra_palette_load(m, fighter, 0x29); }

/* $20:A386 — S-CPU. Tuiles de technique $4F, dans la zone de la VRAM réservée au combattant. */
void fighter_technique_graphics(hd_machine *m, uint16_t fighter)
{
    fighter_extra_graphics_load(m, fighter, 0x4F, fighter == PLAYER_1 ? 0x6C00 : 0x7C00);
}

/* $01:89DE — S-CPU. Remplace la palette du corps. */
void fighter_body_palette_load(hd_machine *m, uint16_t fighter, uint16_t number)
{
    palette_load(m, number, fighter == PLAYER_1 ? 0x180 : 0x1A0);
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $0F:B16D — S-CPU. Compte les attaques d'un même saut. */
void fighter_jump_attack_count(hd_machine *m, uint16_t fighter) { hd_add8(m, fighter + FT_JUMP_ATTACKS, 1); }

/* $0F:F542 et ses copies $10:B67E, $10:C534, $10:D95A, $20:8400, $20:9780, $20:A56C, $20:C1B2 — S-CPU. Se tourne vers
 * l'adversaire et prend la vitesse qui mène à 8 pixels devant lui en 32 trames, en pixels entiers par trame. */
void fighter_leap_to_opponent(hd_machine *m, uint16_t fighter)
{
    fighter_turn_if_behind(m, fighter);
    int gap = hd_r8(m, fighter + FT_FACING) & 0x40 ? 8 : -8;
    int16_t distance = (int16_t)(hd_r16(m, fighter_opponent(fighter) + FT_X_INT) + gap - hd_r16(m, fighter + FT_X_INT));
    int speed = distance < 0 ? -(-distance >> 5) : distance >> 5;
    hd_w16(m, fighter + FT_SPEED_X, speed << 8);
}

/* --- Prises */

/* Place de l'adversaire tenu, à l'étape où en est le combattant. */
static void place_opponent(hd_machine *m, uint16_t fighter, uint32_t places)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t place = ((places & 0xFF0000) | hd_r16(m, places + hd_r8(m, other) * 2u)) + hd_r8(m, fighter + FT_PHASE) * 4u;
    int ahead = hd_r16(m, place);
    if (hd_r8(m, fighter + FT_FACING) & 0x40)
        ahead = -ahead;
    hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + ahead);
    hd_w16(m, other + FT_Y_INT, hd_r16(m, fighter + FT_Y_INT) + hd_r16(m, place + 2));
}

/* $0D:DE9A — S-CPU. Place l'adversaire porté (état $30). Table par personnage de l'adversaire, puis deux mots par étape. */
void fighter_hold_opponent(hd_machine *m, uint16_t fighter, uint32_t places)
{
    if (hd_r8(m, fighter_opponent(fighter) + FT_STATE) == 0x30)
        place_opponent(m, fighter, places);
}

/* $0F:B3DA — S-CPU. La même chose sans regarder l'état de l'adversaire. */
void fighter_carry_opponent(hd_machine *m, uint16_t fighter, uint32_t places) { place_opponent(m, fighter, places); }

/* $20:8C5F et ses copies $20:AA53, $20:CADA, $20:E77F — S-CPU. Image de l'adversaire tenu, selon l'étape du combattant. */
void fighter_pose_opponent(hd_machine *m, uint16_t fighter, uint32_t images)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t list = (images & 0xFF0000) | hd_r16(m, images + hd_r8(m, other) * 2u);
    hd_w16(m, other + FT_IMAGE, hd_r16(m, list + hd_r8(m, fighter + FT_PHASE) * 2u));
}

/* $20:A6F2 — S-CPU. Première image de la liste, à toutes les étapes. L'original veut d'abord vérifier que l'adversaire est tenu, mais
 * ces instructions écrites pour un accumulateur de 8 bits s'exécutent en 16 bits et se lisent autrement : `and #$FF`, `cmp #$30`
 * deviennent `and #$C9FF`, `bmi`. Le saut n'a lieu que si l'octet +$41, toujours nul en jeu, a son bit 7. */
void fighter_pose_opponent_first(hd_machine *m, uint16_t fighter, uint32_t images)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t list = (images & 0xFF0000) | hd_r16(m, images + hd_r8(m, other) * 2u);
    hd_w16(m, other + FT_IMAGE, hd_r16(m, list));
}

/* --- Projectiles */

/* $0D:EBE0 et ses copies $10:BA00, $20:C123, $20:E03C — S-CPU. Premier projectile d'une sorte, ou 0. */
uint16_t object_of_kind(const hd_machine *m, uint16_t fighter, uint16_t kind)
{
    uint16_t at = object_of_kind_or_end(m, fighter, kind);
    return at < OBJECTS_END ? at : 0;
}

/* $0F:F7F2 (sortes $0F08 à $1108) et $0F:F884 ($1208 et $1308) — S-CPU. Sortes de même famille et de numéros voisins. */
uint16_t object_of_kinds(const hd_machine *m, uint16_t fighter, uint16_t first, uint16_t last)
{
    for (uint16_t at = OBJECTS + ((fighter & 0x200) >> 5); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        uint16_t kind = object_kind(m, at);
        if ((kind & 0xFF) == (first & 0xFF) && kind >= first && kind <= last)
            return at;
    }
    return 0;
}

/* $20:D1AC ($0204) et $20:D1D7 ($0404) — S-CPU. À défaut de projectile, l'original rend l'adresse qui suit la dernière place :
 * ses appelants y écrivent sans vérifier. */
uint16_t object_of_kind_or_end(const hd_machine *m, uint16_t fighter, uint16_t kind)
{
    uint16_t at = (uint16_t)(OBJECTS + ((fighter & 0x200) >> 5));
    while (at < OBJECTS_END && object_kind(m, at) != kind)
        at += 2 * OBJECT_SIZE;
    return at;
}

/* $10:BEB8 — S-CPU. Objets $08 et $09 de la famille 6, sans tenir compte de la moitié haute du numéro. Quatre places
 * consécutives sont lues, donc aussi celles de l'adversaire. */
uint16_t object_shield(const hd_machine *m, uint16_t fighter)
{
    uint16_t at = fighter == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE;
    for (unsigned i = 0; i < 4; i++, at += OBJECT_SIZE) {
        uint16_t kind = hd_r16(m, at) & 0x0F0F;
        if (kind == 0x0806 || kind == 0x0906)
            return at;
    }
    return 0;
}

/* --- Rayons */

/* $0D:EC38 — S-CPU. Origine du rayon, `ahead` pixels devant le combattant. */
void beam_place(hd_machine *m, uint16_t fighter, uint16_t ahead)
{
    int offset = hd_r8(m, fighter + FT_FACING) & 0x40 ? -ahead : ahead;
    hd_w16(m, beam_of(fighter) + BM_X, hd_r16(m, fighter + FT_X_INT) + offset);
}

/* $10:CD44 — S-CPU. Colonne centrée `ahead` pixels devant, large de deux fois +$F2, montant du sol. */
void beam_widen(hd_machine *m, uint16_t fighter, uint16_t ahead)
{
    uint32_t beam = beam_of(fighter);
    int middle = hd_r16(m, fighter + FT_X_INT) + (hd_r8(m, fighter + FT_FACING) & 0x40 ? -ahead : ahead);
    hd_w16(m, beam + BM_X, middle - hd_r16(m, fighter + FT_WORK_2));
    hd_w16(m, beam + BM_X2, middle + hd_r16(m, fighter + FT_WORK_2));
    hd_w16(m, beam + BM_Y, 0xC8 - hd_r16(m, beam + BM_SIZE));
}

/* $10:CD7C — S-CPU. La colonne s'élargit et monte ; vrai une fois à sa hauteur. */
bool beam_grow(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    if (hd_r16(m, fighter + FT_WORK_2) < 0x10)
        hd_add16(m, fighter + FT_WORK_2, 1);
    uint16_t height = (uint16_t)(hd_r16(m, beam + BM_SIZE) + 8);
    if (height >= 0x80)
        return true;
    hd_w16(m, beam + BM_SIZE, height);
    return false;
}

/* $10:CD9E — S-CPU. La colonne redescend ; vrai quand il n'en reste rien. */
bool beam_shrink(hd_machine *m, uint16_t fighter)
{
    uint32_t beam = beam_of(fighter);
    int16_t height = (int16_t)(hd_r16(m, beam + BM_SIZE) - 8);
    if (height <= 0)
        return true;
    hd_w16(m, beam + BM_SIZE, height);
    return false;
}

/* $10:CDB5 — S-CPU. La colonne s'amincit ; vrai au dernier pixel. */
bool beam_narrow(hd_machine *m, uint16_t fighter)
{
    uint16_t width = (uint16_t)(hd_r16(m, fighter + FT_WORK_2) - 1);
    if (!width)
        return true;
    hd_w16(m, fighter + FT_WORK_2, width);
    return false;
}

/* $0F:F1BC — S-CPU. Bande au bas de l'image, de toute sa largeur. Les deux combattants emploient le rayon du joueur 1. */
void screen_beam_start(hd_machine *m, uint16_t fighter)
{
    (void)fighter;
    uint16_t left = hd_r16(m, G_CAMERA_X_INT);
    hd_w16(m, I_BEAM_1, 4);
    hd_w16(m, I_BEAM_1 + BM_X, left);
    hd_w16(m, I_BEAM_1 + BM_X2, left + 0xFF);
    hd_w16(m, I_BEAM_1 + BM_Y, 0xC6);
    hd_w16(m, I_BEAM_1 + BM_Y2, 0xC6);
    hd_w16(m, I_BEAM_1 + BM_SIZE, 2);
}

/* $0F:F1F3 — S-CPU. La bande s'étend jusqu'au bord de l'image, puis monte ; vrai une fois à sa hauteur. */
bool screen_beam_grow(hd_machine *m, uint16_t fighter)
{
    (void)fighter;
    uint16_t left = hd_r16(m, I_BEAM_1 + BM_X);
    if (!(left & 0x8000) && left >= hd_r16(m, G_CAMERA_X_INT)) {
        hd_add16(m, I_BEAM_1 + BM_X, -4);
        hd_add16(m, I_BEAM_1 + BM_X2, 4);
        return false;
    }
    if (hd_r16(m, I_BEAM_1 + BM_SIZE) >= 0xC0)
        return true;
    hd_add16(m, I_BEAM_1 + BM_SIZE, 0x10);
    return false;
}

/* $0F:F241 — S-CPU. Une étincelle au hasard dans l'image toutes les 4 trames, dans n'importe quelle place, et un grondement
 * toutes les 64. */
void screen_sparks(hd_machine *m, uint16_t fighter)
{
    uint8_t frame = hd_r8(m, G_FRAME);
    uint16_t object = OBJECTS;
    while (object < OBJECTS_END && hd_r8(m, object))
        object += OBJECT_SIZE;
    if (!(frame & 3) && object < OBJECTS_END) {
        uint16_t random = hd_r16(m, G_RANDOM);
        object_spawn(m, object, 0x028A, hd_r16(m, G_CAMERA_X_INT) + (random & 0xFF), hd_r16(m, G_CAMERA_Y_INT) + (random >> 8));
        hd_w16(m, object + OB_SPEED_X, 0);
    }
    if (!(frame & 0x3F))
        fighter_sound(m, fighter, 0x2C);
}
