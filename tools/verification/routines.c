/* Registre des routines reconstruites. Chaque adaptateur traduit la convention d'appel de l'original — registres, adresses
 * fixes en page directe — en arguments C. */
#include "routines.h"

#include "camera.h"
#include "collisions.h"
#include "compression.h"
#include "console.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "movement.h"
#include "objects.h"

#define ADAPT(name) static void run_##name(hd_machine *m, hd_regs *r)
#define PLAIN(name) ADAPT(name) { (void)r; name(m); }
#define ON_X(name) ADAPT(name) { name(m, r->x); }

static void carry(hd_regs *r, bool set)
{
    r->p = (uint8_t)(set ? r->p | F_C : r->p & ~F_C);
}

static void width_8(hd_regs *r) { r->p |= F_M; }

/* --- Ressources */

ADAPT(lzss_decode) { lzss_decode(m, (uint32_t)(r->x & 0xFF) << 16 | r->a); }
PLAIN(sa1_command_07_lzss)
PLAIN(sa1_command_11_rle)
PLAIN(sa1_command_13_lz16)
ADAPT(multiply_8x16)
{
    (void)r;
    multiply_8x16(m, hd_r8(m, 0x02), hd_r16(m, 0x00));
}
ON_X(resource_entry)
ON_X(resource_load)
ON_X(palette_entry)
ADAPT(palette_load) { palette_load(m, r->x, r->y); }
ADAPT(move_data_find)
{
    (void)r;
    uint32_t found = move_data_find(m, hd_r8(m, 0x10), hd_r8(m, 0x12), hd_r8(m, 0x14));
    hd_w16(m, 0x00, (uint16_t)found);
    hd_w16(m, 0x02, 0x3D);
}

/* --- Combattants */

ADAPT(fighter_opponent)
{
    (void)m;
    r->a = r->y = fighter_opponent(r->x);
}
ON_X(fighter_stop)
ON_X(fighter_stop_speed)
ON_X(stun_gauge_recover)
ADAPT(fighter_palette_load) { fighter_palette_load(m, r->x, r->y); }
ADAPT(fighter_set_state) { fighter_set_state(m, r->x, (uint8_t)r->a); }
ADAPT(fighter_turn_check) { carry(r, fighter_turn_check(m, r->x, r->p & F_C)); }

/* --- Déplacements */

ADAPT(fighter_hover) { fighter_hover(m, r->x); width_8(r); }
ADAPT(fighter_hover_step) { fighter_hover_step(m, r->x); width_8(r); }
ADAPT(fighter_hover_slow) { fighter_hover_slow(m, r->x); width_8(r); }
ADAPT(fighters_distance)
{
    int distance = fighters_distance(m, r->x);
    carry(r, distance >= 0xFF || distance >= (r->a & 0xFF));
    width_8(r);
}
PLAIN(fighters_move)
PLAIN(fighters_move_x)
PLAIN(fighters_move_y)
PLAIN(fighters_fly_y)
ON_X(fighter_move_y)
ADAPT(fighter_landed) { carry(r, fighter_landed(m, r->x)); }
ADAPT(fighter_landed_in_flight) { carry(r, fighter_landed_in_flight(m, r->x)); }
ADAPT(state_ignores_wall) { carry(r, state_ignores_wall(m, r->x)); }

/* --- Caméra */

ADAPT(rotation_set) { rotation_set(m, (uint8_t)r->a, r->p & F_C); }
ADAPT(background_scroll) { background_scroll(m, (int16_t)r->x, 0); }
ADAPT(background_scroll_unbounded) { background_scroll(m, (int16_t)r->x, 0xFFFF); }
PLAIN(background_loop)

/* --- Objets */

ADAPT(object_free_slot)
{
    uint16_t slot = object_free_slot(m, r->x);
    carry(r, !slot);
    r->a = (r->x & 0x200) >> 5;
    r->y = slot ? slot : (uint16_t)(0x33A0 + ((r->x & 0x200) >> 5));
}
ADAPT(object_effect_slot)
{
    uint16_t slot = object_effect_slot(m, r->x);
    carry(r, !slot);
    r->a = (r->x & 0x200) >> 5;
    r->y = slot ? slot : (uint16_t)(0x33A0 + ((r->x & 0x200) >> 5));
}
ADAPT(object_owner)
{
    (void)m;
    r->y = object_owner(r->x);
}
ON_X(object_destroy)

/* --- Collisions */

ON_X(sa1_fighter_boxes)
ON_X(sa1_boxes_world_1)
ON_X(sa1_boxes_world_2)
ON_X(sa1_boxes_world_object)
ADAPT(sa1_boxes_overlap)
{
    bool touch = r->p & F_M ? sa1_boxes_overlap_8(m) : sa1_boxes_overlap(m);
    r->p = (uint8_t)(touch ? r->p | F_N : r->p & ~F_N);
}
ADAPT(sa1_bodies_touch) { sa1_bodies_touch(m); width_8(r); }
PLAIN(sa1_bodies_separate)
ADAPT(sa1_fighter_protected) { carry(r, sa1_fighter_protected(m, r->x)); }
ADAPT(sa1_guard_covers) { carry(r, sa1_guard_covers(m, r->x, r->y)); }
ADAPT(sa1_blows_clash) { carry(r, sa1_blows_clash(m)); width_8(r); }
PLAIN(sa1_reflectors_check)
ADAPT(sa1_guards_check) { sa1_guards_check(m); width_8(r); }
ADAPT(sa1_hits_check) { sa1_hits_check(m); width_8(r); }
ADAPT(sa1_objects_clash)
{
    (void)r;
    sa1_objects_clash(m, hd_r16(m, 0x30B4), hd_r16(m, 0x30B6));
}
ADAPT(sa1_hit_record) { sa1_hit_record(m, r->x, r->y); }
ADAPT(sa1_object_hit_record) { sa1_object_hit_record(m, r->x, r->y); }
ADAPT(sa1_guard_record) { sa1_guard_record(m, r->x, r->y); }
ADAPT(sa1_object_guard_record) { sa1_object_guard_record(m, r->x, r->y); }
ADAPT(sa1_spawn_hit_effect) { sa1_spawn_effect(m, r->y, 0x008A); }
ADAPT(sa1_spawn_guard_effect) { sa1_spawn_effect(m, r->y, 0x068A); }
ADAPT(sa1_fighter_set_state) { sa1_fighter_set_state(m, r->x, (uint8_t)r->a); }
PLAIN(sa1_command_10_collisions)

/* --- Entrées possibles */

/* Données compressées : en ROM, assez loin de la fin d'une banque, 8 Kio au plus. */
static bool domain_sa1_source(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    uint32_t source = hd_r24(m, 0x3000);
    return (source & 0x408000) == 0x8000 && (source & 0x7FFF) < 0x5C00 && hd_r16(m, source) <= 0x2000 && hd_r16(m, 0x3004) <= 0x0A00;
}
bool routine_move_exists(const hd_machine *m, int character, int state)
{
    if (character >= 10 || state < 0x90)
        return false;
    uint32_t states = 0x3D0000u | hd_r16(m, 0x3D8000 + (uint32_t)character * 2);
    return hd_r16(m, states + (uint32_t)(state - 0x90) * 2) >= 0x8000;
}
static bool domain_move(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return routine_move_exists(m, hd_r8(m, 0x10), hd_r8(m, 0x12));
}
static bool domain_attacker(const hd_machine *m, const hd_regs *r)
{
    return routine_move_exists(m, hd_r8(m, r->x), hd_r8(m, r->x + FT_STATE + 0u));
}
static bool domain_clash(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int a = hd_r16(m, 0x30B4) - OBJECTS, b = hd_r16(m, 0x30B6) - OBJECTS;
    return !(a & 0x1F) && a >= 0 && a < 0xA0 && (b & 0x1F) == 0x10 && b < 0xA0;
}
static bool domain_shake(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int shake = hd_r16(m, G_SHAKE);
    return !(shake & 0x8000) || ((shake - 1) >> 8 & 15) < 4;
}

/* --- Arguments au hasard */

static void any_fighter(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)m;
    r->x = random & 1 ? PLAYER_1 : PLAYER_2;
}
static void any_state(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_fighter(m, r, random);
    r->a = (uint16_t)(random >> 8);
}
static void any_word_x(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)m;
    r->x = (uint16_t)(random & 0x10000 ? random : (random & 0x1F) - 16);
}
static void any_angle(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)m;
    r->a = (uint16_t)random;
    r->p = (uint8_t)((r->p & ~F_C) | (int)(random >> 16 & 1));
}
static void any_sa1_source(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)r;
    hd_w16(m, 0x3000, (int)(random & 0x7FFF) | 0x8000);
    hd_w16(m, 0x3002, (int)(random >> 16 & 0x3F));
    hd_w16(m, 0x3004, random >> 24 & 1 ? 0 : 0x0A00);
}

#define ROUTINE(processor, at, function, ...) \
    { .cpu = processor, .address = at, .name = #function, .run = run_##function, __VA_ARGS__ } /* suit : outputs */
#define MAIN(...) ROUTINE(CPU_MAIN, __VA_ARGS__)
#define SA1(...) ROUTINE(CPU_SA1, __VA_ARGS__)
#define SCRATCH(...) .scratch = { __VA_ARGS__ }
#define LZSS_SCRATCH { 0xBD, 0xC4 }
#define SA1_DONE 0x80BA            /* fin commune des commandes du SA-1 */

const hd_routine HD_ROUTINES[] = {
    MAIN(0x00D7C8, lzss_decode, "XY", SCRATCH(LZSS_SCRATCH), .wide = 1),
    SA1(0x008A68, sa1_command_07_lzss, "XY", SCRATCH({ 0x302A, 0x3033 }), .exit = SA1_DONE, .domain = domain_sa1_source, .arguments = any_sa1_source),
    SA1(0x008E01, sa1_command_11_rle, "XY", SCRATCH({ 0x3003, 0x3005 }), .exit = SA1_DONE, .domain = domain_sa1_source, .arguments = any_sa1_source),
    SA1(0x008E5A, sa1_command_13_lz16, "XY", SCRATCH({ 0x3006, 0x3009 }), .exit = SA1_DONE, .domain = domain_sa1_source),
    MAIN(0x00995B, multiply_8x16, "Y"),
    MAIN(0x00B265, resource_entry, "XY"),
    MAIN(0x00B2AB, resource_load, "XY", SCRATCH(LZSS_SCRATCH), .wide = 1),
    MAIN(0x00B2D6, palette_entry, "XY"),
    MAIN(0x00B2FC, palette_load, "XY", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x0DD7E5, move_data_find, "", .domain = domain_move),

    MAIN(0x0DD7DB, fighter_opponent, "Aczn"),
    MAIN(0x0DD7A0, fighter_stop, "A"),
    MAIN(0x0DD7B1, fighter_stop_speed, "A"),
    MAIN(0x0DD78A, stun_gauge_recover, ""),
    MAIN(0x018316, fighter_palette_load, "Y", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x018518, fighter_set_state, "", .arguments = any_state),
    MAIN(0x0DC455, fighter_turn_check, "Yc", .arguments = any_angle),

    MAIN(0x0DC3BD, fighter_hover, "", SCRATCH({ 0x64, 0x65 })),
    MAIN(0x0DC40A, fighter_hover_step, ""),
    MAIN(0x0DC430, fighter_hover_slow, "", .arguments = any_fighter),
    MAIN(0x0DC4A1, fighters_distance, "Yc", SCRATCH({ 0x00, 0x01 }), .arguments = any_state),
    MAIN(0x0DC542, fighters_move, "XY", SCRATCH({ 0x00, 0x1D }, { 0x64, 0x65 }, LZSS_SCRATCH), .wide = 1, .domain = domain_shake),
    MAIN(0x0DC61B, fighters_move_x, "XY", SCRATCH({ 0x00, 0x1D }, { 0x64, 0x65 }), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCA55, fighters_move_y, "XY", SCRATCH({ 0x00, 0x0F }, LZSS_SCRATCH), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCB96, fighters_fly_y, "XY", SCRATCH({ 0x00, 0x1D }), .exit = EXIT_RTS),
    MAIN(0x0DCAD4, fighter_move_y, "Y", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCB47, fighter_landed, "c", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x0DCB79, fighter_landed_in_flight, "c"),
    MAIN(0x0DCA01, state_ignores_wall, "XYc", SCRATCH({ 0x10, 0x15 }), .exit = EXIT_RTS),

    MAIN(0x0DD905, object_free_slot, "Ac"),
    SA1(0x0DD905, object_free_slot, "Ac"),
    SA1(0x0DD932, object_effect_slot, "Ac"),
    MAIN(0x0FB613, object_owner, ""),
    SA1(0x0FB613, object_owner, ""),
    MAIN(0x0FB4ED, object_destroy, "", SCRATCH({ 0x00, 0x03 })),
    SA1(0x0FB4ED, object_destroy, "", SCRATCH({ 0x3000, 0x3003 })),

    SA1(0x2A8004, sa1_fighter_boxes, "Y", SCRATCH({ 0x3000, 0x3003 }, { 0x300E, 0x3019 })),
    SA1(0x2A87DE, sa1_boxes_world_1, "", .exit = EXIT_RTS),
    SA1(0x2A886A, sa1_boxes_world_2, "", .exit = EXIT_RTS),
    SA1(0x2A88F6, sa1_boxes_world_object, "Y", SCRATCH({ 0x3000, 0x3007 }), .exit = EXIT_RTS),
    SA1(0x2A89D0, sa1_boxes_overlap, "Yn", SCRATCH({ 0x3019, 0x301F }), .exit = EXIT_RTS),
    SA1(0x2A80ED, sa1_bodies_touch, "XY", SCRATCH({ 0x3000, 0x301F })),
    SA1(0x2A8A66, sa1_bodies_separate, "", SCRATCH({ 0x3000, 0x3005 }), .exit = EXIT_RTS),
    SA1(0x2A8B92, sa1_fighter_protected, "Yc", .exit = EXIT_RTS),
    SA1(0x2A84B4, sa1_guard_covers, "Yc", SCRATCH({ 0x3000, 0x3003 }, { 0x3010, 0x3015 }), .exit = EXIT_RTS, .domain = domain_attacker),
    SA1(0x2A8537, sa1_blows_clash, "XYc", SCRATCH({ 0x3000, 0x301F })),
    SA1(0x2A8703, sa1_reflectors_check, "XY", SCRATCH({ 0x3000, 0x301F })),
    SA1(0x2A8353, sa1_guards_check, "XY", SCRATCH({ 0x3000, 0x301F })),
    SA1(0x2A811E, sa1_hits_check, "XY", SCRATCH({ 0x3000, 0x301F })),
    SA1(0x2A8C4A, sa1_objects_clash, "", SCRATCH({ 0x3000, 0x3003 }), .domain = domain_clash),
    SA1(0x2A8BFE, sa1_hit_record, ""),
    SA1(0x2A8C2F, sa1_object_hit_record, "XY", SCRATCH({ 0x3000, 0x3003 })),
    SA1(0x2A8D03, sa1_guard_record, ""),
    SA1(0x2A8D22, sa1_object_guard_record, "XY", SCRATCH({ 0x3000, 0x3003 })),
    SA1(0x2A8D45, sa1_spawn_hit_effect, ""),
    SA1(0x2A8DE2, sa1_spawn_guard_effect, ""),
    SA1(0x018518, sa1_fighter_set_state, "", .arguments = any_state),
    SA1(0x008DCC, sa1_command_10_collisions, "XY", SCRATCH({ 0x3000, 0x301F }), .exit = SA1_DONE),

    MAIN(0x00A002, rotation_set, "X", SCRATCH({ 0x10, 0x10 }), .arguments = any_angle),
    MAIN(0x00BC94, background_scroll, "XY", SCRATCH({ 0x10, 0x10 }, { 0x64, 0x65 }), .wide = 1, .arguments = any_word_x),
    MAIN(0x00BC8C, background_scroll_unbounded, "XY", SCRATCH({ 0x10, 0x10 }, { 0x64, 0x65 }), .wide = 1, .arguments = any_word_x),
    MAIN(0x00BEF1, background_loop, "", SCRATCH({ 0x64, 0x65 })),
};
const int HD_ROUTINE_COUNT = sizeof HD_ROUTINES / sizeof *HD_ROUTINES;
