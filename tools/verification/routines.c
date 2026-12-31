/* Registre des routines reconstruites. Chaque adaptateur traduit la convention d'appel de l'original — registres, adresses
 * fixes en page directe — en arguments C. */
#include "routines.h"

#include "animation.h"
#include "camera.h"
#include "collisions.h"
#include "commands.h"
#include "compression.h"
#include "console.h"
#include "damage.h"
#include "entries.h"
#include "fight.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "hud.h"
#include "movement.h"
#include "objects.h"
#include "situation.h"
#include "sound.h"
#include "sprites.h"
#include "states.h"
#include "walk.h"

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

ON_X(fighter_draw_behind)
ON_X(fighter_attack_start)
ON_X(fighter_attack_end)
ON_X(fighter_guard_clear)
ON_X(fighter_beam_end)
ON_X(fighter_combo_reset)
ADAPT(fighter_can_chain) { carry(r, fighter_can_chain(m, r->x)); }
ON_X(fighter_counter_check)
ADAPT(fight_step_scripted) { carry(r, fight_step_scripted(m)); }
PLAIN(fighters_ki_check)
PLAIN(ko_check)
ON_X(fighter_situation)
ADAPT(animation_step)
{
    bool none = hd_r8(m, r->x + FT_STATE + 0u) == 0x30;
    uint16_t place = animation_step(m, r->x);
    r->y = none ? r->y : place;
    width_8(r);
}
ADAPT(fighter_animate) { fighter_animate(m, r->x); width_8(r); }

/* --- Coups reçus */

ON_X(fighter_hit_result)
ON_X(fighter_guard_result)
ON_X(hit_by_fighter)
ON_X(hit_by_object)
ADAPT(damage_apply_modifiers) { damage_apply_modifiers(m, r->x, (uint8_t)r->a); }
ADAPT(fighter_set_reaction) { fighter_set_reaction(m, r->x, (uint8_t)r->a); }
ADAPT(fighter_crouched) { carry(r, fighter_crouched(m, r->x)); }
ON_X(fighter_knocked_out)
ADAPT(direction_between)
{
    (void)r;
    hd_w8(m, 0x10, direction_between(m, hd_r16(m, 0x00), hd_r16(m, 0x02), hd_r16(m, 0x04), hd_r16(m, 0x06)));
}
ADAPT(direction_vector)
{
    (void)r;
    uint16_t x, y;
    direction_vector(m, hd_r8(m, 0x10), hd_r16(m, 0x00), &x, &y);
    hd_w16(m, 0x10, x);
    hd_w16(m, 0x12, y);
}

/* --- Manettes et manipulations */

ADAPT(fighter_input_pad) { fighter_input_pad(m, r->x, r->y); }
ADAPT(input_history_push_1) { (void)r; input_history_push(m, PLAYER_1); }
ADAPT(input_history_push_2) { (void)r; input_history_push(m, PLAYER_2); }
PLAIN(fighters_input)
ADAPT(input_history_back) { r->x = input_history_back(hd_r16(m, 0x1C), r->x); }
ADAPT(command_list_select)
{
    r->y = command_list_select(m, r->x);
    hd_w16(m, 0x00, hd_r16(m, r->x + FT_COMMAND_LIST + 0u));
    hd_w8(m, 0x02, 0x3D);
    width_8(r);
}
ADAPT(command_blocked_by_object) { carry(r, command_blocked_by_object(m, hd_r16(m, 0x1C), hd_r8(m, 0x06))); }
ADAPT(command_match) { carry(r, command_match(m, r->x)); }
ADAPT(command_follow_up) { carry(r, command_follow_up(m, r->x)); }
ADAPT(fighter_tapped_twice) { carry(r, fighter_tapped_twice(m, r->x)); width_8(r); }
ADAPT(fighter_try_charge) { carry(r, fighter_try_charge(m, r->x)); width_8(r); }
ADAPT(fighter_try_attack) { carry(r, fighter_try_attack(m, r->x)); }
ON_X(fighter_late_charge)
ON_X(fighter_late_command)
ON_X(fighter_freeze_step)

/* --- Sons */

ADAPT(sound_effect_queue) { sound_effect_queue(m, (uint8_t)r->a); }
ADAPT(music_queue) { music_queue(m, (uint8_t)r->a); }
ADAPT(music_play) { music_play(m, (uint8_t)r->a); }
ADAPT(voice_play) { voice_play(m, r->x, (uint8_t)r->a); }
ADAPT(fighter_sound) { fighter_sound(m, r->x, (uint8_t)r->a); }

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

/* --- Sprites */

static hd_sprite sprite_arguments(const hd_machine *m)
{
    return (hd_sprite){ hd_r24(m, 0x3000), hd_r8(m, 0x3003), hd_r16(m, 0x300F), hd_r16(m, 0x3014), hd_r16(m, 0x3012) };
}
ADAPT(sa1_sprite_composite)
{
    (void)r;
    hd_sprite sprite = sprite_arguments(m);
    sa1_sprite_composite(m, &sprite);
}
ADAPT(sa1_sprite_composite_top)
{
    (void)r;
    hd_sprite sprite = sprite_arguments(m);
    sa1_sprite_composite_top(m, &sprite);
}
PLAIN(sa1_command_02_hide_sprites)
PLAIN(sa1_command_03_draw_fight)
static void width_after_shadow(hd_regs *r, bool drawn) { r->p = (uint8_t)(drawn ? r->p | F_M : r->p & ~F_M); }
ADAPT(sa1_fighter_shadow) { width_after_shadow(r, sa1_fighter_shadow(m, r->x)); }
ADAPT(sa1_fighter_draw) { sa1_fighter_draw(m, r->x); }
ON_X(sa1_object_draw)

/* --- Conduite, états et trame */

ADAPT(fighter_speed) { r->a = fighter_speed(m, r->x, (uint8_t)r->a); }
ADAPT(fighter_try_guard) { carry(r, fighter_try_guard(m, r->x)); }
ON_X(fighter_try_walk)
ON_X(fighter_palette_cycle)
ADAPT(fighter_run_state) { fighter_run_state(m, r->x, r->y); }
ADAPT(state_try_attack) { carry(r, state_try_attack(m, r->x)); }
ON_X(state_rest)
ON_X(state_land)
ON_X(state_standing)
ON_X(state_walking)
ON_X(state_crouching)
ON_X(state_rising)
ON_X(state_jumping)
ON_X(fighter_graphics_load)
ON_X(fighter_graphics_update)
ADAPT(hud_ki_number) { hud_ki_number(m, r->x, r->y); }
ADAPT(hud_ki_bar) { hud_ki_bar(m, r->x, r->y); }
ADAPT(hud_ki_color) { hud_ki_color(m, r->x, r->y); }
PLAIN(hud_ki_update)
PLAIN(hud_ki_colors)
ADAPT(hud_recharge_number) { hud_recharge_number(m, r->x, r->y); }
PLAIN(hud_recharge_update)
PLAIN(objects_update)
PLAIN(fight_quit_check)
PLAIN(fight_step_play)
PLAIN(fight_step_dispatch)
/* Quand un mode est à lancer, l'original vide la pile et ne revient pas : ces appels-là ne peuvent pas être comparés. */
static void start_mode(hd_regs *r, int mode)
{
    if (mode == NO_MODE)
        return;
    r->a = (uint16_t)mode;
    r->pb = 0;
    r->pc = 0x92B7;                                /* mode_start */
}
ADAPT(fight_end_check) { start_mode(r, fight_end_check(m)); }
ADAPT(fight_frame) { start_mode(r, fight_frame(m)); }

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
    return !(a & 0x1F) && a >= 0 && a < 0xA0 && (b & 0x1F) == 0x10 && b >= 0 && b < 0xA0;
}
static bool a_player(int address) { return address == PLAYER_1 || address == PLAYER_2; }
static bool domain_player(const hd_machine *m, const hd_regs *r) { (void)r; return a_player(hd_r16(m, 0x1C)); }
static bool domain_player_x(const hd_machine *m, const hd_regs *r) { (void)m; return a_player(r->x); }
static bool domain_commands(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int first = hd_r16(m, G_HISTORY_1), second = hd_r16(m, G_HISTORY_2);
    return !((first | second) & 1) && first < 0x1E0 && second < 0x1E0 && hd_r16(m, G_WINDOW) - 1 < 240 &&
           hd_r16(m, G_WINDOW_WIDE) - 1 < 240 && hd_r16(m, G_CHARGE_TIME) - 1 < 240;
}
/* Le programme d'animation de l'état doit exister ; $41 vaut 0, ou bien le personnage plus 1. */
static bool domain_animation(const hd_machine *m, const hd_regs *r)
{
    int set = hd_r8(m, r->x + FT_ANIMATION_SET + 0u), state = hd_r8(m, r->x + FT_STATE + 0u);
    uint32_t table = hd_r24(m, 0x0188DE + (uint32_t)set * 3);
    return set <= 10 && hd_r8(m, PLAYER_1 + 1) == 0 && hd_r8(m, PLAYER_2 + 1) == 0 && hd_r16(m, table + (uint32_t)state * 2) >= 0x8000;
}
static bool domain_hit(const hd_machine *m, const hd_regs *r)
{
    if (hd_r16(m, r->x + FT_PALETTE + 0u) >= 400)   /* nombre de palettes du jeu */
        return false;
    int state = hd_r8(m, r->x + FT_HIT_STATE + 0u), number = hd_r8(m, r->x + FT_HIT_PHASE + 0u);
    if (hd_r8(m, r->x + FT_FLAGS_25 + 0u) & 4) {
        uint32_t numbers = 0x3D0000u | hd_r16(m, 0x3D9624 + (uint32_t)(state & 15) * 2);
        return (state & 15) <= 10 && hd_r16(m, numbers + (uint32_t)number * 2) >= 0x9624;
    }
    return routine_move_exists(m, hd_r8(m, fighter_opponent(r->x)), state);
}
static bool domain_hit_fighter(const hd_machine *m, const hd_regs *r) { return !(hd_r8(m, r->x + FT_FLAGS_25 + 0u) & 4) && domain_hit(m, r); }
static bool domain_hit_object(const hd_machine *m, const hd_regs *r) { return (hd_r8(m, r->x + FT_FLAGS_25 + 0u) & 4) && domain_hit(m, r); }
static bool domain_oam(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int next = hd_r16(m, I_OAM_NEXT), last = hd_r16(m, 0x3026);
    return next >= 0x3400 && next <= I_OAM_END && !(next & 3) && last >= 0x3400 && last <= I_OAM_END && !(last & 3);
}
static bool domain_object_draw(const hd_machine *m, const hd_regs *r);
/* La table des images est celle du personnage ($09:87D2), et l'image y a une adresse en ROM. */
static bool domain_draw(const hd_machine *m, const hd_regs *r)
{
    for (uint32_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        uint32_t images = hd_r24(m, 0x0987D2 + hd_r8(m, fighter) * 3u);
        uint32_t image = hd_r24(m, images + hd_r16(m, fighter + FT_IMAGE) * 3u);
        if (hd_r16(m, fighter + FT_IMAGE) >= 0x400 || hd_r24(m, fighter + FT_ANIMATIONS) != images || !(image & 0x8000) || image >= 0x400000)
            return false;
    }
    return domain_oam(m, r);
}
/* Le combat ne se termine pas pendant cet appel. */
static bool domain_shake(const hd_machine *m, const hd_regs *r);
static bool domain_fight_goes_on(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return hd_r8(m, 0x0506) != 1;
}
static bool domain_ki(const hd_machine *m, const hd_regs *r)
{
    (void)m;
    return r->x < 1000 && r->y >= 0x7000 && r->y < 0x7100;
}
static bool domain_ki_shown(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return hd_r16(m, PLAYER_1 + FT_KI_SHOWN) < 999 && hd_r16(m, PLAYER_2 + FT_KI_SHOWN) < 999;
}
/* Au-delà de 79 recharges, le numéro de tuile déborde. */
static bool domain_recharge(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return hd_r16(m, PLAYER_1 + 0x66) < 78 && hd_r16(m, PLAYER_2 + 0x66) < 78 && (r->x < 78 || r->x >= 0x3000);
}
/* Genres de chaque famille, d'après la longueur des tables de routines ($0F:B79F et suivantes). */
static bool domain_objects(const hd_machine *m, const hd_regs *r)
{
    static const uint8_t KINDS[] = { 10, 16, 7, 15, 6, 13, 22, 11, 24, 27, 39 };
    (void)r;
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
        int type = hd_r8(m, at);
        if ((type & 0x80) && ((type & 15) > 10 || hd_r8(m, at + OB_NUMBER) >= KINDS[type & 15]))
            return false;
    }
    return true;
}
static bool domain_speed(const hd_machine *m, const hd_regs *r) { return (r->x == PLAYER_1 || r->x == PLAYER_2) && !hd_r8(m, r->x + 1u); }
static bool domain_state(const hd_machine *m, const hd_regs *r)
{
    return domain_commands(m, r) && domain_animation(m, r);
}
/* La phase indexe parfois une table propre à l'état ; aucune animation n'en compte autant. */
static bool domain_run_state(const hd_machine *m, const hd_regs *r)
{
    return domain_state(m, r) && domain_hit(m, r) && hd_r16(m, r->x + FT_PHASE + 0u) < 0x40;
}
static bool domain_graphics(const hd_machine *m, const hd_regs *r)
{
    return hd_r16(m, r->x + FT_IMAGE + 0u) < 0x400 && hd_r24(m, r->x + 0x1Cu) == hd_r24(m, 0x0987F0 + hd_r8(m, r->x) * 3u) &&
           hd_r16(m, hd_r24(m, r->x + 0x1Cu) + hd_r16(m, r->x + FT_IMAGE + 0u) * 2u) < 4000;
}
static bool domain_frame(const hd_machine *m, const hd_regs *r)
{
    hd_regs first = *r, second = *r;
    first.x = PLAYER_1;
    second.x = PLAYER_2;
    return domain_run_state(m, &first) && domain_run_state(m, &second) && domain_draw(m, r) && domain_shake(m, r) &&
           domain_fight_goes_on(m, r) && domain_objects(m, r);
}
static bool domain_object_draw(const hd_machine *m, const hd_regs *r)
{
    uint32_t bank = 0x090000, numbers = bank | hd_r16(m, 0x09B258 + (hd_r8(m, r->x) & 15u) * 2);
    uint32_t images = bank | hd_r16(m, numbers + hd_r8(m, r->x + OB_NUMBER + 0u) * 2u);
    uint32_t image = hd_r24(m, images + hd_r8(m, r->x + OB_IMAGE + 0u) * 3u);
    return domain_oam(m, r) && (image & 0x8000) && image < 0x400000;
}
static bool domain_sprite(const hd_machine *m, const hd_regs *r)
{
    return !(hd_r8(m, 0x3002) & 0x40) && hd_r16(m, 0x3000) >= 0x8000 && hd_r16(m, 0x3000) < 0xF000 && domain_oam(m, r);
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
static void any_reaction(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_fighter(m, r, random);
    r->a = (uint16_t)((random >> 8) % 21);
}
static void any_sprite(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)r;
    uint32_t images = hd_r24(m, PLAYER_1 + FT_ANIMATIONS), image = hd_r24(m, images + (random & 63) * 3);
    hd_w16(m, 0x3000, (int)(image & 0xFFFF));
    hd_w8(m, 0x3002, (int)(image >> 16));
    hd_w8(m, 0x3003, (int)(random >> 8));
    hd_w16(m, 0x3012, (int)(random >> 16 & 0x1FF) - 0x80);
    hd_w16(m, 0x3014, (int)(random >> 20 & 0x1FF) - 0x80);
    hd_w16(m, I_OAM_NEXT, 0x3400);
}
/* Une fois sur deux, un effet de la famille 10 ou voisin occupe une place du combattant ou de l'autre. */
static void any_effect(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t KINDS[] = { 0x0D0A, 0x0E0A, 0x0E09, 0x0F09, 0x1009, 0x1109, 0x1209, 0x1309, 0x1409, 0x0C09 };
    any_fighter(m, r, random);
    if (random & 0x100)
        hd_w16(m, OBJECTS + (random >> 9) % 10 * OBJECT_SIZE, KINDS[(random >> 16) % 10] | 0x80);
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

    MAIN(0x0DD8D5, fighter_draw_behind, ""),
    MAIN(0x0DD8A2, fighter_attack_start, ""),
    MAIN(0x0DD8E9, fighter_attack_end, ""),
    MAIN(0x0DD8FA, fighter_guard_clear, ""),
    MAIN(0x0DE0A1, fighter_beam_end, ""),
    MAIN(0x2ABB9B, fighter_combo_reset, ""),
    MAIN(0x0DDC8B, fighter_can_chain, "c", SCRATCH({ 0x00, 0x14 })),
    MAIN(0x0DDCFB, fighter_counter_check, ""),
    MAIN(0x0DEA5D, fight_step_scripted, "c"),
    MAIN(0x0DEA72, fighters_ki_check, "Y"),
    MAIN(0x0DEA89, ko_check, "XY"),
    MAIN(0x0DF652, fighter_situation, "Y", SCRATCH({ 0x00, 0x14 })),
    MAIN(0x0185FD, animation_step, "", SCRATCH({ 0x00, 0x19 }), .domain = domain_animation),
    MAIN(0x018597, fighter_animate, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_run_state),

    MAIN(0x0DD05E, fighter_hit_result, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_hit),
    MAIN(0x0DCF33, fighter_guard_result, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_hit),
    MAIN(0x0DD189, hit_by_fighter, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_hit_fighter),
    MAIN(0x0DD1DA, hit_by_object, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_hit_object),
    MAIN(0x0DD12E, damage_apply_modifiers, "", SCRATCH({ 0x10, 0x11 }), .arguments = any_state),
    MAIN(0x0DD708, fighter_set_reaction, "Y", SCRATCH({ 0x00, 0x15 }), .arguments = any_reaction),
    MAIN(0x0DD7BA, fighter_crouched, "c", SCRATCH({ 0x00, 0x00 + 1 })),
    MAIN(0x0DD10C, fighter_knocked_out, "", .arguments = any_fighter),
    MAIN(0x0DD98A, direction_between, "X", SCRATCH({ 0x0C, 0x0F }, { 0x11, 0x15 })),
    MAIN(0x0DDB49, direction_vector, "XY", SCRATCH({ 0x02, 0x03 }, { 0x0A, 0x0F })),

    MAIN(0x0DF5E3, fighter_input_pad, "", SCRATCH({ 0x02, 0x04 })),
    MAIN(0x0DEDB2, input_history_push_1, "", .domain = domain_commands),
    MAIN(0x0DEDD5, input_history_push_2, "", .domain = domain_commands),
    MAIN(0x0DED07, fighters_input, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_commands),
    MAIN(0x0DF2CC, input_history_back, "", .exit = EXIT_RTS, .domain = domain_player),
    MAIN(0x0DF588, command_list_select, ""),
    MAIN(0x0DEF8D, command_blocked_by_object, "c", SCRATCH({ 0xDA, 0xDC }), .exit = EXIT_RTS, .domain = domain_player),
    MAIN(0x0DEDF8, command_match, "Yc", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_commands),
    MAIN(0x0DF085, command_follow_up, "Yc", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_commands),
    MAIN(0x0DFE5D, fighter_tapped_twice, "c", SCRATCH({ 0x00, 0x05 }), .exit = EXIT_RTS, .domain = domain_commands),
    MAIN(0x0DF983, fighter_try_charge, "Yc", .arguments = any_fighter),
    MAIN(0x0DFEC8, fighter_try_attack, "Yc", SCRATCH({ 0x00, 0x01 }), .arguments = any_fighter),
    MAIN(0x0DDCC2, fighter_late_charge, "Y"),
    MAIN(0x0DDCDF, fighter_late_command, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_commands),
    MAIN(0x0DDD39, fighter_freeze_step, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_commands),

    MAIN(0x00DE31, sound_effect_queue, "X"),
    MAIN(0x00DE6F, music_queue, "X", .arguments = any_state),
    MAIN(0x00DE5A, music_play, "X", SCRATCH({ 0x00, 0x01 }), .arguments = any_state),
    MAIN(0x00DE9F, voice_play, "XY", SCRATCH({ 0x00, 0x01 }), .domain = domain_player_x),
    MAIN(0x0DD82E, fighter_sound, ""),

    MAIN(0x0DC3BD, fighter_hover, "", SCRATCH({ 0x64, 0x65 })),
    MAIN(0x0DC40A, fighter_hover_step, ""),
    MAIN(0x0DC430, fighter_hover_slow, "", .arguments = any_fighter),
    MAIN(0x0DC4A1, fighters_distance, "Yc", SCRATCH({ 0x00, 0x01 }), .arguments = any_state),
    MAIN(0x0DC542, fighters_move, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, LZSS_SCRATCH), .wide = 1, .domain = domain_shake),
    MAIN(0x0DC61B, fighters_move_x, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCA55, fighters_move_y, "XY", SCRATCH({ 0x00, 0x0F }, LZSS_SCRATCH), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCB96, fighters_fly_y, "XY", SCRATCH({ 0x00, 0x1B }), .exit = EXIT_RTS),
    MAIN(0x0DCAD4, fighter_move_y, "Y", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCB47, fighter_landed, "c", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x0DCB79, fighter_landed_in_flight, "c"),
    MAIN(0x0DCA01, state_ignores_wall, "XYc", SCRATCH({ 0x10, 0x15 }), .exit = EXIT_RTS),

    MAIN(0x0DC4C1, fighter_speed, "A", SCRATCH({ 0x00, 0x03 }), .domain = domain_speed),
    MAIN(0x0DFD7A, fighter_try_guard, "Yc", .exit = EXIT_RTS),
    MAIN(0x0DF9BD, fighter_try_walk, "Y", SCRATCH({ 0x00, 0x05 }, { 0x64, 0x65 }), .domain = domain_state),
    MAIN(0x0DEC98, fighter_palette_cycle, "Y", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x0F8004, fighter_run_state, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_run_state),
    MAIN(0x0F9EB1, state_try_attack, "Yc", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_state),
    MAIN(0x0F9FA3, state_rest, "Y"),
    MAIN(0x0F9FB8, state_land, "Y"),
    MAIN(0x0F9E94, state_standing, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .exit = EXIT_PLP, .domain = domain_state),
    MAIN(0x0F9EC6, state_walking, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .exit = EXIT_PLP, .domain = domain_state),
    MAIN(0x0F9F35, state_crouching, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .exit = EXIT_PLP, .domain = domain_state),
    MAIN(0x0F9F4E, state_rising, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .exit = EXIT_PLP, .domain = domain_state),
    MAIN(0x0F9F60, state_jumping, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .exit = EXIT_PLP, .wide = 1, .domain = domain_state),

    MAIN(0x018382, fighter_graphics_load, "Y", SCRATCH({ 0x00, 0x05 }), .wide = 1, .domain = domain_graphics),
    MAIN(0x018369, fighter_graphics_update, "Y", SCRATCH({ 0x00, 0x05 }), .wide = 1, .domain = domain_graphics),
    MAIN(0x00C5FC, hud_ki_number, "", SCRATCH({ 0x00, 0x15 }), .wide = 1, .domain = domain_ki),
    MAIN(0x00C62D, hud_ki_bar, "XY", SCRATCH({ 0x00, 0x13 }), .wide = 1, .domain = domain_ki),
    MAIN(0x00C6DE, hud_ki_color, "X"),
    MAIN(0x00C57D, hud_ki_update, "XY", SCRATCH({ 0x00, 0x15 }), .wide = 1, .domain = domain_ki_shown),
    MAIN(0x00C5CE, hud_ki_colors, "XY"),
    MAIN(0x00C731, hud_recharge_number, "", SCRATCH({ 0x00, 0x0F }), .wide = 1, .domain = domain_recharge),
    MAIN(0x00C71C, hud_recharge_update, "XY", SCRATCH({ 0x00, 0x0F }), .wide = 1, .domain = domain_recharge),

    MAIN(0x0FB445, objects_update, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_objects),
    MAIN(0x0DC4E5, fight_quit_check, ""),
    MAIN(0x0E85E6, fight_step_play, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_frame),
    MAIN(0x0E836B, fight_step_dispatch, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_frame),
    MAIN(0x0DCEC5, fight_end_check, "XY", .domain = domain_fight_goes_on),
    MAIN(0x0E821C, fight_frame, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH, { 0x3000, 0x301F }), .wide = 1, .domain = domain_frame),

    MAIN(0x0DD905, object_free_slot, "Ac"),
    SA1(0x0DD905, object_free_slot, "Ac"),
    SA1(0x0DD932, object_effect_slot, "Ac", .arguments = any_effect),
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

    SA1(0x0084C2, sa1_sprite_composite, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .domain = domain_sprite),
    SA1(0x008F02, sa1_sprite_composite_top, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .domain = domain_sprite, .arguments = any_sprite),
    SA1(0x0080C4, sa1_command_02_hide_sprites, "XY", .exit = SA1_DONE, .domain = domain_oam),
    SA1(0x0080E8, sa1_command_03_draw_fight, "XYm", SCRATCH({ 0x3000, 0x301F }), .exit = SA1_DONE, .domain = domain_draw),
    SA1(0x008157, sa1_fighter_draw, "XYm", SCRATCH({ 0x3000, 0x301F }), .domain = domain_draw),
    SA1(0x008212, sa1_fighter_shadow, "XY", SCRATCH({ 0x3000, 0x301F }), .domain = domain_oam),
    SA1(0x00843F, sa1_object_draw, "XY", SCRATCH({ 0x3000, 0x301F }), .domain = domain_object_draw),

    MAIN(0x00A002, rotation_set, "X", SCRATCH({ 0x10, 0x10 }), .arguments = any_angle),
    MAIN(0x00BC94, background_scroll, "XY", SCRATCH({ 0x10, 0x10 }, { 0x64, 0x65 }), .wide = 1, .arguments = any_word_x),
    MAIN(0x00BC8C, background_scroll_unbounded, "XY", SCRATCH({ 0x10, 0x10 }, { 0x64, 0x65 }), .wide = 1, .arguments = any_word_x),
    MAIN(0x00BEF1, background_loop, "", SCRATCH({ 0x64, 0x65 })),
};
const int HD_ROUTINE_COUNT = sizeof HD_ROUTINES / sizeof *HD_ROUTINES;
