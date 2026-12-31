#include "object_tools.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "objects.h"
#include "sound.h"

/* $0F:B7B3, $0F:B99E, $0F:BEFC, $0F:C4E0, $0F:D22B, $0F:D7BD, $0F:E547, $0F:E54A, $0F:E54D, $0F:E550, $0F:E553 et $0F:E556 —
 * S-CPU. Retour immédiat : l'objet est seulement affiché, et c'est l'état de son propriétaire qui le mène. */
void object_idle(hd_machine *m, uint16_t object)
{
    (void)m;
    (void)object;
}

/* --- Propriétaire et adversaire */

/* $0F:B628 — S-CPU. Combattant visé par un objet : l'adversaire de son propriétaire. */
uint16_t object_target(uint16_t object)
{
    return object & OBJECT_SIZE ? PLAYER_1 : PLAYER_2;
}

/* $0F:B5F5 — S-CPU. Vrai si le propriétaire n'est plus dans cet état. */
bool object_owner_left(const hd_machine *m, uint16_t object, uint8_t state)
{
    return hd_r8(m, object_owner(object) + FT_STATE) != state;
}

/* $0F:BDA9 — S-CPU. Vrai si le même combattant a un objet de sorte $0B01, $0C01 ou $0D01. */
bool object_head_present(const hd_machine *m, uint16_t object)
{
    for (uint16_t at = OBJECTS + (object & OBJECT_SIZE); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        uint16_t kind = object_kind(m, at);
        if (kind == 0x0B01 || kind == 0x0C01 || kind == 0x0D01)
            return true;
    }
    return false;
}

/* --- Vie d'un objet : fragments répétés dans l'original */

/* Compte une trame ; vrai quand l'objet a vécu `limit` trames. */
bool object_aged(hd_machine *m, uint16_t object, int limit)
{
    hd_add8(m, object + OB_TIME, 1);
    return hd_r8(m, object + OB_TIME) >= limit;
}

/* Le même, et l'objet disparaît alors. */
bool object_expires(hd_machine *m, uint16_t object, int limit)
{
    if (!object_aged(m, object, limit))
        return false;
    object_destroy(m, object);
    return true;
}

/* L'objet disparaît si le propriétaire n'est dans aucun de ces états. */
bool object_orphaned(hd_machine *m, uint16_t object, const uint8_t *states, size_t count)
{
    uint8_t state = hd_r8(m, object_owner(object) + FT_STATE);
    for (size_t i = 0; i < count; i++) {
        if (states[i] == state)
            return false;
    }
    object_destroy(m, object);
    return true;
}

/* Tête de rayon : disparaît si elle est encore immobile quand le propriétaire quitte son état. Lancée, elle continue seule. */
bool object_head_left(hd_machine *m, uint16_t object, uint8_t ground, uint8_t flight)
{
    if (hd_r16(m, object + OB_SPEED_X) || !object_owner_left(m, object, hd_r8(m, G_FLIGHT) ? flight : ground))
        return false;
    object_destroy(m, object);
    return true;
}

/* --- Mouvement */

/* Ajoute une vitesse en 256es de point à une position : octet de fraction en `at`, position en `at` + 1. La retenue passe par un
 * mot en `at` + 2 : elle déborderait sur l'octet qui suit la position. */
static void advance(hd_machine *m, uint32_t at, uint16_t speed)
{
    uint32_t sum = (uint32_t)hd_r16(m, at) + speed;
    hd_w16(m, at, (uint16_t)sum);
    if (speed & 0x8000) {
        if (sum <= 0xFFFF)
            hd_add16(m, at + 2, -1);
    } else if (sum > 0xFFFF) {
        hd_add16(m, at + 2, 1);
    }
}

/* $0F:E4EB — S-CPU. Avance un objet de ses deux vitesses. */
void object_move(hd_machine *m, uint16_t object)
{
    advance(m, object + OB_X - 1u, hd_r16(m, object + OB_SPEED_X));
    advance(m, object + OB_Y - 1u, hd_r16(m, object + OB_SPEED_Y));
}

/* $0F:E4DE — S-CPU. Le même, qui alterne les images 0 et 1, une trame sur deux. */
void object_flicker_move(hd_machine *m, uint16_t object)
{
    if (!(hd_r8(m, G_FRAME) & 1))
        hd_w8(m, object + OB_IMAGE, (hd_r8(m, object + OB_IMAGE) + 1) & 1);
    object_move(m, object);
}

/* Fragment commun au numéro $01 des familles 3, 6, 7 et 8 : file droit pendant 63 trames, images 1 à 4 de 16 trames chacune. */
void object_drift(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x40))
        return;
    hd_w8(m, object + OB_IMAGE, (hd_r8(m, object + OB_TIME) >> 4) + 1);
    object_move(m, object);
}

/* Partie horizontale du mouvement. */
void object_move_x(hd_machine *m, uint16_t object)
{
    advance(m, object + OB_X - 1u, hd_r16(m, object + OB_SPEED_X));
}

/* La vitesse verticale gagne 120/256 de point par trame, sans jamais être nulle. La hauteur se calcule sur 16 bits, sans retenue
 * vers son octet haut. */
void object_fall_y(hd_machine *m, uint16_t object)
{
    uint16_t speed = hd_r16(m, object + OB_SPEED_Y);
    hd_w16(m, object + OB_Y - 1u, speed + hd_r16(m, object + OB_Y - 1u));
    speed = (uint16_t)(speed + 0x78);
    hd_w16(m, object + OB_SPEED_Y, speed ? speed : 1);
}

/* $0F:CBE4 — S-CPU. Trajectoire d'un objet qui retombe. */
void object_fall(hd_machine *m, uint16_t object)
{
    object_move_x(m, object);
    object_fall_y(m, object);
}

/* Vitesse horizontale vers là où l'objet est tourné. */
void object_speed_ahead(hd_machine *m, uint16_t object, uint16_t speed)
{
    hd_w16(m, object + OB_SPEED_X, hd_r8(m, object + OB_FLAGS) & 0x40 ? -speed : speed);
}

/* Vitesse verticale de 2,1 points vers l'adversaire, ou nulle si l'objet passe à moins de 16 points de sa poitrine. */
void object_rise_to_target(hd_machine *m, uint16_t object)
{
    int far = (int16_t)(hd_r16(m, object + OB_Y) - hd_r16(m, object_target(object) + FT_SCREEN_Y + 1u) + 0x20);
    hd_w16(m, object + OB_SPEED_Y, far >= 0x10 ? -0x21F : far <= -0x10 ? 0x21F : 0);
}

/* Place l'objet sur son propriétaire, `ahead` points devant lui et `down` points sous ses pieds. */
void object_on_owner(hd_machine *m, uint16_t object, int ahead, int down)
{
    uint16_t owner = object_owner(object);
    hd_w16(m, object + OB_X, hd_r16(m, owner + FT_X_INT) + (hd_r8(m, owner + FT_FACING) & 0x40 ? -ahead : ahead));
    hd_w16(m, object + OB_Y, hd_r16(m, owner + FT_Y_INT) + down);
}

/* Place l'objet là où le propriétaire est dessiné. */
void object_on_owner_screen(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    hd_w16(m, object + OB_X, hd_r16(m, owner + FT_SCREEN_X + 1u));
    hd_w16(m, object + OB_Y, hd_r16(m, owner + FT_SCREEN_Y + 1u));
}

/* $0F:C96D — S-CPU. Vitesse verticale d'un demi-point, vers le bas puis vers le haut, 16 trames de chaque. */
void object_waver(hd_machine *m, uint16_t object)
{
    hd_w16(m, object + OB_SPEED_Y, hd_r8(m, G_FRAME) & 0x10 ? 0x0080 : 0xFF80);
}

/* $0F:C6C7 — S-CPU. Retient l'objet à 16 points du bord de l'image vers lequel il est tourné. */
void object_keep_on_screen(hd_machine *m, uint16_t object)
{
    uint16_t x = hd_r16(m, object + OB_X), camera = hd_r16(m, G_CAMERA_X_INT);
    if (hd_r8(m, object + OB_FLAGS) & 0x40) {
        uint16_t edge = (uint16_t)(camera + 0xF0);
        if (edge < x)
            hd_w16(m, object + OB_X, edge);
    } else {
        uint16_t edge = (uint16_t)(camera + 0x10);
        if (x & 0x8000 || edge >= x)
            hd_w16(m, object + OB_X, edge);
    }
}

/* Position d'un objet par rapport à son propriétaire, d'après la table des écarts et le rang de la place (0 à 4). */
static void place(hd_machine *m, uint16_t object, uint16_t owner, uint32_t offsets)
{
    uint16_t ahead = hd_r16(m, offsets + (((uint32_t)object & 0xE0) >> 4));
    hd_w16(m, object + OB_X, hd_r16(m, owner + FT_X_INT) + (hd_r8(m, owner + FT_FACING) & 0x40 ? -ahead : ahead));
}

/* $0F:E38B — S-CPU. */
void object_place_beside(hd_machine *m, uint16_t object)
{
    place(m, object, object_owner(object), 0x0FE3BD);
}

/* $0F:E41B — S-CPU. L'écart grandit avec +$F0 du combattant : moins de 4, moins de 7, puis au-delà. */
void object_place_around(hd_machine *m, uint16_t object)
{
    uint16_t owner = object_owner(object);
    uint8_t step = hd_r8(m, owner + FT_WORK_0);
    place(m, object, owner, step < 4 ? 0x0FE465 : step < 7 ? 0x0FE46D : 0x0FE475);
}

/* $0F:CE9A — S-CPU. Ajoute à un écart celui qui convient au personnage de l'adversaire (table $0F:CEC0). */
void object_target_place(const hd_machine *m, uint16_t object, uint16_t *x, uint16_t *y)
{
    uint32_t at = 0x0FCEC0 + (hd_r8(m, object_target(object)) & 15) * 4u;
    *x = (uint16_t)(*x + hd_r16(m, at));
    *y = (uint16_t)(*y + hd_r16(m, at + 2));
}

/* Fragment répété dans l'original : vitesse de 3 points par trame vers un point. */
void object_aim(hd_machine *m, uint16_t object, uint16_t x, uint16_t y)
{
    uint16_t speed_x, speed_y;
    direction_vector(m, direction_between(m, hd_r16(m, object + OB_X), hd_r16(m, object + OB_Y), x, y), 0x0300, &speed_x, &speed_y);
    hd_w16(m, object + OB_SPEED_X, speed_x);
    hd_w16(m, object + OB_SPEED_Y, speed_y);
}

/* --- Image, couleurs et son */

static void next_image(hd_machine *m, uint16_t object, int count, int again)
{
    hd_w8(m, object + OB_TIME, 0);
    hd_add8(m, object + OB_IMAGE, 1);
    if (hd_r8(m, object + OB_IMAGE) < count)
        return;
    if (again == OBJECT_ONCE)
        object_destroy(m, object);
    else
        hd_w8(m, object + OB_IMAGE, again);
}

/* Fragment répété : chaque image dure `frames` trames. */
void object_animate(hd_machine *m, uint16_t object, int frames, int count, int again)
{
    if (object_aged(m, object, frames))
        next_image(m, object, count, again);
}

/* Fragment répété : la durée de chaque image est dans une table. Le temps doit l'atteindre exactement. */
void object_animate_by(hd_machine *m, uint16_t object, uint32_t durations, int count, int again)
{
    hd_add8(m, object + OB_TIME, 1);
    if (hd_r8(m, durations + hd_r8(m, object + OB_IMAGE)) == hd_r8(m, object + OB_TIME))
        next_image(m, object, count, again);
}

/* Fragment répété : l'image de chaque trame est dans une table. */
void object_image_by_time(hd_machine *m, uint16_t object, uint32_t images)
{
    hd_w8(m, object + OB_IMAGE, hd_r8(m, images + hd_r8(m, object + OB_TIME)));
}

/* Cette table une fois, puis l'objet disparaît. */
void object_play_once(hd_machine *m, uint16_t object, uint32_t images, int count)
{
    if (!object_expires(m, object, count))
        object_image_by_time(m, object, images);
}

/* Cette table sans fin. */
void object_play_loop(hd_machine *m, uint16_t object, uint32_t images, int count)
{
    if (object_aged(m, object, count))
        hd_w8(m, object + OB_TIME, 0);
    object_image_by_time(m, object, images);
}

/* $0F:CE7B — S-CPU. Image 0 ou 1, quatre trames chacune. */
void object_blink(hd_machine *m, uint16_t object)
{
    hd_w8(m, object + OB_IMAGE, (hd_r8(m, G_FRAME) & 4) >> 2);
}

/* $0F:BDF4 — S-CPU. Images 0 à 3, quatre trames chacune. */
void object_image_from_frame(hd_machine *m, uint16_t object)
{
    hd_w8(m, object + OB_IMAGE, (hd_r8(m, G_FRAME) & 0x0C) >> 2);
}

/* $0F:BE0C (5 images) et $0F:BE2C (6) — S-CPU. Image suivante toutes les quatre trames. */
void object_cycle_image(hd_machine *m, uint16_t object, uint8_t count)
{
    if (hd_r8(m, G_FRAME) & 3)
        return;
    uint8_t image = (uint8_t)(hd_r8(m, object + OB_IMAGE) + 1);
    hd_w8(m, object + OB_IMAGE, image < count ? image : 0);
}

/* Compte une trame, jusqu'à `time` où le temps de l'objet revient à 0 : vrai à cette trame-là. */
static bool elapsed(hd_machine *m, uint16_t object, int time)
{
    int now = (hd_r8(m, object + OB_TIME) + 1) & 0xFF;
    hd_w8(m, object + OB_TIME, now < time ? now : 0);
    return now >= time;
}

/* $0F:CAE3 — S-CPU. Deux images, 12 trames chacune. */
void object_alternate_12(hd_machine *m, uint16_t object)
{
    if (elapsed(m, object, 12))
        hd_w8(m, object + OB_IMAGE, hd_r8(m, object + OB_IMAGE) ^ 1);
}

/* $0F:CB0D — S-CPU. Trois images, 8 trames chacune. */
void object_cycle_3(hd_machine *m, uint16_t object)
{
    if (!elapsed(m, object, 8))
        return;
    int image = (hd_r8(m, object + OB_IMAGE) + 1) & 0xFF;
    hd_w8(m, object + OB_IMAGE, image < 3 ? image : 0);
}

/* $0F:CB3B — S-CPU. Quatre images, 6 trames chacune. */
void object_cycle_4(hd_machine *m, uint16_t object)
{
    if (elapsed(m, object, 6))
        hd_w8(m, object + OB_IMAGE, (hd_r8(m, object + OB_IMAGE) + 1) & 3);
}

/* Fragment répété dans l'original : l'objet en devient un autre, immobile, au même endroit. */
void object_become(hd_machine *m, uint16_t object, uint16_t type_number)
{
    hd_w16(m, object, type_number);
    hd_w16(m, object + OB_IMAGE, 0);
    hd_w16(m, object + OB_FLAGS, 4);
    hd_w16(m, object + OB_TIME, 0);
    hd_w16(m, object + OB_SPEED_X, 0);
    hd_w16(m, object + OB_SPEED_Y, 0);
}

/* $0F:B9A9 — S-CPU. */
void object_palette_smoke(hd_machine *m, uint16_t object)
{
    fighter_extra_palette_load(m, object_owner(object), 0x011C);
}

/* $0F:BA7F, $0F:BF6D et $0F:CA6A — S-CPU, chacune avec sa table de cinq numéros. Palette suivante toutes les quatre trames ; le
 * rang est en +$F0 du propriétaire, et +$F1 est remis à 0. */
void object_palette_cycle(hd_machine *m, uint16_t object, uint32_t numbers)
{
    if (hd_r8(m, G_FRAME) & 3)
        return;
    uint16_t owner = object_owner(object);
    int rank = hd_r8(m, owner + FT_WORK_0) + 1;
    if (rank >= 5)
        rank = 0;
    hd_w16(m, owner + FT_WORK_0, rank);
    fighter_extra_palette_load(m, owner, hd_r16(m, numbers + (uint32_t)rank * 2));
}

/* Fragment répété : palette suivante parmi quatre, à chaque appel ; `counter` est l'octet du propriétaire qui en garde le rang. */
void object_palette_next(hd_machine *m, uint16_t object, uint32_t counter, uint32_t numbers)
{
    uint16_t owner = object_owner(object);
    int rank = hd_r8(m, owner + counter);
    if (rank >= 4)
        rank = 0;
    hd_w8(m, owner + counter, rank + 1);
    fighter_extra_palette_load(m, owner, hd_r16(m, numbers + (uint32_t)rank * 2));
}

/* $0F:BE3D — S-CPU. Palettes $130 à $133, quatre trames chacune. */
void object_palette_blink(hd_machine *m, uint16_t object)
{
    uint8_t frame = hd_r8(m, G_FRAME);
    if (!(frame & 3))
        fighter_extra_palette_load(m, object_owner(object), (uint16_t)(0x0130 + ((frame & 0x0C) >> 2)));
}

/* $0F:C6B2 — S-CPU. Palettes $F6 et $F7, quatre trames chacune, rechargées à chaque trame. */
void object_palette_alternate(hd_machine *m, uint16_t object)
{
    fighter_extra_palette_load(m, object_owner(object), (uint16_t)(0x00F6 + ((hd_r8(m, G_FRAME) & 4) >> 2)));
}

/* $0F:C2E2 — S-CPU. Son $0D ; l'original distingue les deux joueurs, puis demande le même son. */
void object_sound(hd_machine *m, uint16_t object)
{
    (void)object;
    sound_effect_queue(m, 0x0D);
}

/* --- Rayons */

static void beam_thicken(hd_machine *m, uint32_t beam, uint8_t largest)
{
    uint8_t size = (uint8_t)(hd_r8(m, beam + BM_SIZE) + 1);
    if (!hd_r8(m, beam + 1) && size < largest)
        hd_w8(m, beam + BM_SIZE, size);
}

/* $0F:B6F9 — S-CPU. Le bord du rayon du côté où va l'objet le suit, `ahead` points plus loin ; toutes les 8 trames, le rayon
 * grossit d'un point sans atteindre `largest`. */
void object_beam_stretch_from(hd_machine *m, uint16_t object, uint8_t largest, uint16_t ahead)
{
    uint32_t beam = beam_of(object_owner(object));
    bool left = hd_r16(m, object + OB_SPEED_X) & 0x8000;
    if (hd_r8(m, object + OB_FLAGS) & 0x40)
        ahead = (uint16_t)-ahead;
    hd_w16(m, beam + (left ? BM_X : BM_X2), hd_r16(m, object + OB_X) + ahead);
    hd_w16(m, beam + (left ? BM_Y : BM_Y2), hd_r16(m, object + OB_Y));
    if (!(hd_r8(m, G_FRAME) & 7))
        beam_thicken(m, beam, largest);
}

/* $0F:B63D — S-CPU. */
void object_beam_stretch(hd_machine *m, uint16_t object, uint8_t largest)
{
    object_beam_stretch_from(m, object, largest, 0);
}

/* $0F:B6B2 — S-CPU. Le premier point du rayon suit l'objet, et le rayon grossit à chaque trame. */
void object_beam_follow(hd_machine *m, uint16_t object, uint8_t largest)
{
    uint32_t beam = beam_of(object_owner(object));
    hd_w16(m, beam + BM_X, hd_r16(m, object + OB_X));
    hd_w16(m, beam + BM_Y, hd_r16(m, object + OB_Y));
    beam_thicken(m, beam, largest);
}

/* Fragment répété : le rayon suit l'objet, puis sa taille vibre sur quatre trames autour de `base`. */
void object_beam_pulse(hd_machine *m, uint16_t object, uint8_t largest, uint32_t sizes, uint8_t base)
{
    object_beam_follow(m, object, largest);
    hd_w8(m, beam_of(object_owner(object)) + BM_SIZE, base + hd_r8(m, sizes + (hd_r8(m, G_FRAME) & 3)));
}

/* --- Objet attaché */

/* $0F:DFA3 — S-CPU. Première place du même combattant ; l'objet attaché n'est jamais retourné. */
uint16_t object_follow_begin(hd_machine *m, uint16_t object)
{
    hd_clear8(m, object + OB_FLAGS, 0x40);
    return OBJECTS + (object & OBJECT_SIZE);
}

/* $0F:DFB6 — S-CPU. L'objet disparaît dès que la première place n'est plus tenue par la sorte $1709, $1809 ou $1909. */
void object_follow_end(hd_machine *m, uint16_t object, uint16_t followed)
{
    uint16_t kind = object_kind(m, followed);
    if (kind != 0x1709 && kind != 0x1809 && kind != 0x1909)
        object_destroy(m, object);
}

/* Fragment répété, un par morceau : à cette distance de la première place, avec sa propre animation sans fin. */
void object_follow(hd_machine *m, uint16_t object, int right, int down, uint32_t durations, int count)
{
    if (hd_r8(m, I_FREEZE))
        return;
    uint16_t followed = object_follow_begin(m, object);
    hd_w16(m, object + OB_X, hd_r16(m, followed + OB_X) + right);
    hd_w16(m, object + OB_Y, hd_r16(m, followed + OB_Y) + down);
    object_animate_by(m, object, durations, count, 0);
    object_follow_end(m, object, followed);
}

/* --- Divers */

/* $00:9720 — S-CPU. Suite du hasard : graine × 5 + 17. */
void random_step(hd_machine *m)
{
    hd_w16(m, G_RANDOM, hd_r16(m, G_RANDOM) * 5 + 0x11);
}

/* $0F:E81F — S-CPU. Garde le temps passé dans l'état, puis met dans l'état $FA ce combattant, et toujours aussi le joueur 2. */
void fighter_enter_duel_end(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_WORK_0, hd_r16(m, fighter + FT_STATE_TIME));
    fighter_set_state(m, fighter, 0xFA);
    fighter_set_state(m, PLAYER_2, 0xFA);
}
