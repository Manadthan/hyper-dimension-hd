#include "collisions.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "objects.h"

enum { ABSENT = 0x0080, BOX_X1 = 0, BOX_Y1 = 2, BOX_X2 = 4, BOX_Y2 = 6 };      /* dans la structure du combattant */
enum { W_X1 = 0, W_X2 = 2, W_Y1 = 4, W_Y2 = 6 };                                /* dans I_BOXES_1 et suivants */

static const uint16_t FIGHTERS[2] = { PLAYER_1, PLAYER_2 };

/* --- Rectangles */

/* Retourne les 8 rectangles sur un axe : les deux bords sont opposés et échangés. */
static void boxes_flip(hd_machine *m, uint32_t boxes, uint32_t low, uint32_t high)
{
    for (int i = 0; i < 8; i++, boxes += 8) {
        int from = hd_r16(m, boxes + low);
        if (from == ABSENT)
            continue;
        hd_w16(m, boxes + low, -hd_r16(m, boxes + high));
        hd_w16(m, boxes + high, -from);
    }
}

/* $2A:8004 — SA-1. Rectangles de l'image courante : 8 fois x1, y1, x2, y2 sur 8 bits signés, table $2A:9AA5 par personnage.
 * $80 marque un rectangle absent. */
void sa1_fighter_boxes(hd_machine *m, uint16_t fighter)
{
    uint32_t table = hd_r24(m, 0x2A9AA5 + hd_r8(m, fighter + FT_CHARACTER) * 3u);
    uint32_t from = (table & 0xFF0000) | (uint16_t)(table + hd_r16(m, fighter + FT_IMAGE) * 32);
    uint32_t boxes = fighter + (uint32_t)FT_BOXES;
    for (uint32_t i = 0; i < 32; i++) {
        int value = hd_r8(m, from + i);
        hd_w16(m, boxes + 2 * i, value == 0x80 ? ABSENT : (int8_t)value);
    }
    int flip = hd_r8(m, fighter + FT_FACING) ^ hd_r8(m, fighter + FT_DRAW_FLIP);
    if (flip & 0x40)
        boxes_flip(m, boxes, BOX_X1, BOX_X2);
    if (flip & 0x80)
        boxes_flip(m, boxes, BOX_Y1, BOX_Y2);
}

static void box_absent(hd_machine *m, uint32_t to, int value)
{
    for (uint32_t i = 0; i < 8; i += 2)
        hd_w16(m, to + i, value);
}

/* Place dans le décor les deux rectangles d'un genre. Chaque absence a sa valeur, pour ne jamais toucher une autre. */
static void boxes_world(hd_machine *m, uint16_t fighter, uint32_t kind, uint32_t to, int absent)
{
    int x = hd_r16(m, fighter + FT_X_INT) + hd_r16(m, fighter + FT_DRAW_X);
    int y = hd_r16(m, fighter + FT_Y_INT) + hd_r16(m, fighter + FT_DRAW_Y);
    for (int i = 0; i < 2; i++, to += 16, absent += 0x1000) {
        uint32_t box = fighter + FT_BOXES + kind + 8u * (uint32_t)i;
        if (hd_r16(m, box) == ABSENT) {
            box_absent(m, to, absent);
            continue;
        }
        hd_w16(m, to + W_X1, hd_r16(m, box + BOX_X1) + x);
        hd_w16(m, to + W_X2, hd_r16(m, box + BOX_X2) + x);
        hd_w16(m, to + W_Y1, hd_r16(m, box + BOX_Y1) + y);
        hd_w16(m, to + W_Y2, hd_r16(m, box + BOX_Y2) + y);
    }
}

/* $2A:87DE et $2A:886A — SA-1. */
void sa1_boxes_world_1(hd_machine *m, uint16_t kind) { boxes_world(m, PLAYER_1, kind, I_BOXES_1, 0x1FFF); }
void sa1_boxes_world_2(hd_machine *m, uint16_t kind) { boxes_world(m, PLAYER_2, kind, I_BOXES_2, 0x3FFF); }

/* $2A:88F6 — SA-1. Rectangle d'un objet : table $2A:9AE3 par famille, puis numéro, puis image. Le second est absent. */
void sa1_boxes_world_object(hd_machine *m, uint16_t object)
{
    const uint32_t bank = 0x2A0000;
    uint32_t to = object & OBJECT_SIZE ? I_BOXES_2 : I_BOXES_1;
    uint32_t family = bank | hd_r16(m, 0x2A9AE3 + (hd_r8(m, object) & 15) * 2u);
    uint32_t number = bank | hd_r16(m, family + hd_r8(m, object + OB_NUMBER + 0u) * 2u);
    uint32_t box = bank | hd_r16(m, number + hd_r8(m, object + OB_IMAGE + 0u) * 2u);
    box_absent(m, to + 16, 0x6FFF);
    if (hd_r8(m, box) == 0x80) {
        box_absent(m, to, 0x5FFF);
        return;
    }
    int x = hd_r16(m, object + OB_X + 0u), y = hd_r16(m, object + OB_Y + 0u);
    int x1 = (int8_t)hd_r8(m, box), x2 = (int8_t)hd_r8(m, box + 2);
    bool flipped = hd_r8(m, object + OB_FLAGS + 0u) & 0x40;
    hd_w16(m, to + W_X1, x + (flipped ? -x2 : x1));
    hd_w16(m, to + W_X2, x + (flipped ? -x1 : x2));
    hd_w16(m, to + W_Y1, y + (int8_t)hd_r8(m, box + 1));
    hd_w16(m, to + W_Y2, y + (int8_t)hd_r8(m, box + 3));
}

/* Compare les deux rectangles de chaque côté ; I_OVERLAP garde la paire. Deux intervalles se touchent si les différences
 * croisées de leurs bords sont de signes contraires. `sign` choisit une comparaison sur 8 ou 16 bits. */
static bool boxes_overlap(hd_machine *m, int sign)
{
    static const uint8_t PAIRS[4][2] = { { 0x00, 0x08 }, { 0x10, 0x18 }, { 0x00, 0x18 }, { 0x10, 0x08 } };
    for (int i = 0; i < 4; i++) {
        uint32_t a = I_BOXES_1 + (uint32_t)PAIRS[i][0], b = I_BOXES_1 + (uint32_t)PAIRS[i][1];
        hd_w8(m, I_OVERLAP, i);
        if (sign == 0x8000)
            hd_w8(m, I_OVERLAP + 1, 0);
        int x = (hd_r16(m, a + W_X1) - hd_r16(m, b + W_X2)) ^ (hd_r16(m, a + W_X2) - hd_r16(m, b + W_X1));
        int y = (hd_r16(m, a + W_Y1) - hd_r16(m, b + W_Y2)) ^ (hd_r16(m, a + W_Y2) - hd_r16(m, b + W_Y1));
        if (x & y & sign)
            return true;
    }
    return false;
}

/* $2A:89D0 — SA-1. La seconde forme est celle de l'appel en $2A:85A7, resté en mode 8 bits. */
bool sa1_boxes_overlap(hd_machine *m) { return boxes_overlap(m, 0x8000); }
bool sa1_boxes_overlap_8(hd_machine *m) { return boxes_overlap(m, 0x80); }

/* --- Corps */

static int distance(int a, int b)
{
    int d = (int16_t)(a - b);
    return (uint16_t)(d < 0 ? -d : d);
}

/* Écarte un combattant vers la gauche et l'autre vers la droite, sans sortir de l'image. */
static void push_apart(hd_machine *m, uint16_t left, uint16_t right, int by)
{
    uint16_t low = (uint16_t)(hd_r16(m, I_CAMERA_X_INT) + 0x10), high = (uint16_t)(hd_r16(m, I_CAMERA_X_INT) + 0xF0);
    uint16_t to = (uint16_t)(hd_r16(m, left + FT_X_INT) - by);
    hd_w16(m, left + FT_X_INT, (to & 0x8000) || to < low ? low : to);
    to = (uint16_t)(hd_r16(m, right + FT_X_INT) + by);
    hd_w16(m, right + FT_X_INT, to > high ? high : to);
}

/* $2A:8A66 — SA-1. Écarte les deux corps de la moitié de leur recouvrement. */
void sa1_bodies_separate(hd_machine *m)
{
    static const uint8_t PAIRS[4][2] = { { 0x00, 0x08 }, { 0x10, 0x18 }, { 0x00, 0x18 }, { 0x10, 0x08 } };
    bool ordered = hd_r16(m, PLAYER_1 + FT_X_INT) < hd_r16(m, PLAYER_2 + FT_X_INT);
    int pair = hd_r8(m, I_OVERLAP);
    if (pair > 3)
        pair = 3;
    if (pair == 1 && !ordered)
        pair = 2;                  /* erreur de l'original : un saut manque, le cas 1 continue dans le cas 2 */
    uint32_t a = I_BOXES_1 + (uint32_t)PAIRS[pair][0], b = I_BOXES_1 + (uint32_t)PAIRS[pair][1];
    int by = (ordered ? distance(hd_r16(m, a + W_X2), hd_r16(m, b + W_X1)) : distance(hd_r16(m, a + W_X1), hd_r16(m, b + W_X2))) >> 1;
    hd_w8(m, PLAYER_2 + FT_X, hd_r8(m, PLAYER_1 + FT_X));
    /* Selon les positions à l'écran ; à égalité, le plus haut va vers le bord le plus proche. */
    int x1 = hd_r16(m, PLAYER_1 + FT_SCREEN_X + 1), x2 = hd_r16(m, PLAYER_2 + FT_SCREEN_X + 1);
    bool second_left = x1 > x2;
    if (x1 == x2)
        second_left = (hd_r16(m, PLAYER_1 + FT_SCREEN_Y + 1) < hd_r16(m, PLAYER_2 + FT_SCREEN_Y + 1)) == (x1 < 0x80);
    push_apart(m, second_left ? PLAYER_2 : PLAYER_1, second_left ? PLAYER_1 : PLAYER_2, by);
}

/* $2A:80ED — SA-1. Note dans +$97 que les corps se touchent, et les sépare. */
void sa1_bodies_touch(hd_machine *m)
{
    for (int i = 0; i < 2; i++)
        hd_clear8(m, FIGHTERS[i] + FT_CONTACTS + 1u, 0x80);
    if ((hd_r8(m, PLAYER_1 + FT_CONTACTS) | hd_r8(m, PLAYER_2 + FT_CONTACTS)) & 0x80)
        return;
    sa1_boxes_world_1(m, BOX_BODY);
    sa1_boxes_world_2(m, BOX_BODY);
    if (!sa1_boxes_overlap(m))
        return;
    for (int i = 0; i < 2; i++)
        hd_set8(m, FIGHTERS[i] + FT_CONTACTS + 1u, 0x80);
    sa1_bodies_separate(m);
}

/* --- Conséquences */

/* $01:8518 exécutée par le SA-1 : G_FLIGHT, lu en $0552, y désigne l'I-RAM $3552, une place de la table des sprites. */
void sa1_fighter_set_state(hd_machine *m, uint16_t fighter, uint8_t state)
{
    fighter_set_state_in(m, fighter, state, hd_r8(m, 0x3000 + G_FLIGHT));
}

/* $2A:8D63 — SA-1. Centre commun des deux rectangles qui se touchent. */
static void effect_position(hd_machine *m, uint16_t slot)
{
    static const uint8_t PAIRS[4][2] = { { 0x00, 0x08 }, { 0x10, 0x18 }, { 0x00, 0x18 }, { 0x10, 0x08 } };
    int pair = hd_r8(m, I_OVERLAP);
    pair = pair > 3 ? 3 : pair;
    uint32_t a = I_BOXES_1 + (uint32_t)PAIRS[pair][0], b = I_BOXES_1 + (uint32_t)PAIRS[pair][1];
    int x = hd_r16(m, a + W_X1) + hd_r16(m, a + W_X2) + hd_r16(m, b + W_X1) + hd_r16(m, b + W_X2);
    int y = hd_r16(m, a + W_Y1) + hd_r16(m, a + W_Y2) + hd_r16(m, b + W_Y1) + hd_r16(m, b + W_Y2);
    hd_w16(m, slot + OB_Y + 0u, (uint16_t)y >> 2);
    hd_w16(m, slot + OB_X + 0u, (uint16_t)x >> 2);
}

/* $2A:8D45 (effet $008A, coup) et $2A:8DE2 (effet $068A, garde) — SA-1. */
void sa1_spawn_effect(hd_machine *m, uint16_t slot, uint16_t kind)
{
    hd_w16(m, slot, kind);
    hd_w16(m, slot + OB_IMAGE + 0u, 0);
    hd_w16(m, slot + OB_FLAGS + 0u, 4);
    effect_position(m, slot);
    hd_w16(m, slot + OB_TIME + 0u, 0);
}

static void record_attack(hd_machine *m, uint16_t victim, int state, int phase)
{
    hd_w8(m, victim + FT_HIT_STATE, state);
    hd_w8(m, victim + FT_HIT_PHASE, phase);
}

/* $2A:8BFE — SA-1. Le combattant touché retient l'état et la phase de l'attaquant ; le S-CPU en tirera le dégât. */
void sa1_hit_record(hd_machine *m, uint16_t attacker, uint16_t victim)
{
    hd_w8(m, victim + FT_FLAGS_25, (hd_r8(m, victim + FT_FLAGS_25) & ~4) | 8);
    record_attack(m, victim, hd_r8(m, attacker + FT_STATE), hd_r8(m, attacker + FT_PHASE));
    if (hd_r8(m, attacker + FT_CHARACTER) == 6 && hd_r8(m, attacker + FT_STATE) == 0xAF)
        hd_set8(m, victim + FT_FLAGS_26, 0x80);
}

/* $2A:8D03 — SA-1. Coup bloqué. */
void sa1_guard_record(hd_machine *m, uint16_t attacker, uint16_t victim)
{
    hd_clear8(m, victim + FT_FLAGS_25, 4);
    hd_set8(m, victim + FT_FLAGS_26, 1);
    record_attack(m, victim, hd_r8(m, attacker + FT_STATE), hd_r8(m, attacker + FT_PHASE));
}

/* $2A:8E31 — SA-1. Ce que devient un objet qui a touché, selon sa famille et son numéro. PAS ENCORE RECONSTRUIT. */
static void object_consequence(hd_machine *m, uint16_t object, uint16_t victim)
{
    hd_call call = { .x = object, .y = victim, .sa1 = true };
    m->hardware->original(m, 0x2A8E31, &call);
}

/* $2A:8C2F — SA-1. Touché par un objet : famille et numéro remplacent état et phase. */
void sa1_object_hit_record(hd_machine *m, uint16_t object, uint16_t victim)
{
    hd_set8(m, victim + FT_FLAGS_25, 0x0C);
    record_attack(m, victim, hd_r8(m, object), hd_r8(m, object + OB_NUMBER + 0u));
    object_consequence(m, object, victim);
}

/* $2A:8D22 — SA-1. Objet bloqué. */
void sa1_object_guard_record(hd_machine *m, uint16_t object, uint16_t victim)
{
    hd_set8(m, victim + FT_FLAGS_25, 4);
    hd_set8(m, victim + FT_FLAGS_26, 1);
    record_attack(m, victim, hd_r8(m, object), hd_r8(m, object + OB_NUMBER + 0u));
    object_consequence(m, object, victim);
}

/* --- Garde */

/* $2A:84B4 — SA-1. La garde couvre-t-elle ce coup ? Les bits 0 et 1 de sa donnée disent s'il passe une garde debout ou
 * accroupie. En vol, toute garde couvre. */
bool sa1_guard_covers(const hd_machine *m, uint16_t attacker, uint16_t victim)
{
    if (hd_r8(m, I_FLIGHT))
        return true;
    int state = hd_r8(m, victim + FT_STATE);
    if (state >= 0x11)
        return false;
    uint32_t move = move_data_find(m, hd_r8(m, attacker + FT_CHARACTER), hd_r8(m, attacker + FT_STATE), hd_r8(m, attacker + FT_PHASE));
    return !(hd_r8(m, move) & (state < 0x0F ? 1 : 2));
}

static bool attacking(const hd_machine *m, uint16_t fighter)
{
    return (hd_r8(m, fighter + FT_FLAGS_25) & 0x80) && hd_r16(m, fighter + FT_STATE_TIME) >= 2;
}

/* Premier objet de `attacker` dont le rectangle touche ceux de la victime, déjà placés. */
static uint16_t touching_object(hd_machine *m, int attacker)
{
    for (uint16_t at = (uint16_t)(OBJECTS + attacker * OBJECT_SIZE); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (!object_active(m, at))
            continue;
        sa1_boxes_world_object(m, at);
        if (sa1_boxes_overlap(m))
            return at;
    }
    return 0;
}

static void place_boxes(hd_machine *m, int player, uint16_t kind)
{
    if (player)
        sa1_boxes_world_2(m, kind);
    else
        sa1_boxes_world_1(m, kind);
}

static void guard_check(hd_machine *m, int attacker)
{
    uint16_t self = FIGHTERS[attacker], victim = FIGHTERS[1 - attacker];
    if (hd_r16(m, victim + FT_STATE) == 0x01AB)
        return;
    if (!(hd_r8(m, self + FT_CONTACTS) & 0x20)) {
        if (hd_r8(m, victim + FT_CONTACTS) & 0x10)
            return;
        if (attacking(m, self)) {
            place_boxes(m, 1 - attacker, BOX_GUARD);
            place_boxes(m, attacker, BOX_ATTACK);
            if (sa1_boxes_overlap(m) && sa1_guard_covers(m, self, victim)) {
                hd_set8(m, self + FT_CONTACTS + 1u, 0x20);
                sa1_guard_record(m, self, victim);
                uint16_t slot = object_free_slot(m, victim);
                if (slot)
                    sa1_spawn_effect(m, slot, 0x068A);
                hd_clear8(m, self + FT_FLAGS_25, 0x81);
                return;
            }
        }
    }
    place_boxes(m, 1 - attacker, BOX_GUARD);
    uint16_t object = touching_object(m, attacker);
    if (object)
        sa1_object_guard_record(m, object, victim);
}

/* $2A:8353 — SA-1. Coups et objets reçus par une garde. */
void sa1_guards_check(hd_machine *m)
{
    for (int i = 0; i < 2; i++)
        hd_clear8(m, FIGHTERS[i] + FT_CONTACTS + 1u, 0x28);
    guard_check(m, 0);
    guard_check(m, 1);
}

/* --- Coups */

/* $2A:8B92 — SA-1. Vrai si un combattant ne peut pas être touché : début d'une attaque, fin d'un délai d'invulnérabilité
 * (+$7A, qui diminue ici), chute déjà avancée ou proche du sol. */
bool sa1_fighter_protected(hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    if (state >= 0x90 && state < 0xFA && !hd_r8(m, fighter + FT_STATE_TIME))
        return true;
    if (state != 0x1E) {
        if (!hd_r8(m, fighter + FT_WAKE_TIME))
            return false;
        hd_add8(m, fighter + FT_WAKE_TIME, -1);
        if (!hd_r8(m, fighter + FT_WAKE_TIME))
            return true;
    }
    return hd_r8(m, fighter + FT_PHASE) >= 2 || hd_r16(m, fighter + FT_Y_INT) >= 0xB8;
}

static void hit_check(hd_machine *m, int attacker)
{
    uint16_t self = FIGHTERS[attacker], victim = FIGHTERS[1 - attacker];
    if (!(hd_r8(m, self + FT_CONTACTS) & 0x20)) {
        if (hd_r8(m, victim + FT_CONTACTS) & 0x40)
            return;
        if (attacking(m, self)) {
            if ((hd_r8(m, victim + FT_FLAGS_26) & 1) || sa1_fighter_protected(m, victim))
                return;
            place_boxes(m, 1 - attacker, BOX_HURT);
            for (uint32_t i = 0; i < 0x20; i++)                            /* $2A:8BC4 : copie sans lecteur connu */
                hd_w8(m, 0x33A0 + i, hd_r8(m, I_BOXES_1 + i));
            place_boxes(m, attacker, BOX_ATTACK);
            if (sa1_boxes_overlap(m)) {
                hd_set8(m, self + FT_CONTACTS + 1u, 0x40);
                hd_clear8(m, self + FT_FLAGS_25, 0x81);
                /* $2A:8E00 : bit 0 selon le rectangle vulnérable atteint, le premier ou le second. */
                int pair = hd_r8(m, I_OVERLAP);
                hd_clear8(m, victim + FT_CONTACTS + 1u, 1);
                hd_set8(m, victim + FT_CONTACTS + 1u, pair == 0 || pair == 3);
                uint16_t slot = object_free_slot(m, victim);
                if (!slot)
                    slot = object_effect_slot(m, victim);
                if (slot)
                    sa1_spawn_effect(m, slot, 0x008A);
                sa1_hit_record(m, self, victim);
                if (attacker == 0)
                    return;        /* asymétrie de l'original : après un coup du joueur 2 ($2A:8281), ses objets sont examinés aussi */
            }
        }
    }
    if ((hd_r8(m, victim + FT_FLAGS_26) & 1) || (hd_r8(m, victim + FT_CONTACTS) & 0x40) || sa1_fighter_protected(m, victim))
        return;
    place_boxes(m, 1 - attacker, BOX_HURT);
    uint16_t object = touching_object(m, attacker);
    if (object)
        sa1_object_hit_record(m, object, victim);
}

/* Trois objets ne disparaissent pas dans un choc : ils cessent seulement de toucher. */
static void object_lose(hd_machine *m, uint16_t object)
{
    uint16_t kind = object_kind(m, object);
    if (kind == 0x0201 || kind == 0x1208 || kind == 0x1308)
        hd_clear8(m, object, 0x40);
    else
        object_destroy(m, object);
}

/* $2A:8C4A — SA-1. Choc de deux projectiles : le plus faible (bits 4 et 5) est détruit, les deux à force égale. */
void sa1_objects_clash(hd_machine *m, uint16_t first, uint16_t second)
{
    int a = hd_r8(m, first) & 0x30, b = hd_r8(m, second) & 0x30;
    if (a != b) {
        object_lose(m, a < b ? first : second);
        return;
    }
    object_lose(m, first);
    object_lose(m, second);
    /* L'original n'examine pas l'échec de la recherche : sans place libre, il écrit après la dernière, en $33B0. */
    uint16_t slot = object_free_slot(m, PLAYER_2);
    sa1_spawn_effect(m, slot ? slot : 0x33B0, 0x028A);
    hd_w8(m, I_SOUND, 0x0A);
}

/* $2A:811E — SA-1. Coups et objets qui touchent, puis objets entre eux. */
void sa1_hits_check(hd_machine *m)
{
    if (!hd_r16(m, PLAYER_1 + FT_KI) || !hd_r16(m, PLAYER_2 + FT_KI))
        return;
    for (int i = 0; i < 2; i++)
        hd_clear8(m, FIGHTERS[i] + FT_CONTACTS + 1u, 0x50);
    hd_clear8(m, I_FLAGS, 0x40);
    hit_check(m, 0);
    hit_check(m, 1);
    for (uint16_t a = OBJECTS; a < OBJECTS_END; a += 2 * OBJECT_SIZE) {
        hd_w16(m, 0x30B4, a);
        hd_w16(m, 0x30B6, OBJECTS + OBJECT_SIZE);
        if (!object_active(m, a) || object_kind(m, a) == 0x0809)
            continue;
        sa1_boxes_world_object(m, a);
        for (uint16_t b = OBJECTS + OBJECT_SIZE; b < OBJECTS_END + OBJECT_SIZE; b += 2 * OBJECT_SIZE) {
            hd_w16(m, 0x30B6, b);
            if (!object_active(m, b) || object_kind(m, b) == 0x0809)
                continue;
            sa1_boxes_world_object(m, b);
            if (sa1_boxes_overlap(m))
                sa1_objects_clash(m, a, b);
        }
        hd_w16(m, 0x30B6, OBJECTS_END + OBJECT_SIZE);
    }
    hd_w16(m, 0x30B4, OBJECTS_END);
    if (hd_r8(m, PLAYER_1 + FT_FLAGS_25) & hd_r8(m, PLAYER_2 + FT_FLAGS_25) & 8)
        hd_set8(m, I_FLAGS, 0x40);
}

/* $2A:8703 — SA-1. Les états $9A et $C4 détruisent de leur coup les objets faibles de l'adversaire, sauf deux. */
void sa1_reflectors_check(hd_machine *m)
{
    for (int i = 0; i < 2; i++) {
        int state = hd_r8(m, FIGHTERS[i] + FT_STATE);
        if (state != 0x9A && state != 0xC4)
            continue;
        place_boxes(m, i, BOX_ATTACK);
        for (uint16_t at = (uint16_t)(OBJECTS + (1 - i) * OBJECT_SIZE); at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
            uint16_t kind = object_kind(m, at);
            if (!object_active(m, at) || (hd_r8(m, at) & 0x30) >= 0x20 || kind == 0x0603 || kind == 0x0809)
                continue;
            sa1_boxes_world_object(m, at);
            if (!sa1_boxes_overlap(m))
                continue;
            object_destroy(m, at);
            uint16_t slot = object_free_slot(m, FIGHTERS[i]);
            if (slot) {
                sa1_spawn_effect(m, slot, 0x008A);
                hd_w8(m, I_SOUND, 8);
            }
            break;
        }
    }
}

/* --- Coups simultanés */

static void clash_state(hd_machine *m, uint16_t fighter, uint8_t state)
{
    sa1_fighter_set_state(m, fighter, state);
    fighter_stop(m, fighter);
    hd_w16(m, fighter + FT_WORK_0, 0);
    hd_w16(m, fighter + FT_WORK_2, 0);
}

/* $2A:86A0 — SA-1. Attaques, table $2A:86D1 par personnage, que la parade ci-dessous n'arrête pas. */
static bool parry_fails(const hd_machine *m, uint16_t attacker)
{
    if (!(hd_r8(m, attacker + FT_FLAGS_25) & 0x80))
        return true;
    uint32_t list = 0x2A0000 | hd_r16(m, 0x2A86D1 + hd_r8(m, attacker + FT_CHARACTER) * 2u);
    for (int state; (state = hd_r8(m, list)) != 0xFF; list++) {
        if (state == hd_r8(m, attacker + FT_STATE))
            return true;
    }
    return false;
}

static bool parrying(const hd_machine *m, uint16_t fighter)
{
    int state = hd_r16(m, fighter + FT_STATE);
    return state == 0x05B7 || state == 0x04B0;
}

/* $2A:8640 — SA-1. Une technique de Piccolo ou de Vegetto (états $B7 et $B0) pare le coup de l'autre. */
static bool blow_parried(hd_machine *m)
{
    bool first = parrying(m, PLAYER_1);
    if (first == parrying(m, PLAYER_2) || parry_fails(m, first ? PLAYER_2 : PLAYER_1))
        return false;
    hd_set8(m, (first ? PLAYER_1 : PLAYER_2) + FT_FLAGS_28, 0x10);
    hd_w8(m, PLAYER_1 + FT_CONTACTS, 0xF8);
    hd_w8(m, PLAYER_2 + FT_CONTACTS, 0xF8);
    hd_w8(m, I_SOUND, 9);
    uint16_t slot = object_free_slot(m, PLAYER_1);
    if (slot)
        sa1_spawn_effect(m, slot, 0x068A);
    return true;
}

/* $2A:8537 — SA-1. Deux attaques qui se rencontrent lancent l'échange de coups (états $FF au sol, $FD en vol). */
bool sa1_blows_clash(hd_machine *m)
{
    if (hd_r8(m, PLAYER_1 + FT_FACING) == hd_r8(m, PLAYER_2 + FT_FACING))
        return false;
    sa1_boxes_world_1(m, BOX_ATTACK);
    sa1_boxes_world_2(m, BOX_ATTACK);
    if (!sa1_boxes_overlap(m) || blow_parried(m) || (hd_r8(m, I_FLAGS) & 0x10))
        return false;
    int flags = hd_r8(m, PLAYER_1 + FT_FLAGS_25) | hd_r8(m, PLAYER_2 + FT_FLAGS_25);
    int contacts = hd_r8(m, PLAYER_1 + FT_CONTACTS) | hd_r8(m, PLAYER_2 + FT_CONTACTS);
    if (!(flags & 0x80) || (contacts & 8) || (flags & 0x0C))
        return false;
    for (uint32_t i = 0; i < 16; i += 2)                    /* neutralise les premiers rectangles, puis compare sur 8 bits */
        hd_w8(m, I_BOXES_1 + i, 0xFF);
    if (!sa1_boxes_overlap_8(m))
        return false;
    int first = hd_r8(m, PLAYER_1 + FT_STATE), second = hd_r8(m, PLAYER_2 + FT_STATE);
    if (!hd_r8(m, I_FLIGHT)) {
        if (first >= 0x94 || second >= 0x94)
            return false;
        clash_state(m, PLAYER_1, 0xFF);
        hd_w8(m, PLAYER_1 + FT_STATE_TIME, 0x30);
        hd_w8(m, PLAYER_1 + 0x6C, 3);
        hd_w8(m, PLAYER_1 + 0x6E, 3);
        hd_w8(m, PLAYER_1 + 0x6F, 0x18);
        clash_state(m, PLAYER_2, 0xFF);
    } else {
        if (first < 0xC0 || first >= 0xC2 || second < 0xC0 || second >= 0xC2)
            return false;
        clash_state(m, PLAYER_1, 0xFD);
        clash_state(m, PLAYER_2, 0xFD);
        hd_w8(m, I_SOUND, 8);
    }
    hd_w8(m, PLAYER_1 + FT_CONTACTS, 0x70);
    hd_w8(m, PLAYER_2 + FT_CONTACTS, 0x70);
    return true;
}

/* $00:8DCC — SA-1, commande 10. Aucune collision pendant l'arrêt sur image qui suit un coup. */
void sa1_command_10_collisions(hd_machine *m)
{
    sa1_fighter_boxes(m, PLAYER_1);
    sa1_fighter_boxes(m, PLAYER_2);
    if (sa1_blows_clash(m))
        return;
    if (hd_r8(m, I_FREEZE_TIME)) {
        hd_add8(m, I_FREEZE_TIME, -1);
        return;
    }
    sa1_bodies_touch(m);
    sa1_reflectors_check(m);
    sa1_guards_check(m);
    sa1_hits_check(m);
}
