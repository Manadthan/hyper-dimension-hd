/* Registre des routines reconstruites. Chaque adaptateur traduit la convention d'appel de l'original — registres, adresses
 * fixes en page directe — en arguments C. */
#include "routines.h"

#include "animation.h"
#include "beams.h"
#include "camera.h"
#include "collisions.h"
#include "characters.h"
#include "commands.h"
#include "computer.h"
#include "compression.h"
#include "console.h"
#include "damage.h"
#include "dialogue.h"
#include "display.h"
#include "entries.h"
#include "fight.h"
#include "fight_start.h"
#include "fight_steps.h"
#include "fighter.h"
#include "frame.h"
#include "game.h"
#include "graphics.h"
#include "hud.h"
#include "matrix.h"
#include "menu.h"
#include "menus.h"
#include "modes.h"
#include "movement.h"
#include "object_hits.h"
#include "object_table.h"
#include "object_tools.h"
#include "objects.h"
#include "options.h"
#include "palettes.h"
#include "quote.h"
#include "reactions.h"
#include "scenes.h"
#include "select.h"
#include "settings.h"
#include "situation.h"
#include "sound.h"
#include "sprites.h"
#include "stage.h"
#include "story.h"
#include "stage_change.h"
#include "startup.h"
#include "states.h"
#include "techniques.h"
#include "text_map.h"
#include "test_menu.h"
#include "title.h"
#include "tournament.h"
#include "walk.h"
#include "zoom.h"

#define ADAPT(name) static void run_##name(hd_machine *m, hd_regs *r)
#define PLAIN(name) ADAPT(name) { (void)r; name(m); }
#define ON_X(name) ADAPT(name) { name(m, r->x); }

static void carry(hd_regs *r, bool set)
{
    r->p = (uint8_t)(set ? r->p | F_C : r->p & ~F_C);
}

static void width_8(hd_regs *r) { r->p |= F_M; }
static void width_16(hd_regs *r) { r->p = (uint8_t)(r->p & ~F_M); }

/* --- Ressources */

ADAPT(lzss_decode) { lzss_decode(m, (uint32_t)(r->x & 0xFF) << 16 | r->a); }
PLAIN(sa1_command_07_lzss)
PLAIN(sa1_command_09_bitmap)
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
ADAPT(sa1_object_consequence) { sa1_object_consequence(m, r->x, r->y); }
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
    return (hd_sprite){ hd_r24(m, 0x3000), hd_r8(m, 0x3003), hd_r16(m, 0x300F), hd_r16(m, 0x3014), hd_r16(m, 0x3012), 0 };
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
PLAIN(sa1_command_04_matrix)
PLAIN(sa1_command_12_matrix_single)
PLAIN(sa1_command_14_beams)
PLAIN(sa1_beam_windows)
ON_X(sa1_beam_flare)
ON_X(sa1_beam_disc)
ON_X(sa1_beam_band)
ON_X(sa1_beam_cone)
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
ON_X(state_idle)
ON_X(state_beam_follow)
ON_X(state_guarding)
ON_X(state_guarding_crouched)
ON_X(state_guard_start)
ON_X(state_guard_crouched_start)
ON_X(state_jump_start)
ON_X(state_hit)
ON_X(state_hit_crouched)
ON_X(state_knocked_back)
ON_X(state_knocked_back_6)
ON_X(state_falling)
ON_X(state_thrown_spinning)
ON_X(state_thrown)
ON_X(state_knocked_down)
ON_X(state_knocked_down_6)
ON_X(state_getting_up)
ON_X(state_blinking)
ON_X(state_released)
ON_X(state_landing)
ON_X(state_stunned_flying)
ON_X(state_stunned)
ON_X(state_turning)
ON_X(state_dive)
ON_X(state_dive_end)
ON_X(state_shaken)
ON_X(state_absorbed)
ON_X(state_acting)
ON_X(state_sinking_dead)
ON_X(state_sinking)
ON_X(state_hit_flying)
ON_X(state_ending)
ON_X(state_ending_crouched)
ON_X(state_duel_attacker)
ON_X(state_duel_move_up)
ON_X(state_duel_move_down)
ON_X(state_duel_defender)
ON_X(state_duel_deflect)
ON_X(state_duel_struck)
ON_X(state_duel_blasted)
ON_X(state_duel_dodge)
ON_X(state_duel_start)
ON_X(state_duel_over)
ON_X(state_duel_approach)
ON_X(state_clash)
ON_X(state_reload)
ON_X(state_round_over)
ON_X(state_victory)
ON_X(state_ending_jump)
ON_X(object_dust)
ON_X(fighter_down)
ON_X(fighter_bounce)
ON_X(fighter_friction)
ON_X(fighter_charge)
ON_X(fighter_charge_palette)
ON_X(state_rest_crouched)
ON_X(ko_fade)
ON_X(fighter_extra_restore)
/* Outils des techniques */
static void find(hd_regs *r, uint16_t slot)
{
    carry(r, slot != 0);
    r->y = slot ? slot : (uint16_t)(0x33A0 + ((r->x & 0x200) >> 5));
}
ON_X(fighter_hit_palette_end)
ADAPT(fighter_hit_palette_end_on_y) { fighter_hit_palette_end(m, r->y); }
ON_X(fighter_ignore_hit)
ON_X(fighter_technique_palette)
ON_X(fighter_technique_graphics)
ADAPT(fighter_body_palette_load) { fighter_body_palette_load(m, r->x, r->a); }
ON_X(fighter_jump_attack_count)
ON_X(fighter_leap_to_opponent)
ADAPT(fighter_hold_opponent) { fighter_hold_opponent(m, r->x, hd_r24(m, 0x00)); }
ADAPT(fighter_carry_opponent) { fighter_carry_opponent(m, r->x, hd_r24(m, 0x00)); }
ADAPT(fighter_pose_opponent) { fighter_pose_opponent(m, r->x, hd_r24(m, 0x00)); }
ADAPT(fighter_pose_opponent_first) { fighter_pose_opponent_first(m, r->x, hd_r24(m, 0x00)); }
ADAPT(object_of_kind)
{
    find(r, object_of_kind(m, r->x, r->y & 0xFF0F));
    r->p ^= F_C;
}
ADAPT(object_1506) { find(r, object_of_kind(m, r->x, 0x1506)); }
ADAPT(object_0403) { find(r, object_of_kind(m, r->x, 0x0403)); }
ADAPT(object_0C05) { find(r, object_of_kind(m, r->x, 0x0C05)); }
ADAPT(object_0F08_to_1108) { find(r, object_of_kinds(m, r->x, 0x0F08, 0x1108)); }
ADAPT(object_1208_to_1308) { find(r, object_of_kinds(m, r->x, 0x1208, 0x1308)); }
ADAPT(object_0204) { r->y = object_of_kind_or_end(m, r->x, 0x0204); }
ADAPT(object_0404) { r->y = object_of_kind_or_end(m, r->x, 0x0404); }
ADAPT(object_shield)
{
    uint16_t slot = object_shield(m, r->x);
    carry(r, !slot);
    r->y = slot ? slot : (uint16_t)(0x3340 + ((r->x & 0x200) >> 5));
}
ADAPT(beam_place)
{
    beam_place(m, r->x, r->y);
    r->y = (uint16_t)beam_of(r->x);
}
ADAPT(beam_widen) { beam_widen(m, r->x, r->a); }
ADAPT(beam_grow) { carry(r, beam_grow(m, r->x)); }
ADAPT(beam_shrink) { carry(r, beam_shrink(m, r->x)); }
ADAPT(beam_narrow) { carry(r, beam_narrow(m, r->x)); }
ON_X(screen_beam_start)
ADAPT(screen_beam_grow) { carry(r, screen_beam_grow(m, r->x)); }
ON_X(screen_sparks)

ADAPT(piccolo_state_ba) { piccolo_state_ba(m, r->x, r->y); }
ADAPT(piccolo_state_d3) { piccolo_state_d3(m, r->x, r->y); }
#define CHARACTER_ADAPT(at, function) static void run_##at(hd_machine *m, hd_regs *r) { function(m, r->x); }
HD_CHARACTER_STATES(CHARACTER_ADAPT)
HD_OBJECT_ROUTINES(CHARACTER_ADAPT)
ON_X(object_move) ON_X(object_flicker_move) ON_X(object_fall) ON_X(object_waver) ON_X(object_keep_on_screen) ON_X(object_place_beside)
ON_X(object_place_around) ON_X(object_blink) ON_X(object_image_from_frame) ON_X(object_alternate_12) ON_X(object_cycle_3)
ON_X(object_cycle_4) ON_X(object_palette_smoke) ON_X(object_palette_blink) ON_X(object_palette_alternate) ON_X(object_sound)
ON_X(fighter_enter_duel_end)
PLAIN(random_step)
ADAPT(object_target) { (void)m; r->y = object_target(r->x); }
ADAPT(object_owner_left) { r->p = (uint8_t)((r->p & ~F_C) | (object_owner_left(m, r->x, (uint8_t)r->a) ? F_C : 0)); r->y = object_owner(r->x); }
ADAPT(object_head_present) { r->p = (uint8_t)((r->p & ~F_C) | (object_head_present(m, r->x) ? F_C : 0)); }
ADAPT(object_target_place)
{
    uint16_t x = hd_r16(m, 0x00), y = hd_r16(m, 0x02);
    object_target_place(m, r->x, &x, &y);
    hd_w16(m, 0x00, x);
    hd_w16(m, 0x02, y);
}
ADAPT(object_cycle_5) { object_cycle_image(m, r->x, 5); }
ADAPT(object_cycle_6) { object_cycle_image(m, r->x, 6); }
ADAPT(object_palette_cycle_1) { object_palette_cycle(m, r->x, 0x0FBAAC); }
ADAPT(object_palette_cycle_2) { object_palette_cycle(m, r->x, 0x0FBF9A); }
ADAPT(object_palette_cycle_5) { object_palette_cycle(m, r->x, 0x0FCA97); }
ADAPT(object_beam_stretch) { object_beam_stretch(m, r->x, hd_r8(m, 0x00)); }
ADAPT(object_beam_stretch_from) { object_beam_stretch_from(m, r->x, hd_r8(m, 0x00), hd_r16(m, 0x02)); }
ADAPT(object_beam_follow) { object_beam_follow(m, r->x, hd_r8(m, 0x00)); }
ADAPT(object_follow_begin) { r->y = object_follow_begin(m, r->x); }
ADAPT(object_follow_end) { object_follow_end(m, r->x, r->y); }
ADAPT(state_carried) { state_carried(m, r->x, r->y); }
ADAPT(object_spawn_on_screen) { (void)r; object_spawn_on_screen(m, (uint8_t)r->a); }
ADAPT(fighter_extra_graphics_load) { fighter_extra_graphics_load(m, r->x, r->a, r->y); }
ADAPT(fighter_extra_palette_load) { fighter_extra_palette_load(m, r->x, r->a); }
ADAPT(fighter_palette_flash) { fighter_palette_flash(m, r->x, r->a, r->y); }
ADAPT(fighter_scripted_damage)
{
    hd_scripted_hit hit = { hd_r16(m, 0x00), hd_r16(m, 0x02), hd_r16(m, 0x04), hd_r16(m, 0x06), hd_r16(m, 0x08), hd_r16(m, 0x0A) };
    r->y = fighter_scripted_damage(m, r->x, &hit);
}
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

/* --- Interruption d'affichage, modes, démarrage */

/* Le S-CPU attend, pile vide, dans la boucle du mode en cours. */
static void wait_in_mode(const hd_machine *m, hd_regs *r)
{
    uint32_t loop = console_main_loop(hd_r8(m, G_FRAME_MODE));
    r->pc = (uint16_t)loop;
    r->pb = (uint8_t)(loop >> 16);
    r->s = 0x1FFE;
    width_8(r);
}
ADAPT(frame_interrupt)
{
    frame_interrupt(m);
    wait_in_mode(m, r);
}
ADAPT(mode_start)
{
    mode_start(m, (uint8_t)r->a);
    wait_in_mode(m, r);
}
ADAPT(game_boot)
{
    game_boot(m);
    wait_in_mode(m, r);
}
ADAPT(mode_frame) { start_mode(r, mode_frame(m)); }
PLAIN(pads_read)
PLAIN(game_variables_init)
PLAIN(sa1_reset)
PLAIN(nmi_disable)
PLAIN(display_off)
PLAIN(display_reset)
PLAIN(scroll_send)
PLAIN(scroll_reset)
PLAIN(palettes_clear)
PLAIN(sprites_finish)
PLAIN(sound_queues_clear)
PLAIN(fighters_draw)
static hd_sprite sprite_asked(const hd_machine *m)
{
    return (hd_sprite){ .image = hd_r24(m, 0x00), .flags = hd_r8(m, 0x03), .tiles = hd_r16(m, 0x0F), .y = hd_r16(m, 0x12), .x = hd_r16(m, 0x14) };
}
ADAPT(sprite_draw)
{
    (void)r;
    hd_sprite sprite = sprite_asked(m);
    sprite_draw(m, &sprite);
}
ADAPT(sprite_draw_top)
{
    hd_sprite sprite = sprite_asked(m);
    sprite_draw_top(m, &sprite);
    width_8(r);
}

/* --- Palettes, textes et cartes des menus */

ADAPT(palettes_keep) { palettes_keep(m, r->x, r->y); width_8(r); }
ADAPT(palettes_scale) { palettes_scale(m, r->x, hd_r16(m, 0x00), (uint8_t)(r->a >> 8)); width_8(r); }
static void step_if(hd_machine *m, hd_regs *r, bool over)
{
    if (over)
        step_next(m);
    width_8(r);
}
ADAPT(palettes_fade_in) { step_if(m, r, palettes_fade_in(m, r->x, r->y)); }
ADAPT(palettes_fade_out) { step_if(m, r, palettes_fade_out(m, r->x, r->y)); }
PLAIN(palette_scripts_step)
ADAPT(map_upload) { map_upload(m, r->x, r->y); }
ADAPT(map_clear) { map_clear(m, r->x, r->y); }
ADAPT(text_draw) { text_draw(m, hd_r24(m, 0x00), r->x); }
ADAPT(text_draw_line) { text_draw_line(m, hd_r24(m, 0x00), r->x); }
ADAPT(tile16_write) { tile16_write(m, r->x, r->a); }
ADAPT(tile16_place) { tile16_place(m, r->x, r->a); }
ADAPT(line_color) { line_color(m, hd_r8(m, 0x00), hd_r16(m, 0x0A)); width_8(r); }
ADAPT(line_color_lit) { line_color(m, hd_r8(m, 0x00), TEXT_LIT); width_8(r); }
ADAPT(decimal_split_byte) { (void)r; decimal_split(m, hd_r8(m, 0x00)); }
ADAPT(decimal_split) { (void)r; decimal_split(m, hd_r16(m, 0x00)); }
ADAPT(digits_draw) { digits_draw(m, r->x, hd_r8(m, 0x08)); width_8(r); }
ADAPT(map_block_copy) { map_block_copy(m, hd_r16(m, 0x10), hd_r16(m, 0x13)); width_16(r); }
ADAPT(map_block_darken) { map_block_add(m, hd_r16(m, 0x10), -0x0800); width_16(r); }
ADAPT(map_block_restore) { map_block_add(m, hd_r16(m, 0x10), 0x0800); width_16(r); }

/* --- Menus */

#define MENU(name) ADAPT(name) { name(m); width_8(r); }
#define FRAME(name) ADAPT(name) { start_mode(r, name(m)); }
#define FOR_PLAYER(name, player) ADAPT(name##_##player) { name(m, player); width_8(r); }
#define BOTH(name) FOR_PLAYER(name, 0) FOR_PLAYER(name, 1)

MENU(light_up)
MENU(light_down)
PLAIN(mosaic_grow)
PLAIN(mosaic_shrink)
PLAIN(title_setup)
PLAIN(menu_lines_send)
MENU(menu_text_draw)
MENU(title_logo_draw)
MENU(menu_line_show)
MENU(sides_line_show)
FRAME(title_frame)
PLAIN(option_sound)
PLAIN(option_stage_color)
PLAIN(option_rush_battle)
PLAIN(option_knock_away)
PLAIN(option_effect)
PLAIN(option_music)
PLAIN(options_change)
MENU(options_draw)
MENU(options_line_show)
PLAIN(intro_setup)
MENU(intro_disc_start)
MENU(intro_wind_step)
FRAME(intro_frame)
#define BALL(number) ADAPT(intro_ball_step_##number) { intro_ball_step(m, number); width_8(r); }
BALL(0) BALL(1) BALL(2) BALL(3) BALL(4) BALL(5) BALL(6)
static void answer_repeat(hd_regs *r, bool now)
{
    r->y = now ? 0xFFFF : 0;
    r->p = (uint8_t)((r->p & ~(F_Z | F_N)) | (now ? F_N : F_Z));
}
ADAPT(button_repeats_0) { answer_repeat(r, button_repeats(m, 0, r->y)); }
ADAPT(button_repeats_1) { answer_repeat(r, button_repeats(m, 1, r->y)); }
ADAPT(right_repeats_0) { answer_repeat(r, direction_repeats(m, 0, BUTTON_RIGHT)); }
ADAPT(left_repeats_0) { answer_repeat(r, direction_repeats(m, 0, BUTTON_LEFT)); }
ADAPT(right_repeats_1) { answer_repeat(r, direction_repeats(m, 1, BUTTON_RIGHT)); }
ADAPT(left_repeats_1) { answer_repeat(r, direction_repeats(m, 1, BUTTON_LEFT)); }
ADAPT(test_setup) { test_setup(m); wait_in_mode(m, r); }
FRAME(test_frame)
PLAIN(test_page_values)
PLAIN(line_next)
PLAIN(line_find)
PLAIN(line_previous)
ADAPT(line_light) { (void)r; line_light(m, 0); }
ADAPT(line_dim) { (void)r; line_light(m, hd_r16(m, G_TEXT_COLOR)); }
ADAPT(value_choose) { uint8_t value = value_choose(m, (uint8_t)r->a, (uint8_t)r->x); r->a = (uint16_t)((r->a & 0xFF00) | value); }
ADAPT(switch_choose) { uint8_t value = switch_choose(m, (uint8_t)r->a); r->a = (uint16_t)((r->a & 0xFF00) | value); }
ADAPT(resource_show) { resource_show(m, r->x, r->y); }
ADAPT(hex_digit_draw) { hex_digit_draw(m, r->x, (uint8_t)r->a); }
ADAPT(hex_byte_draw) { hex_byte_draw(m, r->x, (uint8_t)r->a); }
ADAPT(label_draw) { label_draw(m, r->x, (uint8_t)r->a); }
PLAIN(test_stage_scroll)
FRAME(test_line_run)
PLAIN(test_stage_show)
PLAIN(test_fighters_show)
PLAIN(test_mode_show)
PLAIN(test_switch_1_show)
PLAIN(test_switch_2_show)
PLAIN(test_resource_show)
PLAIN(test_palette_show)
PLAIN(test_music_show)
PLAIN(test_sound_show)
PLAIN(test_tiles_map)
PLAIN(upload_buffer_send)
MENU(settings_send)
MENU(settings_draw)
MENU(settings_page_draw)
MENU(settings_line_show)
MENU(settings_change)
MENU(setting_ki)
MENU(setting_attack)
MENU(setting_defense)
MENU(setting_level)
MENU(setting_music)
PLAIN(select_setup)
BOTH(cursor_step)
BOTH(cursor_draw)
BOTH(portrait_name_draw)
BOTH(portrait_tiles_send)
BOTH(portrait_palette_load)
BOTH(spotlight_draw)
PLAIN(cursors_draw)
PLAIN(portraits_update)
MENU(portraits_clear)
MENU(select_time_step)
MENU(hourglass_step)
MENU(hourglass_sand_draw)
MENU(choices_apply)
PLAIN(stage_choose)
PLAIN(stage_cursor_show)
PLAIN(presentation_step)
FRAME(select_frame)
MENU(light_raise)
MENU(light_lower)
MENU(step_wait)
PLAIN(backdrop_start)

MENU(line_map_send)
MENU(dialogue_page_send)
PLAIN(dialogue_page_clear)
PLAIN(dialogue_font_load)
MENU(dialogue_advance)
MENU(dialogue_step)
MENU(dialogue_arrow_draw)
ADAPT(dialogue_box_draw) { dialogue_box_draw(m, r->a & 31u); }
ADAPT(dialogue_tiles_draw) { dialogue_tiles_draw(m, r->y, r->x); }
ADAPT(dialogue_glyph_draw) { dialogue_glyph_draw(m, r->x, hd_r16(m, 0x02)); }
ADAPT(dialogue_code) { hd_w16(m, 0x06, dialogue_code(m)); width_8(r); }
ADAPT(dialogue_code_apply) { dialogue_code_apply(m, hd_r16(m, 0x06)); width_8(r); }

PLAIN(entry_setup)
FRAME(entry_frame)
PLAIN(portraits_load)
ADAPT(entrant_frame_draw) { entrant_frame_draw(m, hd_r16(m, 0x10), hd_r16(m, 0x00)); width_8(r); }
ADAPT(entrant_name_draw) { entrant_name_draw(m, hd_r16(m, 0x00)); width_8(r); }
MENU(entrants_map_send)
MENU(entrant_tiles_send)
MENU(entrant_palette_load)
ADAPT(entrant_face_draw) { entrant_face_draw(m, hd_r8(m, T_CURRENT)); width_8(r); }
MENU(entrant_step)
MENU(entrant_cursor_draw)
MENU(entrants_labels_draw)
ADAPT(entrant_label_draw) { entrant_label_draw(m, r->a & 15u, r->a & 0x80); width_8(r); }
PLAIN(table_setup)
FRAME(table_frame)
MENU(match_prepare)
MENU(match_text_draw)
MENU(match_lines_draw)
MENU(match_wait)
ADAPT(number_place) { number_place(m, r->x, r->a & 0x7Fu, r->a & 0x80); width_8(r); }
#define LINE(match) \
    ADAPT(match_line_draw_##match) { match_line_draw(m, match); width_16(r); } \
    ADAPT(match_line_at_##match) \
    { \
        line_point point = match_line_at(m, match, hd_r16(m, T_LINE)); \
        hd_w16(m, 0x00, point.tile); \
        r->a = point.cell; \
        width_16(r); \
    }
LINE(1) LINE(2) LINE(3) LINE(4) LINE(5) LINE(6)
ADAPT(match_line_at_7)
{
    line_point point = match_line_at(m, 7, hd_r16(m, T_LINE));
    hd_w16(m, 0x00, point.tile);
    r->a = point.tile;
    r->x = point.cell;
    width_16(r);
}

ADAPT(story_setup)
{
    story_setup(m);
    wait_in_mode(m, r);
}
FRAME(story_frame)
MENU(story_continue_wait)
ADAPT(story_portrait_keep_0) { story_portrait_keep(m, 0); width_8(r); }
ADAPT(story_portrait_keep_1) { story_portrait_keep(m, 1); width_8(r); }
MENU(dialogue_write_all)
MENU(dialogue_play)
PLAIN(continue_setup)
FRAME(continue_frame)
MENU(continue_draw)
PLAIN(ending_setup)
FRAME(ending_frame)
MENU(balls_return)
#define RETURN(number) ADAPT(ball_return_step_##number) { ball_return_step(m, number); width_8(r); }
RETURN(0) RETURN(1) RETURN(2) RETURN(3) RETURN(4) RETURN(5) RETURN(6)
PLAIN(epilogue_setup)
FRAME(epilogue_frame)
MENU(epilogue_wave)
MENU(epilogue_stars_move)
MENU(epilogue_draw)
PLAIN(credits_setup)
FRAME(credits_frame)
MENU(credits_draw)

PLAIN(quote_setup)
FRAME(quote_frame)
MENU(results_draw)

/* --- Son */
PLAIN(sound_reset)
ADAPT(sound_effect_send) { sound_effect_send(m, (uint8_t)r->a); }
ADAPT(sound_command_send) { sound_command_send(m, (uint8_t)r->a); }
ADAPT(sound_command_wait) { sound_command_wait(m, (uint8_t)r->a); }
PLAIN(sound_queue_flush)
PLAIN(sound_restart)
ADAPT(sound_upload) { (void)r; sound_upload(m, hd_r24(m, 0x00)); }
ADAPT(sound_upload_at) { (void)r; sound_upload_at(m, hd_r24(m, 0x00), hd_r16(m, 0x03)); }
ADAPT(sound_bank_load) { sound_bank_load(m, (uint8_t)r->a); }
ADAPT(music_load) { music_load(m, (uint8_t)r->a); }
ADAPT(music_samples_load) { music_samples_load(m, (uint8_t)r->a); }
ON_X(fighter_sounds_load)
PLAIN(music_fade)
PLAIN(voice_stop)
PLAIN(voice_refill)
PLAIN(voice_step)
PLAIN(voice_send)

/* --- Affichage et décors */
PLAIN(wait_vblank)
PLAIN(nmi_enable)
PLAIN(display_registers_send)
PLAIN(vram_queue_flush)
ON_X(vram_upload_7e8000)
PLAIN(windows_open_left)
PLAIN(windows_open_right)
ADAPT(palette_save) { (void)r; palette_save(m, hd_r16(m, 0x00), hd_r16(m, 0x02), hd_r8(m, 0x04)); }
ADAPT(palette_fade_step)
{
    const palette_fade fade = { hd_r16(m, 0x00), hd_r16(m, 0x02), hd_r8(m, 0x04), hd_r8(m, 0x06), hd_r8(m, 0x08) };
    carry(r, palette_fade_step(m, &fade));
}
ADAPT(palette_load_entry) { (void)r; palette_load_entry(m, hd_r16(m, 0x0E)); }
ADAPT(stage_set) { stage_set(m, (uint8_t)r->a); }
PLAIN(stage_entry)
ADAPT(stage_load) { stage_load(m); width_8(r); }
PLAIN(stage_animate)
PLAIN(floor_tiles_unpack)
ADAPT(floor_map_unpack) { floor_map_unpack(m, r->x, r->y); }
PLAIN(floor_interleave)
PLAIN(camera_publish)
PLAIN(hud_load)
PLAIN(hud_names)
ADAPT(hud_name) { hud_name(m, (uint8_t)r->a, r->y); }

/* --- Changement de décor */
ADAPT(stage_next) { carry(r, !stage_next(m, (hd_way)(r->a & 0xFF), r->x)); }
ADAPT(speed_lines_start) { speed_lines_start(m); width_8(r); }
PLAIN(speed_lines_step)
PLAIN(speed_lines_table)
ADAPT(beam_windows_start) { (void)r; beam_windows_start(m); }
PLAIN(beam_windows_clear)
PLAIN(fighters_replace)
PLAIN(change_side_leave)
PLAIN(change_side_fly)
PLAIN(change_side_arrive)
PLAIN(change_height_leave)
PLAIN(change_height_arrive)
PLAIN(change_height_end)

/* --- Étapes et préparation */
#define STEP_LIST(DO) \
    DO(0x0E83D1, step_first_open) DO(0x0E83E4, step_stage_open) DO(0x0E8408, step_first_send) DO(0x0E8411, step_stage_send) \
    DO(0x0E8451, step_curtain_close) DO(0x0E84AB, step_curtain_open) DO(0x0E8568, step_blackout) DO(0x0E85B0, step_reveal) \
    DO(0x0E85E6, step_play) DO(0x0E860D, step_side_leave) DO(0x0E8625, step_side_fly) DO(0x0E8636, step_side_arrive) \
    DO(0x0E8643, step_height_leave) DO(0x0E865B, step_height_arrive) DO(0x0E8668, step_height_end) DO(0x0E8675, step_dim_start) \
    DO(0x0E868A, step_dim) DO(0x0E86AD, step_dim_hold) DO(0x0E86B8, step_brighten) DO(0x0E86BB, step_return) \
    DO(0x0E86C0, step_flash) DO(0x0E86F0, step_flash_end) DO(0x0E871B, step_beams_reset) DO(0x0E8729, step_scene_dim_start) \
    DO(0x0E874B, step_scene_dim) DO(0x0E8774, step_scene_hold) DO(0x0E8787, step_scene_brighten) DO(0x0E878A, step_scene_return) \
    DO(0x0E8797, step_scene_flash) DO(0x0E87CE, step_scene_restore) DO(0x0E87FA, step_scene_white) \
    DO(0x0E8825, step_scene_white_save)
#define STEP_ADAPT(at, name) PLAIN(name)
STEP_LIST(STEP_ADAPT)
PLAIN(fight_start)
PLAIN(circuit_start)
ADAPT(fighter_init) { fighter_init(m, r->x, (uint8_t)r->a); }
ON_X(fighter_stats_init)
PLAIN(fighters_palettes_load)
ADAPT(shared_palette_load) { shared_palette_load(m, r->a); }
PLAIN(objects_clear)
PLAIN(inputs_clear)

/* L'ordinateur. Celles qui reçoivent la place d'un projectile, ou qui cherchent, l'ont dans Y. */
#define AI_PLAIN(name) ADAPT(name) { name(m, r->x); }
#define AI_ANSWER(name) ADAPT(name) { carry(r, name(m, r->x)); }
AI_PLAIN(ai_update)
AI_PLAIN(ai_action_run)
AI_PLAIN(ai_next_step)
AI_PLAIN(ai_next_step_if_frozen)
AI_PLAIN(ai_choose)
AI_PLAIN(ai_choose_after_guard)
AI_PLAIN(ai_choose_calm)
AI_PLAIN(ai_choose_bored)
AI_PLAIN(ai_choose_knocked_up)
AI_ANSWER(ai_hurry_up)
AI_ANSWER(ai_hit_when_down)
AI_ANSWER(ai_knocked_up)
AI_ANSWER(ai_after_guard)
AI_ANSWER(ai_blow_exchange)
AI_ANSWER(ai_scene_buttons)
AI_ANSWER(ai_piccolo_scene)
AI_ANSWER(ai_answer_object)
AI_ANSWER(ai_answer_close)
AI_ANSWER(ai_choose_often)
AI_ANSWER(ai_choose_idle)
AI_ANSWER(ai_choose_rarely)
AI_ANSWER(ai_keep_action)
AI_ANSWER(ai_ignores_opponent)
AI_ANSWER(ai_dares)
ADAPT(ai_choose_against_object) { ai_choose_against_object(m, r->x, r->y); }
ADAPT(ai_object_coming)
{
    uint16_t object = ai_object_coming(m, r->x);
    r->y = object ? object : r->x == PLAYER_1 ? 0x33B0 : 0x33A0;
    carry(r, object);
}
ADAPT(ai_long_attack) { carry(r, ai_long_attack(m, r->x)); }
ADAPT(ai_opponent_long_attack) { carry(r, ai_long_attack(m, fighter_opponent(r->x))); }
ADAPT(ai_distance) { r->a = (uint16_t)ai_distance(m, r->x, r->y + (uint32_t)FT_X_INT); }
ADAPT(ai_object_distance) { r->a = (uint16_t)ai_distance(m, r->x, r->y + (uint32_t)OB_X); }
ADAPT(ai_position) { r->a = (uint16_t)ai_position(m, r->x, r->y + (uint32_t)FT_X_INT, r->y + (uint32_t)FT_Y_INT); }
ADAPT(ai_object_position) { r->a = (uint16_t)ai_position(m, r->x, r->y + (uint32_t)OB_X, r->y + (uint32_t)OB_Y); }
ADAPT(ai_much_ki) { r->a = ai_much_ki(m, r->x); }
ADAPT(ai_opponent_doing) { r->a = (uint16_t)ai_opponent_doing(m, r->y); }
ADAPT(ai_object_sort) { r->a = ai_object_sort(m, r->y); }
ADAPT(ai_action_set) { ai_action_set(m, r->x, (uint8_t)r->a); }
ADAPT(ai_hold_ahead) { ai_hold_ahead(m, r->x, (uint8_t)r->a); }
ADAPT(ai_hold_toward) { ai_hold_toward(m, r->x, (uint8_t)r->a); }
ADAPT(ai_play_sequence) { ai_play_sequence(m, r->x, (uint8_t)r->a); }
ADAPT(ai_action) { ai_action(m, r->x, (uint32_t)r->pb << 16 | r->pc); }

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
static bool rom_address(uint32_t address) { return (address & 0x408000) == 0x8000; }
/* Genres de chaque famille d'objets, d'après la longueur des tables de routines ($0F:B79F et suivantes). */
static const uint8_t OBJECT_KINDS[] = { 10, 16, 7, 15, 6, 13, 22, 11, 24, 27, 39 };
static bool object_exists(const hd_machine *m, uint32_t object)
{
    int family = hd_r8(m, object) & 15;
    return family <= 10 && hd_r8(m, object + OB_NUMBER) < OBJECT_KINDS[family];
}
bool routine_object_exists(const hd_machine *m, uint32_t object) { return object_exists(m, object); }
static bool domain_clash(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int a = hd_r16(m, 0x30B4) - OBJECTS, b = hd_r16(m, 0x30B6) - OBJECTS;
    return !(a & 0x1F) && a >= 0 && a < 0xA0 && (b & 0x1F) == 0x10 && b >= 0 && b < 0xA0 &&
           object_exists(m, hd_r16(m, 0x30B4)) && object_exists(m, hd_r16(m, 0x30B6));
}
static bool domain_oam(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int next = hd_r16(m, I_OAM_NEXT), last = hd_r16(m, 0x3026);
    return next >= 0x33C0 && next <= I_OAM_END && !(next & 3) && last >= 0x33C0 && last <= I_OAM_END && !(last & 3);
}
/* Un rayon que l'original sait tracer : hauteur sensée, et haut dans l'écran pour les sortes 1, 3 et 6, qui bouclent sinon. */
static bool domain_beam(const hd_machine *m, const hd_regs *r)
{
    int kind = hd_r8(m, r->x), size = hd_rs16(m, r->x + BM_SIZE + 0u), y = hd_rs16(m, r->x + BM_Y + 0u) - hd_rs16(m, I_CAMERA_Y_INT);
    if (kind == 0 || kind == 4 || kind > 6)
        return kind == 4;
    if (hd_r8(m, r->x + 1u))
        size -= kind == 2 || kind == 5 ? 2 : 1;
    if (hd_r8(m, r->x + 1u) && (size == 0 || (size < 0 && (kind == 2 || kind == 5))))
        return true;
    if (size <= 0 || size > 127 || y < -0x100 || y > 0x200)
        return false;
    int half = size * hd_rs16(m, r->x + 0x0Cu) >> 8, height = hd_rs16(m, r->x + BM_Y2 + 0u) - hd_rs16(m, r->x + BM_Y + 0u);
    if (kind == 6)
        return y >= 0x1E && height > 0 && height < 0x200;
    return kind == 2 || kind == 5 || (half >= 0 && half < 0x100 && y - (half ? half : 1) >= 0x1E);
}
static bool domain_beams(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    hd_regs beam = { .x = I_BEAM_1 }, other = { .x = I_BEAM_2 };
    return (!hd_r8(m, I_BEAM_1) || hd_r8(m, I_BEAM_1) > 6 || domain_beam(m, &beam)) &&
           (!hd_r8(m, I_BEAM_2) || hd_r8(m, I_BEAM_2) > 6 || domain_beam(m, &other));
}
static bool domain_object_draw(const hd_machine *m, const hd_regs *r);
static bool object_image_exists(const hd_machine *m, uint32_t object);
/* La table des images est celle du personnage ($09:87D2), et l'image y a une adresse en ROM. */
static bool domain_draw(const hd_machine *m, const hd_regs *r)
{
    for (uint32_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        uint32_t images = hd_r24(m, 0x0987D2 + hd_r8(m, fighter) * 3u);
        uint32_t image = hd_r24(m, images + hd_r16(m, fighter + FT_IMAGE) * 3u);
        uint32_t count = 0x400;                    /* la table s'arrête où commence la suivante */
        for (uint32_t i = 0; i < 20; i++) {
            uint32_t next = hd_r24(m, 0x0987D2 + i * 3);
            if (next > images && (next - images) / 3 < count)
                count = (next - images) / 3;
        }
        if (hd_r16(m, fighter + FT_IMAGE) >= count || hd_r24(m, fighter + FT_ANIMATIONS) != images || !rom_address(image))
            return false;
    }
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
        if ((hd_r8(m, at) & 0x80) && !object_image_exists(m, at))
            return false;
    }
    return domain_oam(m, r);
}
static bool domain_shake(const hd_machine *m, const hd_regs *r);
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
static uint32_t object_address(const hd_machine *m, uint32_t object)
{
    static const uint16_t TABLES[] = { 0xB79F, 0xB97E, 0xBEEE, 0xC03E, 0xC4D4, 0xC9F3, 0xCFDA, 0xC5E1, 0xD52A, 0xDA10, 0xE0ED };
    return 0x0F0000u | hd_r16(m, 0x0F0000u + TABLES[hd_r8(m, object) & 15] + hd_r8(m, object + OB_NUMBER) * 2u);
}
/* Un objet connu, à une étape que prévoit la table de sa routine, et qui ne se trouve pas dans un des cas où l'original se perd. */
static bool object_step_exists(const hd_machine *m, uint32_t object)
{
    static const struct { uint32_t address; uint8_t at, mask, count; } STEPS[] = {
        { 0x0FBCAB, OB_TIME, 15, 7 }, { 0x0FC13E, OB_TIME, 255, 8 }, { 0x0FC328, OB_IMAGE, 255, 10 }, { 0x0FC5FA, OB_IMAGE, 15, 4 },
        { 0x0FC907, OB_IMAGE, 15, 2 }, { 0x0FCB68, OB_IMAGE, 255, 3 }, { 0x0FCC83, OB_TIME, 255, 6 }, { 0x0FD55D, OB_IMAGE, 255, 3 },
        { 0x0FD67F, OB_IMAGE, 255, 3 }, { 0x0FDA85, OB_TIME, 255, 5 },
    };
    if (!object_exists(m, object))
        return false;
    uint32_t address = object_address(m, object);
    for (unsigned i = 0; i < sizeof STEPS / sizeof *STEPS; i++) {
        if (STEPS[i].address == address && (hd_r8(m, object + STEPS[i].at) & STEPS[i].mask) >= STEPS[i].count)
            return false;
    }
    /* $0F:D400 sans place libre laisse un mot sur la pile ; $0F:CDA7 lit le côté de l'adversaire à une adresse restée dans Y, ce qui
     * ne compte que contre le personnage 3. */
    if (address == 0x0FD400)
        return object_free_slot(m, object_owner((uint16_t)object));
    return address != 0x0FCC83 || hd_r8(m, object + OB_TIME) != 3 || hd_r8(m, object_target((uint16_t)object)) != 3;
}
static bool domain_objects(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
        if (hd_r8(m, at) && !object_step_exists(m, at))
            return false;
    }
    return true;
}
static bool domain_object_tool(const hd_machine *m, const hd_regs *r)
{
    return r->x >= OBJECTS && r->x < OBJECTS_END && !(r->x & 15) && (r->y & 0xF000) == 0x3000 && object_exists(m, r->x);
}
/* Un objet connu et celui qu'il vise ; pour la suite du coup, sa sorte est déjà notée chez la victime. */
static bool domain_object_meets(const hd_machine *m, const hd_regs *r)
{
    return r->x >= OBJECTS && r->x < OBJECTS_END && !(r->x & 15) && r->y == object_target(r->x) && object_exists(m, r->x);
}
static bool domain_object_hit(const hd_machine *m, const hd_regs *r)
{
    int family = hd_r8(m, r->y + FT_HIT_STATE + 0u) & 15;
    if (family == 2 && hd_r8(m, r->y + FT_HIT_PHASE + 0u) > 4)
        return false;                              /* la table $2A:901B n'a que cinq entrées : ces deux objets ne touchent jamais */
    return domain_object_meets(m, r) && family <= 10 && hd_r8(m, r->y + FT_HIT_PHASE + 0u) < OBJECT_KINDS[family];
}
/* Y est déjà le propriétaire. */
static bool domain_object_owned(const hd_machine *m, const hd_regs *r) { return domain_object_tool(m, r) && r->y == object_owner(r->x); }
static bool domain_object_step(const hd_machine *m, const hd_regs *r)
{
    return r->x >= OBJECTS && r->x < OBJECTS_END && !(r->x & 15) && hd_r8(m, r->x) & 0x80 && object_step_exists(m, r->x) &&
           object_address(m, r->x) == ((uint32_t)r->pb << 16 | r->pc);
}
static bool domain_object(const hd_machine *m, const hd_regs *r) { return object_exists(m, r->x); }
static bool domain_speed(const hd_machine *m, const hd_regs *r) { return (r->x == PLAYER_1 || r->x == PLAYER_2) && !hd_r8(m, r->x + 1u); }
static bool domain_state(const hd_machine *m, const hd_regs *r)
{
    return domain_commands(m, r) && domain_animation(m, r);
}
static bool domain_flash(const hd_machine *m, const hd_regs *r) { (void)m; return (r->x == PLAYER_1 || r->x == PLAYER_2) && r->y <= 0x180; }
/* Tables de routines indexées par un octet du combattant, propres à un état : au-delà, l'original saute n'importe où. Sans place
 * libre, $10:D5BB revient en laissant un mot sur la pile. */
static bool domain_steps(const hd_machine *m, const hd_regs *r)
{
    static const struct { uint32_t address; uint8_t at, count; } STEPS[] = {
        { 0x0FA190, FT_PHASE, 3 }, { 0x0FA203, FT_PHASE, 5 }, { 0x0FA217, FT_PHASE, 5 }, { 0x0FA297, FT_PHASE, 8 },
        { 0x0FA67F, FT_WORK_0, 9 }, { 0x0FAA84, FT_WORK_0, 4 }, { 0x0FAB60, FT_WORK_0, 4 }, { 0x0FE913, FT_PHASE, 4 },
        { 0x0FE965, FT_PHASE, 6 }, { 0x0FE9E7, FT_PHASE, 9 }, { 0x0FEBFC, FT_PHASE, 7 }, { 0x0FEE42, FT_PHASE, 6 },
        { 0x0FEEBB, FT_PHASE, 6 }, { 0x0FEF88, FT_WORK_0, 11 }, { 0x0FF336, FT_PHASE, 9 }, { 0x0FF3E8, FT_PHASE, 7 },
        { 0x0FF4DF, FT_PHASE, 12 }, { 0x0FF6D0, FT_PHASE, 8 }, { 0x10AEB6, FT_PHASE, 5 }, { 0x10AF0A, FT_PHASE, 7 },
        { 0x10AF8E, FT_PHASE, 9 }, { 0x10B06C, FT_PHASE, 19 }, { 0x10B10A, FT_PHASE, 6 }, { 0x10B15A, FT_PHASE, 9 },
        { 0x10B1B0, FT_PHASE, 7 }, { 0x10B4A3, FT_PHASE, 5 }, { 0x10B51B, FT_PHASE, 8 }, { 0x10B599, FT_PHASE, 7 },
        { 0x10B61D, FT_PHASE, 11 }, { 0x10BA2B, FT_PHASE, 3 }, { 0x10BB55, FT_PHASE, 14 }, { 0x10BDC4, FT_PHASE, 7 },
        { 0x10BFBA, FT_PHASE, 3 }, { 0x10C4E5, FT_PHASE, 8 }, { 0x10CB1A, FT_WORK_0, 11 }, { 0x10D46C, FT_PHASE, 4 },
        { 0x10D5B7, FT_PHASE, 4 }, { 0x10D5BB, FT_PHASE, 4 }, { 0x10D8EB, FT_PHASE, 25 }, { 0x10D9A1, FT_PHASE, 9 },
        { 0x10DA49, FT_WORK_0, 4 }, { 0x2083BB, FT_PHASE, 7 }, { 0x2092DF, FT_PHASE, 9 }, { 0x2095B1, FT_PHASE, 6 },
        { 0x20967F, FT_PHASE, 5 }, { 0x209739, FT_PHASE, 8 }, { 0x209D29, FT_PHASE, 38 }, { 0x209DB6, FT_PHASE, 45 },
        { 0x20A200, FT_PHASE, 6 }, { 0x20A3F4, FT_PHASE, 7 }, { 0x20A4E3, FT_PHASE, 13 }, { 0x20A8D9, FT_PHASE, 5 },
        { 0x20B9AE, FT_PHASE, 7 }, { 0x20BA00, FT_PHASE, 7 }, { 0x20BA6A, FT_PHASE, 6 }, { 0x20BB09, FT_PHASE, 6 },
        { 0x20BC5E, FT_PHASE, 5 }, { 0x20C155, FT_PHASE, 9 }, { 0x20C6E0, FT_PHASE, 3 }, { 0x20C758, FT_PHASE, 11 },
        { 0x208A29, FT_WORK_0, 5 }, { 0x208A29, FT_WORK_1, 7 },
        { 0x20B38C, FT_WORK_1, 5 }, { 0x20B38C, FT_WORK_7, 3 }, { 0x20D28E, FT_WORK_0, 20 }, { 0x20DC1B, FT_PHASE, 7 }, { 0x20DCEC, FT_WORK_0, 17 },
    };
    uint32_t states = 0x0F0000 | hd_r16(m, 0x0F8061 + hd_r8(m, r->x) * 2u);
    uint32_t address = hd_r24(m, states + hd_r8(m, r->x + FT_STATE + 0u) * 3u);
    for (unsigned i = 0; i < sizeof STEPS / sizeof *STEPS; i++) {
        if (STEPS[i].address == address && hd_r8(m, r->x + STEPS[i].at + 0u) >= STEPS[i].count)
            return false;
    }
    return (address != 0x10D5B7 && address != 0x10D5BB) || object_free_slot(m, r->x);
}
static bool domain_resource(const hd_machine *m, const hd_regs *r) { (void)m; return r->a < 4000; }
static bool domain_palette(const hd_machine *m, const hd_regs *r) { (void)m; return r->a < 400; }
static bool domain_fighter_palette(const hd_machine *m, const hd_regs *r) { return hd_r16(m, r->x + FT_PALETTE + 0u) < 390; }
static bool domain_fighter_palette_other(const hd_machine *m, const hd_regs *r) { return hd_r16(m, fighter_opponent(r->x) + FT_PALETTE + 0u) < 390; }
static bool domain_technique(const hd_machine *m, const hd_regs *r)
{
    return (r->x == PLAYER_1 || r->x == PLAYER_2) && !hd_r8(m, PLAYER_1 + FT_PALETTE + 1) && !hd_r8(m, PLAYER_2 + FT_PALETTE + 1);
}
/* $00-$02 mène à une table de prise : une adresse de la ROM par personnage. */
static bool domain_hold(const hd_machine *m, const hd_regs *r)
{
    uint32_t table = hd_r24(m, 0x00);
    if (r->x != PLAYER_1 && r->x != PLAYER_2)
        return false;
    uint32_t list = hd_r16(m, table + hd_r8(m, fighter_opponent(r->x)) * 2u);
    return rom_address(table) && (table & 0xFFFF) < 0xFF00 && list >= 0x8000 && list < 0xFC00;
}
/* Octet +$41, nul en jeu, qui change le chemin de $20:A6F2. */
static bool domain_state_byte(const hd_machine *m, const hd_regs *r) { return domain_hold(m, r) && !(hd_r8(m, r->y + FT_STATE + 1u) & 0x80); }
/* Les trois routines d'état qui se servent d'un Y ancien (fighter_run_state). Un coup reçu juste avant change ce Y, ce que le C ne
 * suit pas : écart connu, sans effet si le coup change l'état. */
static bool state_uses_old_y(const hd_machine *m, uint32_t fighter)
{
    uint32_t states = 0x0F0000 | hd_r16(m, 0x0F8061 + hd_r8(m, fighter) * 2u);
    uint32_t address = hd_r24(m, states + hd_r8(m, fighter + FT_STATE + 0u) * 3u);
    return address == 0x0FA5A8 || address == 0x20E4EB || address == 0x20E56F;
}
/* La phase indexe parfois une table propre à l'état ; aucune animation n'en compte autant. */
static bool domain_run_state(const hd_machine *m, const hd_regs *r)
{
    bool hit = hd_r8(m, r->x + FT_FLAGS_25 + 0u) & 8, guard = hd_r8(m, r->x + FT_FLAGS_26 + 0u) & 1;
    return domain_state(m, r) && (!(hit || guard) || (domain_hit(m, r) && !state_uses_old_y(m, r->x))) && hd_r16(m, r->x + FT_PHASE + 0u) < 0x40 && domain_steps(m, r) &&
           !hd_r8(m, PLAYER_1 + FT_PALETTE + 1) && !hd_r8(m, PLAYER_2 + FT_PALETTE + 1) && domain_objects(m, r);
}
static bool domain_graphics(const hd_machine *m, const hd_regs *r)
{
    return hd_r16(m, r->x + FT_IMAGE + 0u) < 0x400 && hd_r24(m, r->x + 0x1Cu) == hd_r24(m, 0x0987F0 + hd_r8(m, r->x) * 3u) &&
           hd_r16(m, hd_r24(m, r->x + 0x1Cu) + hd_r16(m, r->x + FT_IMAGE + 0u) * 2u) < 4000;
}
static bool graphics_known(const hd_machine *m, uint32_t fighter)
{
    return hd_r24(m, fighter + 0x1Cu) == hd_r24(m, 0x0987F0 + hd_r8(m, fighter) * 3u);
}
static bool domain_voice(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    uint32_t from = hd_r24(m, 0xD7);
    return rom_address(from) && (from & 0xFFFF) < 0xFF00;
}
/* Une trame ne lit la voix que si elle est en cours. */
static bool domain_voice_idle(const hd_machine *m, const hd_regs *r)
{
    int state = hd_r8(m, 0x0671);
    return !state || state >= 0x80 || domain_voice(m, r);
}
static bool domain_frame(const hd_machine *m, const hd_regs *r)
{
    hd_regs first = *r, second = *r;
    first.x = PLAYER_1;
    second.x = PLAYER_2;
    return domain_run_state(m, &first) && domain_run_state(m, &second) && domain_draw(m, r) && domain_shake(m, r) &&
           domain_objects(m, r) && domain_ki_shown(m, r) && graphics_known(m, PLAYER_1) &&
           graphics_known(m, PLAYER_2) &&
           hd_r16(m, PLAYER_1 + 0x66) < 78 && hd_r16(m, PLAYER_2 + 0x66) < 78;
}
static bool object_image_exists(const hd_machine *m, uint32_t object)
{
    uint32_t bank = 0x090000, numbers = bank | hd_r16(m, 0x09B258 + (hd_r8(m, object) & 15u) * 2);
    uint32_t images = bank | hd_r16(m, numbers + hd_r8(m, object + OB_NUMBER) * 2u);
    uint32_t image = hd_r8(m, object + OB_IMAGE);
    for (uint32_t family = 0; family < 11; family++) {      /* la table s'arrête où commence la suivante */
        uint32_t other = bank | hd_r16(m, 0x09B258 + family * 2);
        for (uint32_t number = 0; number <= OBJECT_KINDS[family]; number++) {
            uint32_t next = number ? bank | hd_r16(m, other + number * 2 - 2) : other;
            if (next > images && images + image * 3 >= next)
                return false;
        }
    }
    return object_exists(m, object) && rom_address(hd_r24(m, images + image * 3));
}
/* Le rectangle de cette image est en ROM : table $2A:9AE3 par famille, puis numéro, puis image. */
static bool domain_object_box(const hd_machine *m, const hd_regs *r)
{
    uint32_t bank = 0x2A0000, family = bank | hd_r16(m, 0x2A9AE3 + (hd_r8(m, r->x) & 15u) * 2);
    uint32_t number = bank | hd_r16(m, family + hd_r8(m, r->x + OB_NUMBER) * 2u);
    return object_image_exists(m, r->x) && hd_r16(m, number + hd_r8(m, r->x + OB_IMAGE) * 2u) >= 0x8000;
}
static bool domain_object_draw(const hd_machine *m, const hd_regs *r)
{
    return domain_oam(m, r) && (!(hd_r8(m, r->x) & 0x80) || object_image_exists(m, r->x));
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

/* Suites de boutons : 66 dans la table $2A:BC2E. */
static bool domain_sequence(const hd_machine *m, const hd_regs *r) { return domain_commands(m, r) && (r->a & 0xFF) < 66; }
/* $2A:B2AF teste une retenue au lieu d'une comparaison ; son seul appelant arrive toujours avec la retenue à zéro. */
static bool domain_keep_action(const hd_machine *m, const hd_regs *r) { (void)m; return !(r->p & F_C); }
static bool domain_ai_object(const hd_machine *m, const hd_regs *r)
{
    return r->y >= OBJECTS && r->y < OBJECTS_END && !(r->y & 15) && object_exists(m, r->y);
}

/* Changement de décor : le combattant projeté est l'un des deux, et le décor suivant existe. */
static bool domain_change(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return !(hd_r16(m, G_LAUNCHED) & ~0x100) && !hd_r8(m, G_STAGE + 1) && hd_r8(m, G_NEXT_STAGE) < 18 && hd_r8(m, G_CIRCUIT) < 25 &&
           hd_r16(m, G_FLIGHT) == hd_r16(m, 0x00BA4E + hd_r8(m, G_STAGE) * 2u) && !hd_r8(m, PLAYER_1 + 1) && !hd_r8(m, PLAYER_2 + 1) && domain_shake(m, r);
}
/* Une étape prévue par la table $0E:8387. Toutes ne lisent pas les combattants, mais ceux-ci doivent rester jouables. */
static bool domain_step(const hd_machine *m, const hd_regs *r)
{
    int step = hd_r8(m, G_FIGHT_STEP) & 0x3F;
    return step < 37 && (step < 25 || step > 27) && domain_change(m, r) && domain_ki_shown(m, r) && domain_recharge(m, r);
}
static bool domain_whole_frame(const hd_machine *m, const hd_regs *r)
{
    return domain_step(m, r) && domain_frame(m, r) && domain_voice_idle(m, r);
}
static bool domain_way(const hd_machine *m, const hd_regs *r)
{
    return (r->a & 0xFF) < 3 && a_player(r->x) && hd_r8(m, G_CIRCUIT) < 25;
}
static bool domain_name(const hd_machine *m, const hd_regs *r) { (void)m; return (r->a & 0xFF) <= 10 && (r->y == 0x70CC || r->y == 0x70E2); }
static bool domain_colors(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int from = hd_r16(m, 0x00), to = hd_r16(m, 0x02);
    return !((from | to) & 1) && from < to && to <= 0x200;
}
static bool domain_colors_copied(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int size = hd_r16(m, 0x03), to = hd_r16(m, 0x0E);
    return rom_address(hd_r24(m, 0x00)) && size && !(size & 1) && !(to & 1) && size + to <= 0x200;
}
static bool domain_upload(const hd_machine *m, const hd_regs *r)
{
    int size = hd_r16(m, G_DECODED_SIZE);
    return size && size <= 0x8000 && r->x < 0x8000 && r->x * 2 + size <= 0x10000;
}
static bool domain_tiles(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    int size = hd_r16(m, G_DECODED_SIZE), at = hd_r16(m, 0xB7);
    return size && size <= 0x1000 && !(size & 31) && !(at & 15) && at + size < 0x10000 && hd_r8(m, 0xB9) == 0x7F;
}
static bool domain_floor(const hd_machine *m, const hd_regs *r) { (void)m; return r->x <= 0xE000 && r->y >= 0x4000 && r->y <= 0xE000; }
/* Suite de blocs dont les tailles tiennent dans la ROM. */
static bool domain_blocks(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    uint32_t at = hd_r24(m, 0x00), total = 0;
    for (uint32_t size = 1; size; total += size + 4) {
        if (!rom_address(at + total) || total > 0x8000)
            return false;
        size = hd_r16(m, at + total);
    }
    return true;
}
static bool domain_bank(const hd_machine *m, const hd_regs *r) { (void)m; return (r->a & 0xFF) < 40; }
static bool domain_music(const hd_machine *m, const hd_regs *r) { (void)m; return (r->a & 0xFF) < 21; }
static bool domain_start(const hd_machine *m, const hd_regs *r)
{
    return hd_r16(m, 0x1B28) < 16 && hd_r8(m, 0x1AD7) < 21 && hd_r8(m, G_GAME_TYPE) < 4 && (hd_r8(m, G_CIRCUIT) < 18 || !hd_r8(m, 0x1B88)) &&
           domain_commands(m, r) && !hd_r8(m, PLAYER_1 + 1) && !hd_r8(m, PLAYER_2 + 1);
}
static bool domain_init(const hd_machine *m, const hd_regs *r) { return a_player(r->x) && (r->a & 0xFF) < 10 && hd_r16(m, 0x1B28) < 16 && !hd_r8(m, G_FLIGHT + 1); }
static bool domain_stats(const hd_machine *m, const hd_regs *r) { return a_player(r->x) && !hd_r8(m, r->x + 1u) && hd_r16(m, 0x1B28) < 16; }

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
/* Un état commandé par le temps, la phase ou les variables +$F0 à +$F3 : l'arbitre vise les valeurs que son code compare
 * (`cmp #n`, `cpy #n`), lues dans la ROM à partir de l'adresse de la routine. */
typedef struct {
    uint32_t seed;
    unsigned count;
    uint16_t values[64];
} hd_picker;

static uint32_t next(hd_picker *p)
{
    p->seed = p->seed * 1103515245u + 12345u;
    return p->seed >> 16 & 0x7FFF;
}
static int pick(hd_picker *p)
{
    uint32_t way = next(p) % 12, value = next(p);
    if (p->count && way < 9)                       /* cette valeur, ou l'une de ses voisines, où une limite mal placée se voit */
        return p->values[value % p->count] + (value >> 8 & 3 ? 0 : value & 0x400 ? 1 : -1);
    return (int)(way < 11 ? value % 5 : value & 0xFF);
}
static void read_compared_values(const hd_machine *m, hd_picker *p, uint32_t address)
{
    for (uint32_t at = address; p->count < 64 && at < address + 0x180 && (at & 0xFFFF) < 0xFFF0; at++) {
        uint8_t code = hd_r8(m, at), high = hd_r8(m, at + 2);
        if (code == 0xC9)
            p->values[p->count++] = hd_r8(m, at + 1);
        if ((code == 0xC9 || code == 0xC0) && (high == 1 || high == 2) && p->count < 64)
            p->values[p->count++] = hd_r16(m, at + 1);
    }
}
/* Une routine à étapes : `lda variable,x`, puis `lda.l table,x` et `jmp ($0064)`. Choisit une étape, l'écrit dans la variable et vise
 * les valeurs que cette étape compare. Rend la variable, ou 0. */
static int choose_step(hd_machine *m, hd_picker *p, uint16_t fighter, uint32_t address)
{
    int variable = 0;
    uint32_t bank = address & 0xFF0000;
    for (uint32_t at = address; at < address + 0x80; at++) {
        if (hd_r8(m, at) == 0xB5)
            variable = hd_r8(m, at + 1);
        if (!variable || hd_r8(m, at) != 0xBF || hd_r8(m, at + 3) != bank >> 16)
            continue;
        uint32_t jump = at + 4;
        while (jump < at + 16 && hd_r24(m, jump) != 0x00646C)
            jump++;
        if (jump == at + 16)
            continue;
        uint32_t table = hd_r24(m, at + 1), count = 0, first = 0x10000;
        while ((table & 0xFFFF) + count * 2 < first && count < 64) {
            uint32_t target = hd_r16(m, table + count++ * 2);
            if (target > (table & 0xFFFF) && target < first)
                first = target;
        }
        uint32_t step = next(p) % count, idle = hd_r16(m, table + 2);
        for (int tries = 0; tries < 20 && hd_r16(m, table + step * 2) == idle; tries++)     /* souvent la même, sans effet */
            step = next(p) % count;
        hd_w8(m, fighter + (uint32_t)variable, (int)step);
        p->count = 0;
        read_compared_values(m, p, bank | hd_r16(m, table + step * 2));
        return variable;
    }
    return 0;
}
/* Un personnage, celui qui est là si possible, et un de ses états qui emploie cette routine. */
static void choose_state(hd_machine *m, hd_picker *p, uint16_t fighter, uint32_t address)
{
    uint32_t character = hd_r8(m, fighter), first = next(p);
    for (int tried = 0; tried < 10; tried++, character = (character + 1) % 10) {
        uint32_t states = 0x0F0000 | hd_r16(m, 0x0F8061 + character * 2);
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t state = (first + n) & 255;
            if (hd_r24(m, states + state * 3) == address) {
                hd_w8(m, fighter, (int)character);
                hd_w16(m, fighter + FT_PALETTE, (int)(0x40 + character * 16 + (hd_r8(m, fighter + FT_PALETTE) & 15u)));
                hd_w8(m, fighter + (uint32_t)FT_STATE, (int)state);
                return;
            }
        }
    }
}
/* Un des projectiles que les états du personnage recherchent, chez lui ou chez l'adversaire. */
static void any_projectile(hd_machine *m, hd_picker *p, uint16_t fighter)
{
    static const uint16_t KINDS[10][8] = {
        { 0x130A, 0x140A, 0x150A }, { 0x0B01, 0x0C01, 0x0D01 }, { 0x130A, 0x140A, 0x150A, 0x000A }, { 0x0403 },
        { 0x130A, 0x140A, 0x150A, 0x0204, 0x0404 }, { 0x0505, 0x0506, 0x0507, 0x0C05 }, { 0x1506, 0x0806, 0x0906 },
        { 0x130A, 0x140A, 0x150A, 0x0407 }, { 0x0F08, 0x1008, 0x1108, 0x1208, 0x1308 }, { 0x1709, 0x1809, 0x1909, 0x210A },
    };
    const uint16_t *kinds = KINDS[hd_r8(m, fighter) % 10];
    uint32_t count = 0, small = next(p);
    while (count < 8 && kinds[count])
        count++;
    uint16_t kind = kinds[next(p) % count];
    uint16_t owner = kind == 0x000A ? fighter_opponent(fighter) : fighter, at = (uint16_t)(OBJECTS + ((owner & 0x200) >> 5));
    if (small & 0x60)
        at = (uint16_t)(at + (small >> 8) % 5 * 2 * OBJECT_SIZE);
    hd_w16(m, at, kind | 0x80);
    hd_w8(m, at + OB_IMAGE, 0);
    hd_w16(m, at + OB_TIME, (int)(small % 5));
    hd_w16(m, at + OB_X, hd_r16(m, fighter + FT_X_INT) + (int)(next(p) % 128) - 64);
    hd_w16(m, at + OB_Y, hd_r16(m, fighter + FT_Y_INT) - (int)(next(p) % 128));
}
static void any_running(hd_machine *m, hd_regs *r, uint32_t random)
{
    uint32_t address = (uint32_t)r->pb << 16 | r->pc;
    hd_picker p = { .seed = random };
    read_compared_values(m, &p, address);
    r->x = next(&p) & 1 ? PLAYER_1 : PLAYER_2;
    r->p |= F_M;
    choose_state(m, &p, r->x, address);
    uint32_t fighter = r->x, other = fighter_opponent(r->x), what = next(&p), one = next(&p) & 1, small = next(&p);
    if (what & 1)
        hd_w16(m, fighter + FT_STATE_TIME, pick(&p));
    if (what & 2)
        hd_w16(m, fighter + FT_PHASE, small & 0x100 ? (pick(&p) & 0x3F) : (int)(small % 12));
    if (what & 4)
        hd_w8(m, fighter + FT_FRAME_TIME, pick(&p));
    if (what & 8)
        hd_w8(m, fighter + 0xF0, pick(&p));
    if (what & 16) {
        hd_w8(m, fighter + 0xF1, pick(&p));
        hd_w8(m, fighter + 0xF2, pick(&p));
        hd_w8(m, other + 0xF2, (int)(next(&p) & 3));
    }
    if (what & 32)
        hd_w8(m, fighter + 0xF3, pick(&p));
    if (what & 64)
        hd_w8(m, other + FT_STATE, pick(&p));
    if (what & 128)
        hd_w8(m, G_FLIGHT, (int)one);
    if (what & 256)
        hd_w16(m, (one ? fighter : other) + FT_KI, (int)(small % 60));
    if (what & 512)
        hd_w16(m, fighter + FT_Y_INT, 0xC0 + (int)(small % 16));
    if (what & 1024)
        hd_w8(m, 0x62, (int)(small & 0xF8));
    if (what & 2048)
        hd_w8(m, fighter + FT_HELD_RAW + one, small & 2 ? 0x40 : 0x80);
    if (what & 4096)
        hd_w8(m, other + 0xF0, pick(&p));
    if (what & 0x2000)
        hd_w8(m, fighter + FT_FLAGS_26, (int)(small >> 7));
    if (what & 0x4000)
        any_projectile(m, &p, r->x);
    small = next(&p);
    if (small & 1)
        hd_w8(m, fighter + FT_FLAGS_25, (int)(small >> 7));
    if (small & 2)
        hd_w8(m, fighter + FT_HELD_RAW, (int)(small >> 7));
    if (!(small & 12))
        hd_w16(m, fighter + 0xF7, pick(&p));
    if (!(small & 0x30))
        hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + (int)(small >> 7) - 128);
    r->y = (uint16_t)(small & 0x7F);
    what = next(&p);
    int variable = what & 1 ? choose_step(m, &p, r->x, address) : 0;
    for (int i = 0xF0; i < 0xF8 && variable; i++) {
        if (i != variable && next(&p) % 3 == 0)
            hd_w8(m, fighter + (uint32_t)i, pick(&p));
    }
    if (what & 2)
        hd_w16(m, fighter + FT_STATE_TIME, pick(&p));
    if (what & 4)
        hd_w16(m, fighter + FT_WORK_2, pick(&p));
    if (what & 8)
        hd_w8(m, beam_of(r->x), (int)(small >> 3 & 7));
    if (!(what & 0x30))
        hd_w16(m, beam_of(r->x) + BM_Y, (int)(small & 0xFF));
    if (!(what & 0xC0))
        hd_w8(m, fighter + (small & 1 ? 0xF1 : 0xF3), (int)(next(&p) % 3));
    if (!(what & 0x300))
        hd_w8(m, fighter + FT_IMAGE, pick(&p));
    if (!(what & 0xC00))
        hd_w16(m, beam_of(r->x) + BM_SIZE, pick(&p) + (small & 2 ? 8 : 0));
    if (!(what & 0x3000))
        hd_w8(m, 0x37, pick(&p));
    what = next(&p);
    small = next(&p);
    if (!(what & 3))
        hd_w16(m, (what & 4 ? fighter : other) + FT_FLAGS_27, (int)small);
    if (!(what & 0x18))
        hd_w16(m, fighter + (what & 0x20 ? FT_SPEED_X : FT_SPEED_Y), (int)(small % 3) - 1);
    if (!(what & 0xC0))
        hd_w8(m, G_FRAME, (int)(small & 0xF8));
    if (!(what & 0x300))
        hd_w16(m, fighter + FT_PHASE, pick(&p) & 0x3F);
    if (!(what & 0xC00))
        hd_w16(m, (what & 0x1000 ? fighter : other) + FT_Y_INT, pick(&p));
}
/* Un combattant, un projectile qu'il recherche, un rayon, une étape et une table de prise. */
static void any_technique(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint32_t TABLES[] = { 
        0x10B327, 0x10B89C, 0x10C3D6, 0x10D3E1, 0x10DB18, 0x2082A5, 0x208AE3, 0x209435, 0x209C4D, 0x20A6CE, 0x20BC0E,
        0x20CAA2, 0x20CBD5, 0x20D00A, 0x20D357, 0x20DB77, 0x20E0D6, 0x20E101, 0x20E12C, 0x20E1D1, 0x20E1FC,
        0x20E227, 0xFED3E, 0x208C7E, 0x208C92, 0x20A716, 0x20AA72, 0x20AA86, 0x20CAF9, 0x20CB0D, 0x20E79E,
        0x20E7B2
     };
    hd_picker p = { .seed = random };
    any_fighter(m, r, random >> 3);
    r->p |= F_M;
    if (next(&p) & 1)
        any_projectile(m, &p, r->x);
    uint32_t table = TABLES[next(&p) % (sizeof TABLES / sizeof *TABLES)], beam = beam_of(r->x), small = next(&p);
    hd_w16(m, 0x00, (int)(table & 0xFFFF));
    hd_w8(m, 0x02, (int)(table >> 16));
    hd_w16(m, r->x + FT_PHASE + 0u, (int)(small % 12));
    hd_w16(m, r->x + FT_WORK_2 + 0u, (int)(next(&p) % 40));
    hd_w16(m, beam + BM_SIZE, (int)(next(&p) & 0xFF));
    hd_w16(m, I_BEAM_1 + BM_X, hd_r16(m, G_CAMERA_X_INT) + (int)(next(&p) & 0x1F) - 16);
    if (small & 0x100)
        hd_w8(m, fighter_opponent(r->x) + FT_STATE + 0u, 0x30);
    if (small & 0x200)
        hd_set8(m, r->x + FT_FLAGS_26 + 0u, 0x80);
    r->a = (uint16_t)(next(&p) & 0x3F);
}
static void any_technique_opponent(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_technique(m, r, random);
    r->y = fighter_opponent(r->x);
}
static void any_technique_wide(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_technique_opponent(m, r, random);
    r->p &= (uint8_t)~F_M;
}
static void any_technique_beam(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_technique(m, r, random);
    r->y = (uint16_t)beam_of(r->x);
}
static void any_technique_kind(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_technique(m, r, random);
    r->y = (uint16_t)(random & 0x100 ? hd_r16(m, OBJECTS + (random >> 9) % 10 * OBJECT_SIZE) : random >> 16);
}
static void any_technique_palette(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_technique(m, r, random);
    r->a = (uint16_t)((random >> 8) % 390);
}
static void any_technique_distance(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_technique(m, r, random);
    r->y = (uint16_t)((random >> 8) % 128 - 32);
}
/* Une valeur comparée par la routine, ou une de ses voisines : c'est là que se voit une limite mal recopiée. */
typedef struct { uint8_t values[64]; uint32_t count; } hd_limits;
static hd_limits limits_of(const hd_machine *m, uint32_t address)
{
    hd_limits out = { .count = 0 };
    for (uint32_t at = address; at < address + 0x80 && out.count < 62; at++) {
        int op = hd_r8(m, at), value = hd_r8(m, at + 1);
        if (op == 0xC9 || ((op == 0xA0 || op == 0xA9) && value >= 0x90))      /* cmp ; ldy ou lda d'un numéro d'état */
            out.values[out.count++] = (uint8_t)value;
    }
    return out;
}
static int near_limit(hd_picker *p, const hd_limits *limits, int otherwise)
{
    if (!limits->count || next(p) % 4 == 0)
        return otherwise;
    return limits->values[next(p) % limits->count] + (int)(next(p) % 4) - 2;
}
/* Un objet dont la sorte mène à la routine essayée, avec des valeurs voisines de celles du jeu. */
static void any_object(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t COUNTS[] = { 10, 16, 7, 15, 6, 13, 22, 11, 24, 27, 39 };
    hd_picker p = { .seed = random };
    uint32_t address = (uint32_t)r->pb << 16 | r->pc;
    hd_limits limits = limits_of(m, address);
    r->x = (uint16_t)(OBJECTS + next(&p) % 10 * OBJECT_SIZE);
    for (int family = 0; family <= 10; family++) {
        for (int number = 0; number < COUNTS[family]; number++) {
            hd_w8(m, r->x, 0x80 | (int)(next(&p) & 0x70) | family);
            hd_w8(m, r->x + OB_NUMBER, number);
            if (object_address(m, r->x) == address && next(&p) % 4)
                goto found;
        }
    }
found:;
    int family = hd_r8(m, r->x) & 15;
    for (uint32_t other = OBJECTS; other < OBJECTS_END; other += OBJECT_SIZE) {
        if (other == r->x || next(&p) % 3 == 0)
            continue;
        hd_w8(m, other, 0);
        if (next(&p) % 3 == 0) {                   /* un autre de la même famille : certains en cherchent un */
            hd_w8(m, other, 0x80 | family);
            hd_w8(m, other + OB_NUMBER, (int)(next(&p) % COUNTS[family]));
            hd_w16(m, other + OB_X, hd_r16(m, G_CAMERA_X_INT) + (int)(next(&p) % 256));
            hd_w16(m, other + OB_Y, near_limit(&p, &limits, (int)(next(&p) % 0xE0)) & 0xFF);
        }
    }
    uint16_t owner = object_owner(r->x);
    r->p |= F_M;
    r->p &= (uint8_t)~F_X;
    hd_w8(m, r->x + OB_IMAGE, (int)(next(&p) % 12));
    hd_w16(m, r->x + OB_FLAGS, next(&p) % 4 ? (int)(next(&p) & 0x40) | 4 : (int)(next(&p) & 0xFF));
    hd_w16(m, r->x + OB_X, hd_r16(m, G_CAMERA_X_INT) + (int)(next(&p) % 256));
    if (next(&p) % 4 == 0) {                       /* près d'un bord de l'image */
        int edge = near_limit(&p, &limits, 0x10);
        hd_w16(m, r->x + OB_X, hd_r16(m, G_CAMERA_X_INT) + (next(&p) % 2 ? edge : 0x100 - edge));
    } else if (next(&p) % 3 == 0)
        hd_w16(m, r->x + OB_X, hd_r16(m, owner + FT_X_INT) + (int)(next(&p) % 64) - 32);
    if (next(&p) % 3)
        hd_w16(m, r->x + OB_Y, near_limit(&p, &limits, (int)(next(&p) % 0xE0)) & 0xFF);
    else
        hd_w16(m, r->x + OB_Y, hd_r16(m, object_target(r->x) + FT_Y_INT) - (int)(next(&p) % 0x40));
    hd_w8(m, r->x + OB_TIME, next(&p) % 3 ? near_limit(&p, &limits, (int)(next(&p) % 0x60)) : (int)(next(&p) % 12));
    uint32_t table = 0;                            /* dernière trame d'une image dont la durée est dans une table : lda table,x */
    for (uint32_t at = address; at < address + 0x40 && !table; at++) {
        if (hd_r8(m, at) == 0xBF && hd_r8(m, at + 3) == 0x0F)
            table = hd_r24(m, at + 1);
    }
    if (table && next(&p) % 3 == 0)
        hd_w8(m, r->x + OB_TIME, hd_r8(m, table + hd_r8(m, r->x + OB_IMAGE)) - 1);
    hd_w16(m, r->x + OB_SPEED_X, next(&p) % 3 ? (int)(next(&p) % 0x800) - 0x400 : (int)(next(&p) % 3));
    hd_w16(m, r->x + OB_SPEED_Y, (int)(next(&p) % 0x800) - 0x400);
    hd_w8(m, G_FRAME, (int)next(&p));
    hd_w8(m, G_FLIGHT, next(&p) % 2 ? 2 : 0);
    hd_w8(m, I_FREEZE, next(&p) % 8 ? 0 : (int)(next(&p) & 0x8F));
    if (next(&p) % 4 && limits.count)
        hd_w8(m, owner + FT_STATE + 0u, limits.values[next(&p) % limits.count]);
    hd_w8(m, owner + FT_STATE_TIME + 0u, near_limit(&p, &limits, (int)(next(&p) % 0xC0)));
    if (next(&p) % 4 == 0)
        hd_w16(m, owner + FT_IMAGE + 0u, near_limit(&p, &limits, (int)(next(&p) % 0x80)) & 0xFF);
    if (next(&p) % 4 == 0)
        hd_w8(m, owner + FT_FRAME_TIME + 0u, near_limit(&p, &limits, 1));
    hd_w16(m, owner + FT_PHASE + 0u, (int)(next(&p) % 12));
    hd_w16(m, owner + FT_WORK_0 + 0u, (int)(next(&p) % 10));
    hd_w8(m, beam_of(owner) + BM_SIZE, near_limit(&p, &limits, (int)(next(&p) % 0x40)));
    hd_w8(m, beam_of(object_target(r->x)) + BM_SIZE, near_limit(&p, &limits, (int)(next(&p) % 0x40)));
}
/* Un objet quelconque vient de toucher ou d'être bloqué ; les places de la victime sont plus ou moins prises. */
static void any_beams(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    int x = hd_r16(m, I_CAMERA_X_INT), y = hd_r16(m, I_CAMERA_Y_INT);
    for (uint32_t beam = I_BEAM_1; beam <= I_BEAM_2; beam += I_BEAM_2 - I_BEAM_1) {
        hd_w16(m, beam, (int)(next(&p) % 7) | (next(&p) % 4 ? 0 : 0x100));
        hd_w16(m, beam + BM_X, x + (int)(next(&p) % 0x140) - 0x20);
        hd_w16(m, beam + BM_X2, x + (int)(next(&p) % 0x140) - 0x20);
        hd_w16(m, beam + BM_Y, y + (int)(next(&p) % 0x100));
        hd_w16(m, beam + BM_Y2, hd_r16(m, beam + BM_Y) + (int)(next(&p) % 0xC0));
        hd_w16(m, beam + BM_SIZE, (int)(next(&p) % (next(&p) % 2 ? 0x80 : 0x20)));
        hd_w16(m, beam + 0x0C, (int)(next(&p) % 0x300));
    }
    hd_w8(m, PLAYER_1 + FT_FACING, (int)(next(&p) & 0x40));
    hd_w8(m, PLAYER_2 + FT_FACING, (int)(next(&p) & 0x40));
    r->x = next(&p) & 1 ? I_BEAM_1 : I_BEAM_2;
}
static void any_beam(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t KINDS[] = { 1, 3, 2, 5, 4, 4, 6, 6 };
    uint32_t routine = r->pc & 0xFFFF;
    any_beams(m, r, random);
    r->p &= (uint8_t)~(F_M | F_X);
    hd_w8(m, r->x, KINDS[(routine == 0xA3EF ? 0 : routine == 0xA58F ? 2 : routine == 0xA78D ? 4 : 6) + (random >> 9 & 1)]);
}
static bool domain_matrix(const hd_machine *m, const hd_regs *r) { return (void)r, hd_r16(m, 0x3000) < 0x700; } /* dans les tables */
static void any_matrix(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)r;
    hd_picker p = { .seed = random };
    hd_w16(m, 0x3000, (int)(next(&p) % 0x380) * 2);
    hd_w16(m, 0x35ED, (int)(next(&p) % 0x202) - 0x101);
    hd_w16(m, 0x35F0, (int)(next(&p) % 0x202) - 0x101);
}
static void any_object_hit(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t COUNTS[] = { 10, 16, 7, 15, 6, 13, 22, 11, 24, 27, 39 };
    hd_picker p = { .seed = random };
    int family = (int)(next(&p) % 11), type = 0x80 | (int)(next(&p) & 0x70) | family, number = (int)(next(&p) % COUNTS[family]);
    r->x = (uint16_t)(OBJECTS + next(&p) % 10 * OBJECT_SIZE);
    r->y = object_target(r->x);
    r->p |= F_M;
    r->p &= (uint8_t)~F_X;
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
        uint32_t what = next(&p) % 8;
        if (what < 4)
            hd_w16(m, at, what == 0 ? 0x1586 : what == 1 ? 0x0D8A : what == 2 ? 0x0381 : 0);
    }
    hd_w16(m, r->x, number << 8 | type);
    hd_w16(m, r->x + OB_FLAGS, (int)(next(&p) & 0xFFFF));
    hd_w8(m, r->y + FT_HIT_STATE + 0u, type);
    hd_w8(m, r->y + FT_HIT_PHASE + 0u, number);
    hd_w8(m, r->y + FT_FLAGS_25 + 0u, (hd_r8(m, r->y + FT_FLAGS_25 + 0u) & 0x73) | (next(&p) % 3 ? 0x0C : 4));
    hd_w8(m, r->y + FT_FLAGS_27 + 0u, (int)(next(&p) & 0x20));
    hd_w8(m, I_FLIGHT, next(&p) % 2 ? 2 : 0);
    hd_w8(m, 0x30DC, (int)(next(&p) % 4));
    if (next(&p) % 4 == 0)                         /* près du bord gauche */
        hd_w16(m, object_owner(r->x) + FT_X_INT + 0u, (int)(next(&p) % 0x70));
    if (next(&p) % 4 == 0)
        hd_w16(m, object_owner(r->x) + FT_Y_INT + 0u, 0x90 + (int)(next(&p) % 0x20));
}
/* Deux combattants face à face, à portée, chacun avec ses deux rectangles d'attaque ; états et drapeaux qui décident de la suite. */
static void any_blows(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t STATES[] = { 0x20, 0x93, 0x94, 0xC0, 0xC1, 0xC2, 0xB7, 0xB0, 0xBF, 0x9A, 0xC4, 0x22 };
    hd_picker p = { .seed = random };
    (void)r;
    int x = 0x80 + (int)(next(&p) % 0x80), flight = next(&p) & 1, same = next(&p) % 2 == 0;
    hd_w8(m, I_FLIGHT, flight);
    for (uint16_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        uint32_t state = next(&p) % sizeof STATES, small = next(&p);
        hd_w8(m, fighter + (uint32_t)FT_STATE, same ? (flight ? 0xC0 + (int)(small & 1) : 0x20 + (int)(small % 0x74)) : STATES[state]);
        if (STATES[state] == 0xB7 || STATES[state] == 0xB0)
            hd_w8(m, fighter, STATES[state] == 0xB7 ? 5 : 4);
        hd_w16(m, fighter + (uint32_t)FT_X_INT, x + (int)(small % 24));
        hd_w16(m, fighter + (uint32_t)FT_Y_INT, 0xC0);
        hd_w8(m, fighter + (uint32_t)FT_FACING, small >> 5 & 7 ? (fighter == PLAYER_1 ? 0 : 0x40) : 0);
        hd_w8(m, fighter + (uint32_t)FT_FLAGS_25, 0x80 | (small >> 8 & 7 ? 0 : 0x08));
        hd_w8(m, fighter + (uint32_t)FT_CONTACTS, small >> 11 & 7 ? 0 : 0x08);
        for (uint32_t i = 0; i < 2; i++) {
            uint32_t box = fighter + FT_BOXES + 0x10u + 8 * i;
            int left = (int)(next(&p) % 32) - 32, top = -(int)(next(&p) % 32) - 32;
            hd_w16(m, box, left);
            hd_w16(m, box + 2, left + 0x28);
            hd_w16(m, box + 4, top);
            hd_w16(m, box + 6, top + 0x28);
        }
    }
    if (next(&p) % 8)
        hd_clear8(m, I_FLAGS, 0x10);
}
/* Les mêmes, l'un dans un état qui détruit les projectiles, et des projectiles sur lui. */
static void any_reflector(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t KINDS[] = { 0x0603, 0x0809, 0x000A, 0x0200, 0x0401 };
    any_blows(m, r, random);
    hd_picker p = { .seed = random ^ 0x5A5A };
    uint16_t fighter = next(&p) & 1 ? PLAYER_1 : PLAYER_2;
    hd_w8(m, fighter + (uint32_t)FT_STATE, next(&p) & 1 ? 0x9A : 0xC4);
    for (uint32_t at = OBJECTS + (next(&p) & 1 ? 0 : 0x40u); at < OBJECTS_END; at += OBJECT_SIZE) {
        hd_w16(m, at, KINDS[next(&p) % 5] | 0xC0 | (int)(next(&p) % 4 ? next(&p) % 2 * 0x10 : 0x20));
        hd_w8(m, at + OB_IMAGE, 0);
        hd_w16(m, at + OB_X, hd_r16(m, fighter + (uint32_t)FT_X_INT) + (int)(next(&p) % 48) - 24);
        hd_w16(m, at + OB_Y, hd_r16(m, fighter + (uint32_t)FT_Y_INT) - (int)(next(&p) % 64));
    }
    if (next(&p) & 1)
        hd_w16(m, OBJECTS + (fighter == PLAYER_1 ? 0u : 0x10u), 0);
}
/* Deux projectiles adverses de force égale ou non. */
static void any_objects_clash(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t KINDS[] = { 0x0201, 0x1208, 0x1308, 0x0200, 0x0303 };
    hd_picker p = { .seed = random };
    (void)r;
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t at = OBJECTS + next(&p) % 5 * 0x20 + i * 0x10;
        hd_w16(m, 0x30B4 + i * 2, (int)at);
        hd_w16(m, at, KINDS[next(&p) % 5] | 0xC0 | (int)(next(&p) % 3 * 0x10));
    }
}
static void any_music(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    for (uint32_t i = 0, count = next(&p) % 5; i < 4; i++)
        hd_w8(m, 0xC7 + i, i < count ? (int)(next(&p) % 0x80) : 0xFF);
    r->a = (uint16_t)next(&p);
}
/* Fin du combat : jauges de vie vides, combattants au sol ou non. */
static void any_ko(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    (void)r;
    int down = next(&p) & 1 ? 0x60 : 0;
    hd_w8(m, G_FLIGHT, next(&p) & 1);
    for (uint16_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        if (next(&p) % 4)
            hd_w16(m, fighter + 0x60u, 0);
        if (next(&p) % 4)
            hd_set8(m, fighter + (uint32_t)FT_FLAGS_28, 0x20);
        if (next(&p) % 4)
            hd_w8(m, fighter + (uint32_t)FT_STATE, down);
    }
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE)
        hd_clear8(m, at, 0x40);
}
/* Un combattant vient d'être touché, par un coup ou un projectile qui existent ; réserves et jauges près de leurs limites. */
static void any_hit(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t COUNTS[] = { 10, 16, 7, 15, 6, 13, 22, 11, 24, 27, 39 };
    static const uint16_t BLOWS[] = { 0x019C, 0x04A4, 0x00A3, 0x029C, 0x03A4, 0x05A4 };
    hd_picker p = { .seed = random };
    any_fighter(m, r, random >> 4);
    uint16_t attacker = fighter_opponent(r->x);
    uint32_t what = next(&p), small = next(&p), victim = r->x;
    int state = 0;
    for (int tries = 0; tries < 200; tries++) {
        int character = (int)(next(&p) % 10);
        state = (int)(next(&p) & 0xFF);
        if (routine_move_exists(m, character, state)) {
            hd_w8(m, attacker, character);
            hd_w16(m, attacker + (uint32_t)FT_STATE, what & 1 ? BLOWS[small % 6] : state | (int)(small % 8) << 8);
            break;
        }
    }
    int family = (int)(next(&p) % 11);
    bool object = hd_r8(m, victim + FT_FLAGS_25) & 4;
    hd_w8(m, victim + FT_HIT_STATE, object ? 0x80 | family : state);
    hd_w8(m, victim + FT_HIT_PHASE, object ? (int)(next(&p) % COUNTS[family]) : (int)(small % 8));
    if (what & 2)
        hd_w8(m, victim + FT_STATE, (int)(small >> 3 & 0xFF));
    if (what & 4)
        hd_w16(m, victim + FT_KI, (int)(next(&p) % 80));
    if (what & 8)
        hd_w16(m, victim + FT_DAMAGE, (int)(next(&p) % 80));
    if (what & 16)
        hd_w16(m, victim + FT_STUN, (int)(next(&p) % 40));
    if (what & 32)
        hd_w8(m, G_FLIGHT, (int)(small & 1));
    if (what & 64)
        hd_w8(m, victim + FT_CONTACTS + 1u, (int)(next(&p) & 0xFF));
}
/* Deux combattants près des bords de l'écran et du décor, avec ou sans recul. */
static void any_move(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t LIMITS[] = { 0x10, 0x1F0, 0xF0, 0x70, 0xDF, 0x11, 0x71, 0xD7 };
    static const uint16_t SCREENS[] = { 0x4000, 0xC000, 0x7000, 0xD800, 0x1100, 0xF000 };
    hd_picker p = { .seed = random };
    r->p &= (uint8_t)~(F_M | F_X);
    for (uint32_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        for (uint32_t i = 0; i < 2; i++) {
            uint32_t what = next(&p);
            int limit = LIMITS[next(&p) % 8] + (int)(next(&p) % 3) - 1;
            if (what & 1)
                hd_w16(m, fighter + (i ? FT_Y : FT_X) + 1, limit + (what & 2 ? hd_r16(m, (i ? G_CAMERA_Y : G_CAMERA_X) + 1) : 0));
            if (what & 4)
                hd_w16(m, fighter + (i ? FT_SPEED_Y : FT_SPEED_X), (int)(next(&p) % 0x801) - 0x400);
            hd_w16(m, fighter + (i ? FT_RECOIL_Y_TIME : FT_RECOIL_X_TIME), what & 0x38 ? 0 : (int)(next(&p) % 3));
            hd_w16(m, fighter + (i ? FT_RECOIL_Y : FT_RECOIL_X), (int)(next(&p) % 0x801) - 0x400);
            if (what & 0x40)
                hd_w16(m, fighter + (i ? FT_SCREEN_Y : FT_SCREEN_X), SCREENS[next(&p) % 6] + (int)(next(&p) % 3) - 1);
        }
        if (next(&p) % 4 == 0)
            hd_w16(m, fighter + FT_KI, (int)(next(&p) % 2));
    }
}
/* L'ordinateur : niveau, action, étape et compteurs près des limites que son code compare, deux combattants plus ou moins proches. */
static void any_ai(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t TIMES[] = { 0x1E, 0x3C, 0x5A, 0x78, 0x96, 0xF0, 4, 8, 0x0A, 0x14, 6, 0x0C, 0x12, 0x40, 0x60, 0xB4, 0x80, 0xA0, 0xC0, 0xFA, 0xFF };
    static const uint8_t OWN[] = { 0, 0x60, 0x40, 0x84, 0x1F, 0x0E, 0x10, 0x12, 0x73, 0xFE, 0xFF, 0xE0, 0xE5, 0xE8, 0xA5, 0x94, 0xA9, 0x71, 5 };
    static const uint8_t OTHER[] = { 0, 0x40, 0x84, 0x7F, 0x0C, 0x71, 0x95, 0x98, 0x1E, 0x12, 0x11, 0x94, 0xA5, 0xA7, 0x0D, 0x1B };
    static const uint8_t FAR[] = { 0x3F, 0x7F, 0xBF, 0x30, 0x60, 0x80 };
    hd_picker p = { .seed = random };
    read_compared_values(m, &p, (uint32_t)r->pb << 16 | r->pc);
    any_fighter(m, r, random >> 5);
    r->p = (uint8_t)((r->p | F_M) & ~(F_X | F_C));
    uint32_t fighter = r->x, other = fighter_opponent(r->x), what = next(&p), small = next(&p);
#define TIME() (TIMES[next(&p) % sizeof TIMES] + (int)(next(&p) % 3) - 1)
    hd_w8(m, fighter + FT_LEVEL, (int)(next(&p) % 5));
    hd_w8(m, fighter + FT_AI_FLAGS, small % 5 ? 0x80 : 0);
    hd_w8(m, fighter + FT_AI_ACTION, (int)(next(&p) & 0xFF));
    hd_w8(m, fighter + FT_STATE_COUNT, small & 0x100 ? (int)(small % 4) : (int)(small % 13));
    for (uint32_t i = FT_AI_OBJECT_TIME; i <= FT_AI_CALM_TIME; i++)
        hd_w8(m, fighter + i, TIME());
    hd_w16(m, fighter + FT_AI_STEP_TIME, what & 1 ? TIME() : what & 2 ? 0 : (int)(small & 0x3F));
    if (what & 4)
        hd_w8(m, fighter + FT_STATE, OWN[next(&p) % sizeof OWN]);
    if (what % 7 == 0) {                                     /* une des techniques que $2A:AAC7 charge */
        uint32_t list = 0x2A0000 | hd_r16(m, 0x2AAB27 + hd_r8(m, fighter) % 10u * 2);
        hd_w8(m, fighter + FT_STATE, hd_r8(m, list + (next(&p) & 1 && hd_r8(m, list + 1) ? 1u : 0u)));
        hd_w16(m, fighter + FT_STATE_TIME, (next(&p) & 1 ? 0x20 : 0x2C) + (int)(next(&p) % 3) - 1);
    }
    if (what & 8)
        hd_w8(m, other + FT_STATE, what & 16 ? OTHER[next(&p) % sizeof OTHER] : (int)(next(&p) & 0xFF));
    if (what & 32)
        hd_w16(m, fighter + FT_STATE_TIME, next(&p) & 1 ? 0x20 + (int)(next(&p) % 14) : (int)(next(&p) % 3));
    if (what & 64)
        hd_w8(m, fighter + FT_PHASE, (int)(next(&p) % 9));
    hd_w8(m, G_FLIGHT, small & 0x200 ? 2 : 0);
    hd_w8(m, I_FREEZE, small & 0x400 ? 6 : 0);
    static const uint16_t LUCK[] = { 0x2000, 0x5000, 0xA000, 0xF000 };
    hd_w16(m, G_RANDOM, small & 0x1000 ? LUCK[hd_r8(m, fighter + FT_LEVEL) & 3] + (int)(next(&p) % 3) - 1 : (int)(next(&p) << 1 | (small & 1)));
    hd_w8(m, G_FRAME, (int)(next(&p) & (small & 0x800 ? 0xFF : 0x3F)));
    if (what & 0x180) {
        int side = next(&p) & 1 ? 1 : -1, x = 0x100 + (int)(next(&p) % 0xE0) - 0x70;
        uint32_t near = next(&p);
        hd_w16(m, fighter + FT_X_INT, near % 4 ? x : near & 8 ? 0x3F + (int)(near >> 4 & 1) : 0x1BF + (int)(near >> 4 & 1));
        hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + side * (FAR[next(&p) % 6] + (int)(next(&p) % 3) - 1));
        hd_w16(m, fighter + FT_Y_INT, next(&p) & 1 ? 200 : 0xA0);
        hd_w16(m, other + FT_Y_INT, next(&p) & 1 ? 0xB0 - (int)(next(&p) & 1) : hd_r16(m, fighter + FT_Y_INT) + side * (0x1F + (int)(next(&p) & 1)));
    }
    if (what & 0x200)
        hd_w8(m, fighter + FT_FACING, (int)(next(&p) & 0x40));
    if (what & 0x400)
        hd_w16(m, fighter + FT_KI, 0x50 + (int)(next(&p) & 1));
    if (what & 0x800)
        hd_w8(m, fighter + FT_WORK_3, 1 << next(&p) % 6);
    if (what & 0x1000)
        hd_w8(m, fighter + FT_FRAME_TIME, 0xF0);
    if (what & 0x2000)
        hd_w8(m, fighter + FT_SITUATION + 2u, 0x40);
    small = next(&p);
    if (small % 3 == 0) {
        hd_w8(m, fighter + FT_STATE, 0xA9);
        hd_w8(m, fighter + FT_ANIMATION_SET, 9);
    }
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
        uint32_t family = next(&p) % 11;
        hd_w16(m, at, small & 8 ? 0 : (int)((next(&p) % OBJECT_KINDS[family]) << 8 | family | (next(&p) & 3 ? 0 : 0xC0)));
        hd_w16(m, at + OB_X, hd_r16(m, fighter + FT_X_INT) + (next(&p) & 1 ? 1 : -1) * (FAR[next(&p) % 6] + (int)(next(&p) % 3) - 1));
        hd_w16(m, at + OB_Y, hd_r16(m, fighter + FT_Y_INT) + (int)(next(&p) % 0x60) - 0x30);
    }
#undef TIME
    r->a = (uint16_t)(next(&p) & 0xFF);
    r->y = (uint16_t)other;
}
/* Avec un projectile dans Y. */
static void any_ai_object(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_ai(m, r, random);
    r->y = (uint16_t)(OBJECTS + (random >> 9) % 5 * 0x20 + (r->x == PLAYER_1 ? OBJECT_SIZE : 0u));
}
/* Les outils des objets, sur un objet quelconque. */
static void any_object_tool(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_object(m, r, random);
    hd_w16(m, 0x00, (int)(random >> 5 & 0x3F));
    hd_w16(m, 0x02, (int)(random >> 11 & 0x3F) - 0x20);
    r->a = hd_r8(m, object_owner(r->x) + FT_STATE + 0u);
    r->y = random & 0x100 ? object_owner(r->x) : (uint16_t)(OBJECTS + (r->x & OBJECT_SIZE));
    if (random & 0x200)
        hd_w16(m, OBJECTS + (random >> 10) % 10 * OBJECT_SIZE, 0x0B81 + (int)((random >> 14) % 3) * 0x100);
    if (random & 0x20000)
        hd_w8(m, r->x + OB_TIME, (int)(random >> 18 & 15));
}
static void any_duel_end(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_fighter(m, r, random);
    r->p |= F_M;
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
static void any_number(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_fighter(m, r, random);
    r->a = (uint16_t)((random >> 8) % 390);
    r->y = 0x6C00;
}
static void any_flash(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_fighter(m, r, random);
    r->a = (uint16_t)(random >> 8);
    r->y = random & 2 ? 0x100 : 0x180;
}
static void any_blow(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_fighter(m, r, random);
    hd_w16(m, 0x00, (int)(random >> 8 & 0x7F));
    hd_w16(m, 0x02, random & 2 ? 0x1B : 0x75);
    hd_w16(m, 0x04, (int)(random & 0x40));
    hd_w16(m, 0x06, (int)(random >> 16 & 0x7FF));
    hd_w16(m, 0x08, (int)(random >> 12 & 0xFFFF));
    hd_w16(m, 0x0A, (int)(random >> 24 & 15));
}
static void any_word_on_screen(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)m;
    r->a = (uint16_t)(random % 3);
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

enum { ZOOM_LAST = 0x05FF };
static bool domain_zoom(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    for (uint32_t at = 0x304A; at < 0x3058; at += 2) {
        if (!hd_r16(m, at) || (hd_r16(m, at) > ZOOM_LAST && hd_r16(m, at) < 0x1680))
            return false;
    }
    return true;
}
static void any_zoom(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    (void)r;
    for (uint32_t i = 0; i < 7; i++)
        hd_w16(m, 0x304A + i * 2, next(&p) % 4 ? 1 + (int)(next(&p) % (next(&p) & 1 ? ZOOM_LAST : 0x0200)) : 0x1680 + (int)(next(&p) % 3));
    hd_w16(m, 0x3046, (int)(next(&p) & 0xFFFF));
    r->p = (uint8_t)((r->p | F_M) & ~F_X);
}

/* Un changement de décor à un moment quelconque : positions proches des limites que les étapes comparent. */
static void any_change(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t PLACES[] = { 0x40, 0xC0, 0x140, 0x1C0, 0xFF40, 0xB0, 0xB8, 0xA8, 0, 0x100, 0x1A0, 0xFFE0 };
    static const uint16_t WINDOWS[] = { 0x4000, 0x5010, 0x6020, 0x7030, 0, 0xFFFF, 0xF000, 0x17 };
    static const uint16_t LINES[] = { 0xFF00, 0xFF18, 0xE8FF, 0x00FF, 0xFF17, 0x0000, 0xE700 };
    static const uint16_t SENT[] = { 0, 0x800, 0xB800, 0xC000, 0xC800, 0xBFFF };
    hd_picker p = { .seed = random };
    int stage = (int)(next(&p) % 18), step = (int)(next(&p) % 37);
    r->p |= F_M;
    r->a = (uint16_t)(next(&p) % 3);
    r->x = next(&p) & 1 ? PLAYER_1 : PLAYER_2;
    hd_w16(m, G_LAUNCHED, next(&p) & 1 ? 0x100 : 0);
    hd_w16(m, G_LAUNCH_WAY, (int)(next(&p) & 3) << 6);
    hd_w16(m, G_STAGE, stage);
    hd_w16(m, G_FLIGHT, hd_r16(m, 0x00BA4E + (uint32_t)stage * 2));
    hd_w16(m, G_NEXT_STAGE, (int)(next(&p) % 18));
    hd_w8(m, G_CIRCUIT, (int)(next(&p) % 25));
    hd_w8(m, G_DEMO, next(&p) % 4 == 0);
    for (uint32_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        static const uint8_t POSITIONS[] = { FT_SCREEN_X + 1, FT_SCREEN_Y + 1, FT_X_INT, FT_Y_INT };
        for (int i = 0; i < 4; i++) {
            if (next(&p) & 3)
                hd_w16(m, fighter + POSITIONS[i], PLACES[next(&p) % 12] + ((int)(next(&p) % 5) - 2) * (next(&p) & 1 ? 8 : 1));
        }
        hd_w8(m, fighter + FT_WORK_0, 0x26 + (int)(next(&p) % 4));
        hd_w8(m, fighter + FT_WORK_1, 0);
    }
    hd_w8(m, G_FIGHT_STEP, (int)(next(&p) & 0xC0) | (next(&p) & 1 ? step : 3 + (int)(next(&p) % 8)));
    hd_w8(m, G_FIGHT_STEP + 1, 1 + (int)(next(&p) % 3));
    hd_w8(m, 0x36, next(&p) & 7 ? 1 : 2);
    hd_w16(m, P_WH0, WINDOWS[next(&p) % 8]);
    hd_w8(m, P_WOBJSEL, next(&p) & 1 ? 0xF0 : 0xA0);
    hd_w16(m, 0xAF, SENT[next(&p) % 6]);
    hd_w8(m, G_FADE_LEVEL, (int)(next(&p) % 18));
    hd_w16(m, G_PALETTES, (int)next(&p));          /* couleur du fond */
    hd_w8(m, 0x057C, (int)(next(&p) % 14));        /* cycles de 14 images du décor 16 */
    hd_w8(m, 0x057D, (int)(next(&p) % 14));
    if (next(&p) & 1) {
        int all = LINES[next(&p) % 7], other = next(&p) % 4 ? -1 : (int)(next(&p) % 0xC0);
        for (int i = 0; i < 0xC0; i++)
            hd_w16(m, (i < 0x60 ? WINDOW_TOP : WINDOW_BOTTOM - 0xC0) + 2 * (uint32_t)i, i == other ? LINES[next(&p) % 7] : all);
    }
}
/* Une trame de combat ; Start est pressé une fois sur deux, en pause ou non. */
static void any_frame(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)r;
    hd_w8(m, I_PAUSE, random & 1);
    hd_w8(m, G_NEW_PADS + (random & 2) + 1, random & 4 ? 0x10 : 0);
}
/* Une étape donnée : la même chose, et son numéro. */
static void any_step(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_change(m, r, random);
    uint32_t first = random >> 8;
    for (uint32_t i = 0; i < 37; i++) {
        uint32_t step = (first + i) % 37;
        if (hd_r16(m, 0x0E8387 + step * 2) == r->pc) {
            hd_w8(m, G_FIGHT_STEP, (hd_r8(m, G_FIGHT_STEP) & 0xC0) | (int)step);
            return;
        }
    }
}
/* Voix à un moment quelconque, avec un processeur sonore qui peut cesser de répondre. */
static void any_voice(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t STATES[] = { 0, 1, 2, 2, 3, 4, 5, 6, 6, 0x7F, 0x80, 0xFF };
    hd_picker p = { .seed = random };
    hd_console *console = (hd_console *)m;
    r->p |= F_M;
    hd_w8(m, 0x0671, STATES[next(&p) % 12]);
    hd_copy(m, 0xD7, 0x00DB98 + next(&p) % 48 * 3, 3);
    hd_w16(m, 0x0672, (int)(next(&p) % (next(&p) & 1 ? 90 : 4)));
    hd_w16(m, 0x0674, 0x3700);
    hd_w16(m, 0x0676, 0x36F0 + (int)(next(&p) % 0x20));
    hd_w16(m, 0x067B, (int)(next(&p) % 0x300));
    hd_w16(m, 0x067D, hd_r16(m, 0x067B) + (int)(next(&p) % 5) - 2);
    console->apu_answers = (uint16_t)(next(&p) & 1 ? 0 : 1 + next(&p) % (next(&p) & 1 ? 86 : 5));
    console->apu_silent = false;
}
static void any_name(hd_machine *m, hd_regs *r, uint32_t random)
{
    r->a = (uint16_t)(random % 11);
    r->y = random & 0x100 ? 0x70CC : 0x70E2;
    hd_w8(m, G_DEMO, random >> 9 & 1);
    hd_w8(m, G_GAME_TYPE, random >> 10 & 1);
}
static void any_colors(hd_machine *m, hd_regs *r, uint32_t random)
{
    (void)r;
    int from = (int)(random & 0xF8), down = (int)(random >> 16 & 1), target = down ? 6 : 16;
    hd_w16(m, 0x00, from);
    hd_w16(m, 0x02, from + 2 + (int)(random >> 8 & 0x7E));
    hd_w16(m, 0x04, target);
    hd_w16(m, 0x06, down);
    hd_w16(m, 0x08, 1 + (int)(random >> 17 & 3));
    hd_w8(m, G_FADE_LEVEL, target + (int)(random >> 20 & 7) - 3);
}
static void any_start(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    r->p |= F_M;
    r->x = next(&p) & 1 ? PLAYER_1 : PLAYER_2;
    r->a = (uint16_t)(next(&p) % 10);
    hd_w8(m, 0x33, (int)(next(&p) % 3));
    hd_w8(m, 0x62, (int)next(&p));
    hd_w8(m, 0x63, (int)next(&p));
    hd_w8(m, G_DEMO, next(&p) % 4 == 0);
    hd_w8(m, G_GAME_TYPE, (int)(next(&p) % 4));
    hd_w16(m, 0x1B28, (int)(next(&p) % 16));
    hd_w8(m, 0x1AD7, (int)(next(&p) % 11));
    hd_w8(m, 0x1B86, (int)(next(&p) % 2));
    hd_w8(m, 0x1B88, (int)(next(&p) % 2));
    hd_w8(m, G_CIRCUIT, (int)(next(&p) % 26));
    hd_w8(m, PLAYER_1, (int)(next(&p) % 10));
    hd_w8(m, PLAYER_2, next(&p) & 1 ? hd_r8(m, PLAYER_1) : (int)(next(&p) % 10));
}

#define ROUTINE(processor, at, function, ...) \
    { .cpu = processor, .address = at, .name = #function, .run = run_##function, __VA_ARGS__ } /* suit : outputs */
#define MAIN(...) ROUTINE(CPU_MAIN, __VA_ARGS__)
/* Copie d'une routine dans l'original, ou variante dont une donnée est fixée : même fonction C, autre adaptateur. */
#define COPY(at, function, adapter, ...) { .cpu = CPU_MAIN, .address = at, .name = #function, .run = run_##adapter, __VA_ARGS__ }
#define TECHNIQUE .arguments = any_technique
#define SA1(...) ROUTINE(CPU_SA1, __VA_ARGS__)
#define SCRATCH(...) .scratch = { __VA_ARGS__ }
#define STATE_SCRATCH SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, LZSS_SCRATCH)
#define STATE(at, function) MAIN(at, function, "Y", STATE_SCRATCH, .exit = EXIT_PLP, .wide = 1, .domain = domain_run_state, .arguments = any_running)
/* États des personnages : une ligne par adresse de HD_CHARACTER_STATES. */
#define CHARACTER_STATE(at, function) \
    { .address = at, .name = #function, .run = run_##at, .cpu = CPU_MAIN, .outputs = "Y", STATE_SCRATCH, .exit = EXIT_PLP, .wide = 1, \
      .domain = domain_run_state, .arguments = any_running },
/* Routines d'objet : une ligne par adresse de HD_OBJECT_ROUTINES. Elles rendent la main au milieu de la boucle. */
#define OBJECT_ROUTINE(at, function) \
    { .address = at, .name = #function, .run = run_##at, .cpu = CPU_MAIN, .outputs = "XYm", STATE_SCRATCH, .exit = 0xB47D, .wide = 1, \
      .quiet = 1, .domain = domain_object_step, .arguments = any_object },
/* L'ordinateur. Une ligne par action de la table $2A:AE91, toutes jouées par la même fonction. */
#define AI(at, function, given, ...) \
    MAIN(at, function, given, SCRATCH({ 0x00, 0x07 }, { 0x10, 0x11 }, { 0x64, 0x65 }), .domain = domain_commands, .arguments = any_ai, __VA_ARGS__)
#define AI_PART(at, function, given, ...) \
    MAIN(at, function, given, SCRATCH({ 0x00, 0x07 }, { 0x10, 0x11 }, { 0x64, 0x65 }), __VA_ARGS__)
#define AI_ACTION(at) AI(at, ai_action, "Y", .exit = EXIT_PLP)
#define OBJECT_TOOL .domain = domain_object_tool, .arguments = any_object_tool
#define OBJECT_HIT SCRATCH({ 0x3000, 0x3003 }, { 0x3064, 0x3065 }), .arguments = any_object_hit
#define LZSS_SCRATCH { 0xBD, 0xC4 }
#define FIGHT_SCRATCH SCRATCH({ 0x00, 0x1B }, { 0x64, 0x6A }, { 0xDA, 0xDC }, { 0xBD, 0xC6 }, { 0x3000, 0x301F })
#define CHANGE FIGHT_SCRATCH, .wide = 1, .domain = domain_change, .arguments = any_change
#define FIGHT_STEP(at, function) MAIN(at, function, "XY", FIGHT_SCRATCH, .wide = 1, .domain = domain_step, .arguments = any_step),
#define START FIGHT_SCRATCH, .wide = 1, .domain = domain_start, .arguments = any_start
#define BEAM_SCRATCH SCRATCH({ 0x3000, 0x301F })
/* Arguments d'un sprite en page directe du S-CPU : une liste d'entrées en ROM. */
static bool domain_sprite_asked(const hd_machine *m, const hd_regs *r)
{
    int bank = hd_r8(m, 0x02);
    return (bank == 2 || bank == 6) && hd_r16(m, 0x00) >= 0x8000 && hd_r16(m, 0x00) < 0xF000 && domain_oam(m, r);
}
static bool domain_oam_main(const hd_machine *m, const hd_regs *r) { return domain_oam(m, r); }

/* Suites de couleurs : une des quatre tables du jeu, à une de ses images. */
static bool domain_scripts(const hd_machine *m, const hd_regs *r)
{
    static const uint32_t TABLES[] = { 0x02946A, 0x029476, 0x02B9DD, 0x02B9E9 };
    (void)r;
    for (uint32_t script = 0x1A10; script < 0x1A1C; script += 6) {
        uint32_t table = hd_r24(m, script + 3);
        bool known = !(hd_r8(m, script) & 0x80);
        for (int i = 0; i < 4; i++)
            known |= table == TABLES[i] && hd_r8(m, script + 2) < hd_r8(m, table);
        if (!known)
            return false;
    }
    return true;
}
/* Écrans hors combat : des boutons, et la variable que l'écran change, dans ses bornes. */
enum { TEST_LINES = 0x70, VOICE_FIRST = 0x50 };
static void any_buttons(hd_machine *m, hd_picker *p)
{
    static const uint16_t BUTTONS[] = { 0, BUTTON_A, BUTTON_B, BUTTON_X, BUTTON_START, BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT };
    for (uint32_t player = 0; player < 2; player++) {
        uint16_t button = BUTTONS[next(p) % 9];
        hd_w16(m, G_NEW_PADS + player * 2, next(p) % 4 ? button : 0);
        hd_w16(m, G_HELD_PADS + player * 2, button);
    }
    hd_w8(m, G_REPEAT_TIMES_1, (int)(next(p) % 12));
    hd_w8(m, G_REPEAT_TIMES_2, (int)(next(p) % 12));
}
static void in_mode(hd_machine *m, hd_regs *r, int mode, int step)
{
    hd_w8(m, G_FRAME_MODE, mode);
    hd_w16(m, M_STEP, step);
    r->p = (uint8_t)((r->p | F_M) & ~F_X);
}
static void any_setting(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, 6, 16);
    any_buttons(m, &p);
    hd_w8(m, S_SETTING, (int)(next(&p) % 5));
    hd_w8(m, S_SETTING_SHOWN, (int)(next(&p) % 5));
    for (uint32_t player = 0; player < 2; player++) {
        hd_w16(m, M_KI_1 + player * 6, (int)(next(&p) % 91) * 10);
        hd_w16(m, M_ATTACK_1 + player * 6, (int)(next(&p) % 11));
        hd_w16(m, M_DEFENSE_1 + player * 6, (int)(next(&p) % 6));
    }
    hd_w16(m, M_LEVEL, 1 + (int)(next(&p) % 4));
    hd_w16(m, M_MUSIC, (int)(next(&p) % 11));
}
static void any_choice(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, 6, 2);
    any_buttons(m, &p);
    uint32_t alone = next(&p) % 4;                 /* deux fois sur quatre, contre l'ordinateur */
    hd_w16(m, M_ALONE_1, alone == 1);
    hd_w16(m, M_ALONE_2, alone == 2);
    for (uint32_t at = 0; at < 8; at += 4) {
        int place = (int)(next(&p) % 10), rolls = next(&p) % 4 == 0;
        if (!rolls && next(&p) % 3 == 0)
            place |= CHOSEN;
        hd_w16(m, S_CURSOR + at, place);
        hd_w16(m, S_CURSOR_SHOWN + at, next(&p) % 8 ? place : (int)(next(&p) % 10));
        hd_w16(m, S_ROULETTE + at, rolls);
        hd_w16(m, S_ROULETTE_TIME + at, 1 + (int)(next(&p) % (next(&p) & 1 ? 2 : 128)));
    }
}
static void any_stage_choice(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, 6, 13);
    any_buttons(m, &p);
    hd_w16(m, O_KNOCK_AWAY, next(&p) & 1);
    int count = hd_r16(m, O_KNOCK_AWAY) ? 14 : 5;
    hd_w16(m, S_STAGE, (int)next(&p) % count);
    hd_w16(m, S_STAGE_SHOWN, (int)next(&p) % count);
}
static void any_option(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, 4, 13);
    any_buttons(m, &p);
    hd_w8(m, O_LINE, (int)(next(&p) % 6));
    hd_w8(m, O_LINE_SHOWN, (int)(next(&p) % 6));
    hd_w16(m, O_SOUND, (int)(next(&p) % 0x78));
    hd_w16(m, O_MUSIC, 1 + (int)(next(&p) % 20));
    r->x = 0x80;                                   /* reste de l'affichage du logo, dont dépend la voix essayée */
}
static void any_text(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t TEXTS[] = { 0x8B7A, 0x8B7E, 0x8B86, 0x8B8A };
    hd_picker p = { .seed = random };
    in_mode(m, r, 4, 13);
    bool page = next(&p) % 4 == 0;                 /* la page des réglages, seule à changer de ligne */
    hd_w16(m, 0x00, page ? 0x80AA : hd_r16(m, 0x020000u | TEXTS[next(&p) % 4]));
    hd_w8(m, 0x02, page ? 6 : 2);
    r->x = (uint16_t)(next(&p) % 0x1000 & ~1u);
}

/* Une trame de l'introduction ou du titre, à une étape quelconque, près d'une limite de durée. */
static void any_screen(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    int mode = hd_r8(m, G_FRAME_MODE);
    if (mode != 4 && mode != 5)
        return;
    in_mode(m, r, mode, (int)(next(&p) % (mode == 4 ? 17 : 10)));
    any_buttons(m, &p);
    if (next(&p) & 1)
        hd_w16(m, M_TIME, (int)(next(&p) % 4));
    if (next(&p) & 1)
        hd_w8(m, G_FADE_STEP, (int)(next(&p) % 16));
    hd_w8(m, G_GAME_TYPE, (int)(next(&p) % 5));
}

/* Restes d'un autre écran, ou mémoire à la mise sous tension : une préparation doit remettre elle-même à zéro ce qui lui sert. */
static void any_leftovers(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint32_t PLACES[][2] = {
        { 0x60, 0x62 }, { 0x6A, 0x6C }, { 0xB3, 0xB7 }, { 0x0100, 0x0500 }, { G_SCROLLS, G_SCROLLS + 16 }, { 0x0546, 0x054E }, { 0x0683, 0x0698 },
        { 0x19A4, 0x19A8 }, { MENU_VARIABLES, M_ALONE_1 }, { S_TIME_LEFT, M_KI_1 }, { M_MUSIC, MENU_VARIABLES_END }, { OBJECTS, OBJECTS_END },
        { TEXT_MAP, TEXT_MAP + 0x2000 }
    };
    hd_picker p = { .seed = random };
    (void)r;
    for (unsigned i = 0; i < sizeof PLACES / sizeof *PLACES; i++) {
        for (uint32_t at = PLACES[i][0]; at < PLACES[i][1]; at++)
            hd_w8(m, at, (int)next(&p));
    }
    hd_w16(m, 0x1B28, (int)(next(&p) % 16));       /* combat de l'histoire, qui en compte seize */
}
static void any_map(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_leftovers(m, r, random);
    r->x = (uint16_t)(random >> 8 & 0xFF8);
    r->y = (uint16_t)(random >> 20 & 0xFFF);
}

static bool domain_story(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r16(m, 0x1B28) < 16; }

/* --- Tournoi et répliques */
enum { TEXT_COUNT = 0x7A };                            /* textes de la table $06:8386 */

/* Une fois sur deux, des couleurs quelconques, montrées et gardées pour les fondus : un fondu trop court ou trop long se voit alors. */
static void any_palettes(hd_machine *m, hd_picker *p)
{
    enum { KEPT = 0x0300, SIZE = 0x0200 };
    uint32_t first = next(p) % 4 ? KEPT : G_PALETTES;
    if (next(p) & 1)
        for (uint32_t i = 0; i < SIZE; i += 2)
            hd_w16(m, first + i, (int)(next(p) & 0x7FFF));
}
static void any_dialogue_part(hd_machine *m, hd_picker *p)
{
    static const uint8_t STATES[] = { DIALOGUE_WRITES, DIALOGUE_WRITES, DIALOGUE_DONE, DIALOGUE_TURNED, DIALOGUE_WAITS };
    hd_w16(m, D_TEXT, (int)(next(p) % TEXT_COUNT));
    hd_w16(m, D_STATE, STATES[next(p) % 5]);
    hd_w16(m, D_NEXT, (int)(next(p) % 40) - 1);
    hd_w16(m, D_COLUMN, (int)(next(p) % 60) - 1);
    hd_w16(m, D_DELAY, (int)(next(p) % 7));
    hd_w16(m, D_FAST, next(p) & 1);
    hd_w16(m, D_SECOND_PAGE, next(p) & 1);
    hd_w16(m, D_BLINK, (int)(next(p) % 24));
}
static void any_dialogue(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    any_buttons(m, &p);
    any_dialogue_part(m, &p);
    r->p = (uint8_t)((r->p | F_M) & ~F_X);
}
static void any_bracket(hd_machine *m, hd_picker *p)
{
    for (unsigned i = 0; i < ENTRANTS; i++) {
        hd_w16(m, T_ENTRANT + i * 2, (int)(next(p) % 10) | (next(p) & 1 ? T_COMPUTER : 0));
        hd_w8(m, T_BRACKET + i, (int)i);
    }
    for (uint32_t match = 0; match < MATCHES; match++)
        hd_w8(m, T_WINNERS + match, hd_r8(m, T_BRACKET + match * 2 + (next(p) & 1)));
}
static void any_entry(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t BUTTONS[] = { BUTTON_Y, BUTTON_UP, BUTTON_DOWN, BUTTON_X };
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_ENTRY, next(&p) % 8 ? 2 : (int)(next(&p) % 6));
    any_buttons(m, &p);
    if (next(&p) & 1)
        hd_w16(m, G_NEW_PADS + (next(&p) & 2), BUTTONS[next(&p) % 4]);
    any_bracket(m, &p);
    hd_w16(m, T_CURRENT, (int)(next(&p) % ENTRANTS));
    hd_w16(m, T_COUNT, next(&p) % 3 ? 0 : (int)(next(&p) % (next(&p) & 1 ? 3 : 0x41)));
    hd_w16(m, T_ROULETTE, next(&p) % 3 ? 0 : 0x30);
    hd_w16(m, T_ROULETTE_TIME, 1 + (int)(next(&p) % 3));
    hd_w16(m, T_CURSOR_AGE, (int)(next(&p) % 16));
    hd_w16(m, T_AUTO, next(&p) % 4 == 0);
    static const uint8_t TIMES[] = { 0, 1, 14, 15, 16, 0xDE, 0xDF };
    hd_w16(m, T_AUTO_TIME, TIMES[next(&p) % 7]);
    any_palettes(m, &p);
}
static void any_match(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t ENDS[] = { 0x3F, 0x3F, 0x37, 0x3F, 0x37, 0x3C, 0x3C, 7 };
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_TABLE, (int)(next(&p) % 16));
    any_buttons(m, &p);
    if (next(&p) % 4 == 0)
        hd_w16(m, G_NEW_PADS + (next(&p) & 2), BUTTON_SELECT);
    any_bracket(m, &p);
    any_dialogue_part(m, &p);
    int match = (int)(next(&p) % 8), end = ENDS[match];
    hd_w16(m, T_MATCH, match);
    hd_w16(m, T_CURRENT, ENTRANTS);
    hd_w16(m, T_LINE_END, end);
    hd_w16(m, T_LINE, (int)next(&p) % (end + 1));
    hd_w16(m, T_COUNT, hd_r16(m, T_LINE));
    hd_w16(m, T_LINE_TIME, (int)(next(&p) % 4));
    hd_w16(m, T_SWAPPED, next(&p) & 1);
    hd_w16(m, T_WINNER, next(&p) & 1);
    hd_w16(m, T_BLINK, next(&p) & 1);
    hd_w16(m, T_BLINK_TIME, (int)(next(&p) % 15));
    hd_w8(m, P_INIDISP, next(&p) & 1 ? 0 : (int)(next(&p) % 16));
    if (next(&p) % 3 == 0)
        hd_w8(m, G_FRAME, 0);
    hd_w8(m, G_FADE_STEP, next(&p) & 1 ? 15 : (int)(next(&p) % 16));
    hd_w16(m, PLAYER_1 + FT_KI, next(&p) & 1 ? 0 : 400);
    hd_w16(m, PLAYER_2 + FT_KI, next(&p) & 1 ? 0 : 400);
    any_palettes(m, &p);
}
static void any_result(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t COUNTS[] = { Q_WINS_1, Q_WINS_2, Q_LOSSES_1, Q_LOSSES_2, Q_DRAWS_1, Q_DRAWS_2 };
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_QUOTE, (int)(next(&p) % 9));
    any_buttons(m, &p);
    any_dialogue_part(m, &p);
    for (int i = 0; i < 6; i++)
        hd_w16(m, COUNTS[i], next(&p) % 3 ? (int)(next(&p) % 100) : 99);
    hd_w16(m, PLAYER_1 + FT_KI, next(&p) % 3 ? 0 : 400);
    hd_w16(m, PLAYER_2 + FT_KI, next(&p) % 3 ? 0 : 400);
    hd_w8(m, PLAYER_1, (int)(next(&p) % 10));
    hd_w8(m, PLAYER_2, (int)(next(&p) % 10));
    hd_w8(m, 0x1AFF, (int)(next(&p) % 10));
    hd_w8(m, 0x1B01, (int)(next(&p) % 10));
    hd_w16(m, M_ALONE_1, next(&p) & 1);
    hd_w16(m, M_ALONE_2, next(&p) & 1);
    any_palettes(m, &p);
}
static bool domain_frame_at(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r16(m, 0x10) < 0x6000 && hd_r16(m, 0x00) < 0x0800; }
static bool domain_name_at(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r16(m, 0x00) < 0x0800; }
static bool domain_label(const hd_machine *m, const hd_regs *r) { return !(r->a & 0x78) && domain_oam(m, r); }
static bool domain_number(const hd_machine *m, const hd_regs *r) { (void)m; return ((r->a & 0x80) || (r->a & 0x7F) < 9) && r->x < 0x0600; }
static bool domain_match_joined(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r8(m, T_MATCH) < MATCHES; }
static bool domain_text_code(const hd_machine *m, const hd_regs *r) { (void)r; return (hd_r16(m, 0x06) < 0x0800 || hd_r16(m, 0x06) >= 0xFFF0) && (uint16_t)(hd_r16(m, D_COLUMN) + 1) < 71; }
static bool domain_glyph(const hd_machine *m, const hd_regs *r) { return (r->x < 0x0800 || r->x == 0xFFF1) && hd_r16(m, 0x02) < 70 * 64; }
static bool domain_box(const hd_machine *m, const hd_regs *r) { (void)m; return (r->a & 31) < 10 || (r->a & 31) == 15; }
static bool domain_box_tiles(const hd_machine *m, const hd_regs *r) { return hd_r16(m, 0x1ADD) < 14 && hd_r16(m, 0x1ADF) < 14 && r->x < 0x1800 && hd_r16(m, 0x1AE1) < 0x80; }

/* Inscrits, et vainqueurs des `matches` premiers combats. */
static bool bracket_possible(const hd_machine *m, uint32_t matches)
{
    for (uint32_t i = 0; i < ENTRANTS; i++) {
        if ((hd_r16(m, T_ENTRANT + i * 2) & 0x7FFF) > 9 || hd_r8(m, T_BRACKET + i) != i)
            return false;
    }
    for (uint32_t i = 0; i < matches; i++) {
        int winner = hd_r8(m, T_WINNERS + i);
        if (winner != hd_r8(m, T_BRACKET + i * 2) && winner != hd_r8(m, T_BRACKET + i * 2 + 1))
            return false;
    }
    return true;
}
/* Au début du tableau, le vainqueur du dernier combat n'est pas encore inscrit. */
static bool domain_table(const hd_machine *m, const hd_regs *r)
{
    int matches = hd_r16(m, T_MATCH);
    return domain_story(m, r) && matches <= MATCHES && hd_r16(m, T_SWAPPED) <= 1 && bracket_possible(m, matches ? (uint32_t)matches - 1 : 0);
}
/* La page du menu d'essai doit avoir une ligne : la page 2 est vide, et la recherche n'y finirait jamais. */
static bool test_page_possible(const hd_machine *m) { return hd_r16(m, 0x0685) < 0x70 && hd_r16(m, 0x0685) >> 4 != 2; }
static bool domain_test_setup(const hd_machine *m, const hd_regs *r) { return domain_story(m, r) && test_page_possible(m); }
static bool domain_mode_start(const hd_machine *m, const hd_regs *r)
{
    int mode = r->a & 0x7F;
    return mode == MODE_TABLE ? domain_table(m, r) : domain_story(m, r) && (mode != MODE_TEST || test_page_possible(m));
}
static bool domain_match(const hd_machine *m, const hd_regs *r)
{
    int matches = hd_r16(m, T_MATCH);
    (void)r;
    return matches <= MATCHES && hd_r16(m, T_SWAPPED) <= 1 && bracket_possible(m, matches ? (uint32_t)matches - 1 : 0);
}
static bool domain_line(const hd_machine *m, const hd_regs *r) { (void)r; return bracket_possible(m, MATCHES); }
static void any_table(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    any_leftovers(m, r, random);
    any_bracket(m, &p);
    hd_w16(m, T_MATCH, (int)(next(&p) % 8));
    hd_w16(m, T_SWAPPED, next(&p) & 1);
    hd_w16(m, PLAYER_1 + FT_KI, next(&p) & 1 ? 0 : 400);
    hd_w16(m, PLAYER_2 + FT_KI, next(&p) & 1 ? 0 : 400);
}

/* Variables du tournoi et des répliques. */
static bool tournament_possible(const hd_machine *m, int mode)
{
    unsigned step = hd_r8(m, M_STEP);
    bool speaks = mode == MODE_QUOTE ? step > 0 : mode == MODE_TABLE && step >= 8 && step < 12;
    if (speaks && (hd_r16(m, D_TEXT) >= TEXT_COUNT || (uint16_t)(hd_r16(m, D_COLUMN) + 1) > 69 || (uint16_t)(hd_r16(m, D_NEXT) + 1) > 200))
        return false;
    if (mode == MODE_QUOTE)
        return hd_r8(m, PLAYER_1) < 10 && hd_r8(m, PLAYER_2) < 10 && hd_r8(m, 0x1AFF) < 10 && hd_r8(m, 0x1B01) < 10;
    if (mode == MODE_ENTRY) {
        for (uint32_t i = 0; i < ENTRANTS; i++) {
            if ((hd_r16(m, T_ENTRANT + i * 2) & 0x7FFF) > 9)
                return false;
        }
        return hd_r16(m, T_CURRENT) < ENTRANTS;
    }
    return hd_r16(m, T_CURRENT) <= ENTRANTS && hd_r16(m, T_MATCH) <= MATCHES && hd_r16(m, T_LINE) <= 0x3F && hd_r16(m, T_LINE_END) <= 0x3F &&
           hd_r16(m, T_SWAPPED) <= 1 && bracket_possible(m, hd_r16(m, T_MATCH) - (step > 11 && hd_r16(m, T_MATCH) ? 1u : 0u));
}

/* --- Histoire, « continuer », fin, génériques */
enum { SCENE_LAST = 190, FIGHT_LAST = 15 };

static bool scene_exists(const hd_machine *m, int scene) { return scene <= SCENE_LAST && hd_r16(m, 0x02DA7C + (uint32_t)scene * 2); }

/* Étapes de la scène en cours : chacune a sa table. */
static unsigned scene_steps(const hd_machine *m)
{
    switch (hd_r16(m, 0x02DA7C + hd_r8(m, ST_SCENE) * 2u)) {
    case 0xE27C: return 5;
    case 0xE28F: case 0xE2CB: case 0xE2E4: return 8;
    case 0xE2A8: return 13;
    default: return 256;
    }
}
static void any_scene(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_STORY, (int)(next(&p) % 13));
    any_buttons(m, &p);
    any_dialogue_part(m, &p);
    int scene;
    do
        scene = next(&p) % 4 ? (int)(next(&p) % (SCENE_LAST + 1)) : (int)(next(&p) % 6);
    while (!scene_exists(m, scene));
    hd_w8(m, ST_SCENE, scene);
    hd_w8(m, M_STEP, (int)(hd_r8(m, M_STEP) % scene_steps(m)));
    hd_w8(m, ST_FIGHT, (int)(next(&p) % (FIGHT_LAST + 1)));
    hd_w8(m, ST_CONTINUES, (int)(next(&p) % 4));
    hd_w16(m, ST_KI, next(&p) & 1 ? 0 : 400);
    hd_w8(m, ST_OPENED, next(&p) & 1);
    hd_w8(m, G_FADE_STEP, (int)(next(&p) % 16));
    hd_w8(m, ST_TIME, next(&p) & 1 ? 0xB3 : (int)(next(&p) % 256));
    hd_w16(m, S_CURSOR, (int)(next(&p) % 10));
    hd_w16(m, S_CURSOR + 4, (int)(next(&p) % 10));
    hd_w8(m, ST_SPEAKER, (int)(next(&p) % 10));
    hd_w8(m, M_TIME, (int)(next(&p) % 256));
    hd_w8(m, P_INIDISP, next(&p) & 1 ? 0 : (int)(next(&p) % 16));
    if (next(&p) & 1)
        hd_w8(m, G_FRAME, 0);
    any_palettes(m, &p);
}
static void any_continue(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_CONTINUE, (int)(next(&p) % 14));
    any_buttons(m, &p);
    hd_w16(m, ST_CONTINUES, (int)(next(&p) % 4));
    hd_w16(m, ST_ANSWER, next(&p) & 1);
    hd_w16(m, 0x1A89, next(&p) & 1);
    hd_w16(m, 0x00, 0x82C2);
    hd_w16(m, 0x02, 0x3002);
    for (uint32_t i = 0; i < 4; i++)
        hd_w16(m, ST_TIME + i * 2, next(&p) & 1);
    int step = hd_r8(m, M_STEP);
    if (step == 3)
        hd_w8(m, ST_TIME, 0x2E + (int)(next(&p) % 3));
    if (step == 10 || step == 12)
        hd_w16(m, ST_TIME, (int)(next(&p) % 15));
    if (step == 12)
        hd_w16(m, ST_TIME + 2, (int)(next(&p) % 3));
    if (step == 11)
        hd_w16(m, ST_TIME + 2, 1 + (int)(next(&p) % (next(&p) & 1 ? 3 : 0x261)));
    hd_w8(m, G_FADE_STEP, (int)(next(&p) % 16));
    hd_w8(m, P_INIDISP, next(&p) & 1 ? 0 : (int)(next(&p) % 16));
    any_palettes(m, &p);
}
static void any_ending(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_ENDING, (int)(next(&p) % 6));
    any_dialogue_part(m, &p);
    hd_w16(m, M_TIME, next(&p) % 3 ? (int)(next(&p) % 0x360) : 1);
    hd_w8(m, 0x1AE9, next(&p) & 1 ? 0x3F : (int)(next(&p) % 256));
    if (hd_r8(m, M_STEP) == 2)
        hd_w8(m, ST_TIME, 0x75 + (int)(next(&p) % 4));
    else
        for (uint32_t i = 0; i < 7; i++)
            hd_w16(m, INTRO_BALL_AGES + i * 2, next(&p) % 4 ? 0x70 + (int)(next(&p) % 0x50) : (int)(next(&p) % 3));
    hd_w8(m, P_INIDISP, next(&p) & 1 ? 0 : (int)(next(&p) % 16));
    any_palettes(m, &p);
}
static void any_epilogue(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint16_t TIMES[] = { 0, 119, 120, 300, 301, 1999, 2000 };
    hd_picker p = { .seed = random };
    int step = (int)(next(&p) % 10);
    in_mode(m, r, MODE_EPILOGUE, step);
    hd_w16(m, 0x1A9F, step < 3 ? 0 : step == 3 ? (int)(next(&p) % 0x75) : step == 4 ? 0x74 + (int)(next(&p) % 0x13) : 0x86);
    hd_w16(m, 0x1AD9, step < 4 ? 0 : step > 4 || next(&p) & 1 ? 0x4C : (int)(next(&p) % 0x4C));
    hd_w16(m, 0x1ADB, hd_r16(m, 0x1AD9) < 0x4C ? 0 : step > 4 || next(&p) % 4 == 0 ? 0xC0 : (int)(next(&p) % 0xC0));
    for (uint32_t i = 0; i < 6; i++)
        hd_w16(m, 0x1ADD + i * 2, (int)(next(&p) % (i & 1 ? 0xC8 : 0x54)));
    for (uint32_t i = 0; i < 4; i++) {
        hd_w16(m, 0x1A2C + i * 6, next(&p) % 4 ? (int)(next(&p) % 0x150) : 0xFFF1);
        hd_w16(m, 0x1A2F + i * 6, next(&p) % 4 ? (int)(next(&p) % 0xF0) : 0xF7);
    }
    hd_w16(m, M_FADE_PERIOD, step == 2 || step == 6 ? 300 : TIMES[next(&p) % 7]);
    hd_w16(m, 0x1AF5, (int)(next(&p) % 0x200));
    if (next(&p) & 1)
        hd_w8(m, G_FRAME, 0);
    hd_w8(m, P_INIDISP, next(&p) & 1 ? 0 : (int)(next(&p) % 16));
    any_palettes(m, &p);
}
/* Menu d'essai : une ligne qui existe, à l'une de ses étapes. */
static void any_test(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    uint32_t line;
    in_mode(m, r, MODE_TEST, 0);
    do
        line = next(&p) % TEST_LINES;
    while (!hd_r16(m, 0x00D2A6 + line * 2));
    any_buttons(m, &p);
    if (next(&p) % 4 == 0)
        hd_set8(m, G_HELD_PADS + 1, 0x10);
    hd_w16(m, 0x6A, 0);
    hd_w16(m, TM_LINE, (int)line);
    hd_w16(m, TM_ACTION, hd_r16(m, 0x00D2A6 + line * 2));
    hd_w8(m, TM_STEP, (int)(next(&p) % 3));
    hd_w8(m, TM_MODE, (int)(next(&p) % 15));
    hd_w16(m, TM_RESOURCE, next(&p) % 4 ? (int)(next(&p) % 274) : 273);
    hd_w16(m, TM_PALETTE, next(&p) % 4 ? (int)(next(&p) % 400) : 399);
    hd_w8(m, TM_SWITCH_1, (int)(next(&p) % 3));
    hd_w8(m, TM_SWITCH_2, (int)(next(&p) % 3));
    hd_w16(m, TM_MUSIC, (int)(next(&p) % 21));
    hd_w16(m, TM_SOUND, (int)(next(&p) % (VOICE_FIRST + 46)));
    hd_w8(m, 0x1A06, (int)(next(&p) % 22));
    hd_w8(m, G_STAGE, (int)(next(&p) % 18));
    hd_w8(m, PLAYER_1, (int)(next(&p) % 10));
    hd_w8(m, PLAYER_2, (int)(next(&p) % 10));
    hd_w8(m, 0x0671, next(&p) & 1 ? (int)(next(&p) % 3) - 1 : 0);
    hd_w8(m, P_TM, (int)(next(&p) % 32));
    hd_w16(m, G_SCROLL_Y, next(&p) & 1 ? (int)(next(&p) % 512) : 0x1EF + (int)(next(&p) % 3) * 0x18);
    hd_w16(m, G_SCROLLS, 0xFA + (int)(next(&p) % 12));
    hd_w8(m, G_UPLOAD_LATER, (int)(next(&p) % 2));
    hd_w16(m, G_TEXT_COLOR, (int)(next(&p) % 8) << 10 | 0x2000);
    any_palettes(m, &p);
    r->x = (uint16_t)(hd_r16(m, 0x00D3DC + (line & 15) * 2) + 0x80);
    r->y = (uint16_t)(next(&p) % 8 * 32);
}
static void any_test_value(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    any_test(m, r, next(&p));
    r->x = (uint16_t)(next(&p) % 0x18);
    r->a = (uint16_t)(next(&p) % 0x18);
}
static void any_test_setup(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    any_leftovers(m, r, next(&p));
    any_test(m, r, next(&p));
    hd_w8(m, G_MODE, next(&p) & 1 ? 0x80 : 0);
}
static void any_test_place(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    any_test(m, r, next(&p));
    r->x = (uint16_t)(next(&p) % 0x800 & ~1u);
}
static void any_resource(hd_machine *m, hd_regs *r, uint32_t random)
{
    any_test(m, r, random);
    r->x = hd_r16(m, TM_RESOURCE);
    r->y = (uint16_t)((random >> 8 & 15) * 0x20);  /* une des seize palettes ; le jeu ne donne que 0 */
}
static void any_credits(hd_machine *m, hd_regs *r, uint32_t random)
{
    static const uint8_t WAITS[] = { 8, 0xBF, 0xC0, 0xE8, 0xE9 }, LIMITS[] = { 5, 0x0B, 0x11, 0x16, 0x1C, 0x21 };
    static const uint8_t EDGES[] = { 4, 5, 0x9E, 0x9F, 0xAF, 0xAE };
    hd_picker p = { .seed = random };
    in_mode(m, r, MODE_CREDITS, (int)(next(&p) % 57));
    hd_w8(m, ST_TIME, next(&p) & 1 ? WAITS[next(&p) % 5] : (int)(next(&p) % 256));
    hd_w16(m, D_TEXT, next(&p) & 1 ? LIMITS[next(&p) % 6] - 1 : (int)(next(&p) % 0x21));
    hd_w8(m, 0x1AF7, next(&p) % 4 ? EDGES[next(&p) % 6] : (int)(next(&p) % 256));
    hd_w16(m, 0x1AF5, next(&p) & 1 ? (int)(next(&p) % 2) * 0xE0 : (int)(next(&p) % 0x39) * 4);
    hd_w16(m, 0x1AE3, next(&p) & 1 ? 0x4F + (int)(next(&p) % 2) : (int)(next(&p) % 0x50));
    hd_w8(m, ST_ENDING, (int)(next(&p) % 4));
    hd_w8(m, P_INIDISP, next(&p) & 1 ? 0 : (int)(next(&p) % 16));
    any_palettes(m, &p);
}
static void any_story_start(hd_machine *m, hd_regs *r, uint32_t random)
{
    hd_picker p = { .seed = random };
    any_leftovers(m, r, random);
    hd_w16(m, ST_FIGHT, (int)(next(&p) % (FIGHT_LAST + 1)));
    hd_w8(m, ST_CONTINUES, (int)(next(&p) % 4));
    hd_w16(m, PLAYER_1 + FT_KI, next(&p) & 1 ? 0 : 400);
    hd_w16(m, ST_OPENED, next(&p) & 1);
}
/* Sans curseur, l'original emploie $02 et $03 tels que le dernier affichage les a laissés. */
static bool domain_continue(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r16(m, 0x02) == 0x3002; }

static bool story_possible(const hd_machine *m, int mode)
{
    unsigned step = hd_r8(m, M_STEP);
    switch (mode) {
    case MODE_STORY:
        return scene_exists(m, hd_r8(m, ST_SCENE)) && step < scene_steps(m) && hd_r16(m, ST_FIGHT) <= FIGHT_LAST && hd_r8(m, ST_CONTINUES) < 4 &&
               hd_r8(m, ST_SPEAKER) < 10 && hd_r16(m, S_CURSOR) < 10 && hd_r16(m, S_CURSOR + 4) < 10 && hd_r16(m, D_TEXT) < TEXT_COUNT &&
               (uint16_t)(hd_r16(m, D_COLUMN) + 1) <= 70 && (uint16_t)(hd_r16(m, D_NEXT) + 1) <= 400 && hd_r8(m, PLAYER_1) < 10 && hd_r8(m, PLAYER_2) < 10;
    case MODE_CONTINUE:
        return hd_r16(m, ST_CONTINUES) < 4 && hd_r16(m, ST_ANSWER) < 2 && hd_r16(m, 0x02) == 0x3002 &&
               (step >= 10 || (hd_r16(m, ST_TIME + 2) < 2 && hd_r16(m, ST_TIME + 4) < 2 && hd_r16(m, ST_TIME + 6) < 2)) &&
               (step < 10 || hd_r16(m, ST_TIME) < 15);
    case MODE_ENDING:
        return hd_r16(m, D_TEXT) < TEXT_COUNT && (uint16_t)(hd_r16(m, D_COLUMN) + 1) <= 70 && (uint16_t)(hd_r16(m, D_NEXT) + 1) <= 400;
    case MODE_EPILOGUE:
        return hd_r16(m, 0x1A9F) <= 0x87 && hd_r16(m, 0x1AD9) <= 0x4C && hd_r16(m, 0x1ADB) <= 0xC0 && hd_r16(m, 0x1ADD) < 0x54 &&
               hd_r16(m, 0x1ADF) < 0xC8 && hd_r16(m, 0x1AE1) < 0x54 && hd_r16(m, 0x1AE3) < 0xC8 && hd_r16(m, 0x1AE5) < 0x54 && hd_r16(m, 0x1AE7) < 0xC8;
    default:
        return hd_r16(m, D_TEXT) < 0x22 && hd_r16(m, 0x1AE3) <= 0x51 && hd_r16(m, 0x1AF5) <= 0xE0;
    }
}

/* Bornes que le code des menus fait respecter à ses propres variables. */
static bool palette_script_possible(const hd_machine *m, uint32_t script)
{
    static const uint16_t TABLES[] = { 0x946A, 0x9476, 0xB9DD, 0xB9E9, 0xEED2, 0xEEDE, 0xEEEA, 0xFDDB, 0xFDE7, 0xFE94 }; /* toutes en banque $02 */
    if (!(hd_r8(m, script) & SCRIPT_ON))
        return true;
    for (unsigned i = 0; i < sizeof TABLES / sizeof *TABLES; i++) {
        if (hd_r16(m, script + 3) == TABLES[i])
            return hd_r8(m, script + 5) == 2 && hd_r8(m, script + 2) < hd_r8(m, 0x020000u | TABLES[i]);
    }
    return false;
}

static bool test_possible(const hd_machine *m)
{
    int line = hd_r16(m, TM_LINE);
    return line < TEST_LINES && hd_r16(m, TM_ACTION) == hd_r16(m, 0x00D2A6 + (uint32_t)line * 2) && hd_r16(m, TM_ACTION) && hd_r8(m, TM_STEP) < 3 &&
           hd_r8(m, G_STAGE) < 18 && hd_r8(m, PLAYER_1) < 10 && hd_r8(m, PLAYER_2) < 10 && hd_r16(m, TM_RESOURCE) < 274 &&
           hd_r16(m, TM_PALETTE) < 400 && hd_r16(m, TM_MUSIC) < 21 && hd_r16(m, TM_SOUND) < VOICE_FIRST + 46 && !hd_r16(m, 0x6A) &&
           hd_r8(m, TM_SWITCH_1) < 4 && hd_r8(m, TM_SWITCH_2) < 4;
}
bool routine_menu_possible(const hd_machine *m)
{
    static const struct { uint16_t at, low, high; } WORDS[] = {
        { O_MONO, 0, 1 }, { O_STAGE_COLOR, 0, 3 }, { O_RUSH_BATTLE, 0, 1 }, { O_KNOCK_AWAY, 0, 1 }, { O_SOUND, 0, 0x77 }, { O_MUSIC, 0, 20 }
    };
    static const struct { uint16_t at, low, high; } SELECT_WORDS[] = {
        { M_PLAYERS, 0, 1 }, { M_ALONE_1, 0, 1 }, { M_ALONE_2, 0, 1 }, { S_STAGE, 0, 13 }, { S_STAGE_SHOWN, 0, 13 }, { M_KI_1, 0, 910 },
        { M_KI_2, 0, 910 }, { M_ATTACK_1, 0, 10 }, { M_ATTACK_2, 0, 10 }, { M_DEFENSE_1, 0, 5 }, { M_DEFENSE_2, 0, 5 },
        { M_LEVEL, 1, 4 }, { M_MUSIC, 0, 10 }
    };
    static const uint8_t STEPS[] = { [4] = 17, [5] = 10, [6] = 19, [7] = 6, [8] = 16, [9] = 9, [10] = 13, [11] = 14, [12] = 6, [13] = 10, [14] = 57 };
    int mode = hd_r8(m, G_FRAME_MODE);
    if (hd_r16(m, 0x1B28) > 15)
        return false;
    if (mode == MODE_TEST)
        return test_possible(m);
    if (mode < 4 || mode > 14 || hd_r8(m, M_STEP) >= STEPS[mode] || hd_r8(m, M_STEP + 1))
        return false;
    if (hd_r8(m, G_GAME_TYPE) > 4 || hd_r8(m, O_LINE) > 6 || hd_r8(m, O_LINE_SHOWN) > 6)
        return false;
    for (unsigned i = 0; i < sizeof WORDS / sizeof *WORDS; i++) {
        if (hd_r16(m, WORDS[i].at) < WORDS[i].low || hd_r16(m, WORDS[i].at) > WORDS[i].high)
            return false;
    }
    if (!palette_script_possible(m, 0x1A10) || !palette_script_possible(m, 0x1A16))
        return false;
    if (mode >= MODE_STORY)
        return story_possible(m, mode);
    if (mode >= MODE_ENTRY)
        return tournament_possible(m, mode);
    if (mode != 6)
        return hd_r8(m, M_GAME_TYPE_SHOWN) <= 4;
    for (unsigned i = 0; i < sizeof SELECT_WORDS / sizeof *SELECT_WORDS && hd_r8(m, M_STEP); i++) {
        if (hd_r16(m, SELECT_WORDS[i].at) < SELECT_WORDS[i].low || hd_r16(m, SELECT_WORDS[i].at) > SELECT_WORDS[i].high)
            return false;
    }
    for (uint32_t at = S_CURSOR; at < S_CURSOR + 8; at += 2) {
        int place = hd_r16(m, at) & ~CHOSEN;
        if (place > 9)
            return false;
    }
    for (uint32_t player = 0; player < 2; player++) { /* le hasard ne tourne que jusqu'au choix */
        if (hd_r16(m, S_CURSOR_AGE + player * 2) > 14 || (hd_r16(m, S_ROULETTE + player * 4) && (hd_r16(m, S_CURSOR + player * 4) & CHOSEN)))
            return false;
    }
    if (hd_r16(m, S_SAND_IMAGE) > 2 || hd_r8(m, S_RADIUS) > 0x21 || hd_r8(m, S_HALF_WIDTH + 1))
        return false;
    return hd_r8(m, S_SETTING) <= 4 && hd_r8(m, S_SETTING_SHOWN) <= 4;
}

/* Un texte de la ROM, avec sa fin, écrit dans une carte. */
static bool domain_test(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r8(m, G_FRAME_MODE) == MODE_TEST; }
/* La voix essayée passe par le combattant dont l'adresse reste dans X : la fin de la ligne éteinte. */
static bool domain_test_x(const hd_machine *m, const hd_regs *r)
{
    return domain_test(m, r) && r->x == hd_r16(m, 0x00D3DC + (hd_r16(m, TM_LINE) & 15u) * 2) + 0x80;
}
/* Une entrée vide donnerait $00:0000 comme source : le contenu de la mémoire de travail, temporaires compris. Le menu les saute. */
static bool domain_resource_shown(const hd_machine *m, const hd_regs *r)
{
    uint32_t entry = 0x088000 + r->x * 11u;
    return r->x < 274 && hd_r16(m, entry) != 0xFFFF && (hd_r16(m, entry) || hd_r8(m, entry + 2));
}
static bool domain_word(const hd_machine *m, const hd_regs *r)
{
    return (r->a & 0xFF) < 96 && r->x < 0x1000 && hd_r16(m, 0x00B5A7 + (r->a & 0xFFu) * 2);
}
static bool domain_text(const hd_machine *m, const hd_regs *r)
{
    uint32_t text = hd_r24(m, 0x00);
    for (uint32_t i = 0; i < 512; i++) {
        if (!rom_address(text + i * 2) || r->x > 0x3000)
            return false;
        if (hd_r16(m, text + i * 2) > 0xFFF2)
            return true;
    }
    return false;
}
static bool domain_presentation(const hd_machine *m, const hd_regs *r)
{
    hd_regs first = *r, second = *r;
    first.x = PLAYER_1;
    second.x = PLAYER_2;
    return domain_run_state(m, &first) && domain_run_state(m, &second) && domain_draw(m, r);
}
/* À partir de l'étape 7 de la sélection, les deux combattants sont montrés. */
static bool domain_shown(const hd_machine *m, const hd_regs *r)
{
    int step = hd_r8(m, M_STEP);
    return step < 7 || step == 18 || domain_presentation(m, r);
}
/* La carte des décors a deux dessins : cinq lieux, ou les quatorze décors quand il est interdit d'en changer. */
static bool domain_places(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return !hd_r16(m, O_KNOCK_AWAY) && hd_r16(m, S_STAGE) < 5 && hd_r16(m, S_STAGE_SHOWN) < 5;
}
static bool domain_stages(const hd_machine *m, const hd_regs *r) { (void)r; return hd_r16(m, O_KNOCK_AWAY) == 1; }
static bool domain_stage_choice(const hd_machine *m, const hd_regs *r) { return domain_places(m, r) || domain_stages(m, r); }
static bool domain_wind(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return hd_r8(m, M_STEP) < 7 || (hd_r16(m, 0x1AE5) < 7 && hd_r16(m, 0x1AE9) < 7);
}
static bool domain_intro(const hd_machine *m, const hd_regs *r) { return domain_wind(m, r) && domain_scripts(m, r); }
static bool domain_any_frame(const hd_machine *m, const hd_regs *r)
{
    static const uint8_t TRANSFERS[][2] = { { 0x01, 0x8D }, { 0x02, 0x94 }, { 0x04, 0xA1 }, { 0x10, 0xA8 } }; /* bit, description */
    for (int i = 0; i < 4; i++) {                  /* envois sans la pile */
        uint32_t at = TRANSFERS[i][1], map = i > 1, from = hd_r16(m, at + (map ? 0 : 2)), size = hd_r16(m, at + 5);
        if ((hd_r8(m, G_TRANSFERS) & TRANSFERS[i][0]) && (!size || from < 0x2000 || from + size > 0x10000))
            return false;
    }
    int mode = hd_r8(m, G_FRAME_MODE);
    if (mode == 1)
        return domain_whole_frame(m, r);
    return mode == 5 ? domain_intro(m, r) : mode != 6 || domain_shown(m, r);
}
/* Un rectangle de carte, hors des variables du jeu. */
static bool block_fits(const hd_machine *m, uint32_t at)
{
    uint32_t columns = hd_r16(m, 0x1ADB), rows = hd_r16(m, 0x1ADD), skip = hd_r16(m, 0x1AE1);
    return columns < 32 && rows < 32 && skip < 64 && at >= 0x2000 && at + ((columns + 1) * 2 + skip) * (rows + 1) < 0x10000;
}
static bool domain_block(const hd_machine *m, const hd_regs *r)
{
    (void)r;
    return block_fits(m, hd_r16(m, 0x10)) && block_fits(m, hd_r16(m, 0x13));
}
static bool domain_block_colored(const hd_machine *m, const hd_regs *r) { (void)r; return block_fits(m, hd_r16(m, 0x10)); }

#define MENU_SCRATCH SCRATCH({ 0x00, 0x15 }, { 0x20, 0x29 }, { 0x64, 0x6A }, LZSS_SCRATCH, { 0x3000, 0x301F })
#define SHOW(at, function) MAIN(at, function, "XYm", TEST_SCRATCH, .wide = 1, .arguments = any_test, .menu = 1)
#define TEST_SCRATCH SCRATCH({ 0x00, 0x1B }, { 0x64, 0x66 })
#define SELECT_SCRATCH SCRATCH({ 0x00, 0x1B }, { 0x20, 0x29 }, { 0x64, 0x6A }, { 0xDA, 0xDC }, { 0xBD, 0xC6 }, { 0x3000, 0x301F })
#define SA1_COPY(at, function, adapter, ...) { .cpu = CPU_SA1, .address = at, .name = #function, .run = run_##adapter, __VA_ARGS__ }

#define SA1_DONE 0x80BA            /* fin commune des commandes du SA-1 */

const hd_routine HD_ROUTINES[] = {
    MAIN(0x00D7C8, lzss_decode, "XY", SCRATCH(LZSS_SCRATCH), .wide = 1),
    SA1(0x008A68, sa1_command_07_lzss, "XY", SCRATCH({ 0x302A, 0x3033 }), .exit = SA1_DONE, .domain = domain_sa1_source, .arguments = any_sa1_source),
    SA1(0x008B03, sa1_command_09_bitmap, "XY", SCRATCH({ 0x3030, 0x3031 }, { 0x3058, 0x307A }), .exit = SA1_DONE, .domain = domain_zoom, .arguments = any_zoom),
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
    MAIN(0x0DEA89, ko_check, "XY", .arguments = any_ko),
    MAIN(0x0DF652, fighter_situation, "Y", SCRATCH({ 0x00, 0x14 })),
    MAIN(0x0185FD, animation_step, "", SCRATCH({ 0x00, 0x19 }), .domain = domain_animation),
    MAIN(0x018597, fighter_animate, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_run_state),

    MAIN(0x0DD05E, fighter_hit_result, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_hit, .arguments = any_hit),
    MAIN(0x0DCF33, fighter_guard_result, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .domain = domain_hit, .arguments = any_hit),
    MAIN(0x0DD189, hit_by_fighter, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_hit_fighter, .arguments = any_hit),
    MAIN(0x0DD1DA, hit_by_object, "Y", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, { 0xDA, 0xDC }, LZSS_SCRATCH), .wide = 1, .domain = domain_hit_object, .arguments = any_hit),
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
    MAIN(0x00DE6F, music_queue, "X", .arguments = any_music),
    MAIN(0x00DE5A, music_play, "X", SCRATCH({ 0x00, 0x01 }), .arguments = any_state),
    MAIN(0x00DE9F, voice_play, "XY", SCRATCH({ 0x00, 0x01 }), .domain = domain_player_x),
    MAIN(0x0DD82E, fighter_sound, ""),

    MAIN(0x0DC3BD, fighter_hover, "", SCRATCH({ 0x64, 0x65 })),
    MAIN(0x0DC40A, fighter_hover_step, ""),
    MAIN(0x0DC430, fighter_hover_slow, "", .arguments = any_fighter),
    MAIN(0x0DC4A1, fighters_distance, "Yc", SCRATCH({ 0x00, 0x01 }), .arguments = any_state),
    MAIN(0x0DC542, fighters_move, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }, LZSS_SCRATCH), .wide = 1, .domain = domain_shake),
    MAIN(0x0DC61B, fighters_move_x, "XY", SCRATCH({ 0x00, 0x1B }, { 0x64, 0x65 }), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCA55, fighters_move_y, "XY", SCRATCH({ 0x00, 0x0F }, LZSS_SCRATCH), .exit = EXIT_RTS, .wide = 1, .arguments = any_move),
    MAIN(0x0DCB96, fighters_fly_y, "XY", SCRATCH({ 0x00, 0x1B }), .exit = EXIT_RTS, .arguments = any_move),
    MAIN(0x0DCAD4, fighter_move_y, "Y", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .exit = EXIT_RTS, .wide = 1),
    MAIN(0x0DCB47, fighter_landed, "c", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x0DCB79, fighter_landed_in_flight, "c"),
    MAIN(0x0DCA01, state_ignores_wall, "XYc", SCRATCH({ 0x10, 0x15 }), .exit = EXIT_RTS),

    MAIN(0x0DC4C1, fighter_speed, "A", SCRATCH({ 0x00, 0x03 }), .domain = domain_speed),
    MAIN(0x0DFD7A, fighter_try_guard, "Yc", .exit = EXIT_RTS),
    MAIN(0x0DF9BD, fighter_try_walk, "Y", SCRATCH({ 0x00, 0x05 }, { 0x64, 0x65 }), .domain = domain_state),
    MAIN(0x0DEC98, fighter_palette_cycle, "Y", SCRATCH({ 0x0E, 0x0F }, LZSS_SCRATCH), .wide = 1),
    MAIN(0x0F8004, fighter_run_state, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_run_state),
    MAIN(0x0F9EB1, state_try_attack, "Yc", STATE_SCRATCH, .domain = domain_state),
    MAIN(0x0F9FA3, state_rest, "Y"),
    MAIN(0x0F9FB8, state_land, "Y"),
    STATE(0x0F9E94, state_standing),
    STATE(0x0F9EC6, state_walking),
    STATE(0x0F9F35, state_crouching),
    STATE(0x0F9F4E, state_rising),
    STATE(0x0F9F60, state_jumping),

    MAIN(0x0DDE6C, object_dust, "", .arguments = any_fighter),
    MAIN(0x0DEB45, object_spawn_on_screen, "", .arguments = any_word_on_screen),
    MAIN(0x0DEBB8, fighter_down, "", .arguments = any_fighter),
    MAIN(0x0DEBCC, ko_fade, "", .arguments = any_fighter),
    MAIN(0x0DEC12, fighter_bounce, "", .arguments = any_fighter),
    MAIN(0x0DEC5F, fighter_friction, "", .arguments = any_fighter),
    MAIN(0x0FA072, fighter_charge_palette, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_fighter_palette, .arguments = any_fighter),
    MAIN(0x0FA10D, state_rest_crouched, "", .arguments = any_fighter),
    MAIN(0x0184B3, fighter_extra_graphics_load, "Y", SCRATCH({ 0x00, 0x05 }), .domain = domain_resource, .arguments = any_number),
    MAIN(0x0184EF, fighter_extra_palette_load, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_palette, .arguments = any_number),
    MAIN(0x018418, fighter_extra_restore, "Y", STATE_SCRATCH, .wide = 1, .arguments = any_fighter),
    MAIN(0x0DE041, fighter_palette_flash, "Y", SCRATCH({ 0x00, 0x03 }), .domain = domain_flash, .arguments = any_flash),
    MAIN(0x0FB321, fighter_scripted_damage, "", STATE_SCRATCH, .wide = 1, .domain = domain_fighter_palette_other, .arguments = any_blow),
    STATE(0x0FA020, fighter_charge),
    STATE(0x0F9E75, state_idle),
    STATE(0x0FA3BE, state_idle),
    STATE(0x0FA3CF, state_idle),
    STATE(0x0FA3D1, state_idle),
    STATE(0x0FA3D3, state_idle),
    STATE(0x0FA4B5, state_idle),
    STATE(0x0FA67D, state_idle),
    STATE(0x0FAB13, state_idle),
    STATE(0x0FAFEF, state_idle),
    STATE(0x0FB21C, state_idle),
    STATE(0x0F9E77, state_beam_follow),
    STATE(0x0FA081, state_guarding),
    STATE(0x0FA099, state_guarding_crouched),
    STATE(0x0FA0B1, state_guard_start),
    STATE(0x0FA0E4, state_guard_crouched_start),
    STATE(0x0FA12E, state_jump_start),
    STATE(0x0FA14C, state_hit),
    STATE(0x0FA16E, state_hit_crouched),
    STATE(0x0FA190, state_knocked_back),
    STATE(0x10AEB6, state_knocked_back_6),
    STATE(0x0FA1E0, state_falling),
    STATE(0x0FA203, state_thrown_spinning),
    STATE(0x0FA217, state_thrown),
    STATE(0x0FA297, state_knocked_down),
    STATE(0x10AF8E, state_knocked_down_6),
    STATE(0x0FA35E, state_getting_up),
    STATE(0x0FA3C0, state_blinking),
    STATE(0x0FA3D5, state_released),
    STATE(0x0FA451, state_landing),
    STATE(0x0FA47B, state_stunned_flying),
    STATE(0x0FA47F, state_stunned),
    STATE(0x0FA499, state_turning),
    STATE(0x0FA4B7, state_dive),
    STATE(0x0FA560, state_dive_end),
    STATE(0x0FA64B, state_shaken),
    STATE(0x0FA67F, state_absorbed),
    STATE(0x0FA954, state_acting),
    STATE(0x0FA966, state_sinking_dead),
    STATE(0x0FA9A4, state_sinking),
    STATE(0x0FAA21, state_hit_flying),
    STATE(0x0FAA54, state_ending),
    STATE(0x0FAA6C, state_ending),
    STATE(0x0FAA78, state_ending),
    STATE(0x20BDF8, state_ending),
    STATE(0x20BE04, state_ending),
    STATE(0x0FAA60, state_ending_crouched),
    STATE(0x0FAA84, state_duel_attacker),
    STATE(0x0FAB15, state_duel_move_up),
    STATE(0x0FAB2D, state_duel_move_down),
    STATE(0x0FAB60, state_duel_defender),
    STATE(0x0FABEF, state_duel_deflect),
    STATE(0x0FACB1, state_duel_struck),
    STATE(0x0FADA4, state_duel_blasted),
    STATE(0x0FAE14, state_duel_dodge),
    STATE(0x0FAE9D, state_duel_start),
    STATE(0x0FAF01, state_duel_over),
    STATE(0x0FAF3D, state_duel_approach),
    STATE(0x0FAFF1, state_clash),
    STATE(0x0FB21E, state_reload),
    STATE(0x0FB263, state_round_over),
    STATE(0x0FB31B, state_victory),
    STATE(0x20BABA, state_ending_jump),
    STATE(0x0FA5A8, state_carried),
    MAIN(0x10C0CA, fighter_hit_palette_end, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_technique, TECHNIQUE),
    COPY(0x10C0DF, fighter_hit_palette_end, fighter_hit_palette_end_on_y, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_technique,
         .arguments = any_technique_opponent),
    MAIN(0x10C0FD, fighter_ignore_hit, "", TECHNIQUE),
    MAIN(0x10C0BE, fighter_technique_palette, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_technique, TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x20A386, fighter_technique_graphics, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_technique, TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x0189DE, fighter_body_palette_load, "Y", STATE_SCRATCH, .wide = 1, .domain = domain_technique, .arguments = any_technique_palette),
    MAIN(0x0FB16D, fighter_jump_attack_count, "", TECHNIQUE),
    MAIN(0x0FF542, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x10B67E, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x10C534, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x10D95A, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x208400, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x209780, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x20A56C, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x20C1B2, fighter_leap_to_opponent, "Y", SCRATCH({ 0x00, 0x01 }), TECHNIQUE, .exit = EXIT_RTS),
    MAIN(0x0DDE9A, fighter_hold_opponent, "Y", SCRATCH({ 0x00, 0x05 }), TECHNIQUE, .domain = domain_hold),
    MAIN(0x0FB3DA, fighter_carry_opponent, "Y", SCRATCH({ 0x00, 0x05 }), TECHNIQUE, .domain = domain_hold),
    MAIN(0x208C5F, fighter_pose_opponent, "m", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_opponent, .domain = domain_hold),
    MAIN(0x20AA53, fighter_pose_opponent, "m", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_opponent, .domain = domain_hold),
    MAIN(0x20CADA, fighter_pose_opponent, "m", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_opponent, .domain = domain_hold),
    MAIN(0x20E77F, fighter_pose_opponent, "m", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_opponent, .domain = domain_hold),
    MAIN(0x20A6F2, fighter_pose_opponent_first, "m", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_wide,
         .domain = domain_state_byte),
    MAIN(0x0DEBE0, object_of_kind, "c", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_kind),
    COPY(0x10BA00, object_of_kind, object_1506, "c", TECHNIQUE, .exit = EXIT_RTS),
    COPY(0x20C123, object_of_kind, object_0403, "c", TECHNIQUE),
    COPY(0x20E03C, object_of_kind, object_0C05, "c", TECHNIQUE),
    COPY(0x0FF7F2, object_of_kinds, object_0F08_to_1108, "c", TECHNIQUE, .exit = EXIT_RTS),
    COPY(0x0FF884, object_of_kinds, object_1208_to_1308, "c", TECHNIQUE, .exit = EXIT_RTS),
    COPY(0x20D1AC, object_of_kind_or_end, object_0204, "", TECHNIQUE),
    COPY(0x20D1D7, object_of_kind_or_end, object_0404, "", TECHNIQUE),
    MAIN(0x10BEB8, object_shield, "c", SCRATCH({ 0x00, 0x01 }), TECHNIQUE),
    MAIN(0x0DEC38, beam_place, "", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_distance),
    MAIN(0x10CD44, beam_widen, "", SCRATCH({ 0x00, 0x01 }), .arguments = any_technique_beam, .exit = EXIT_RTS),
    MAIN(0x10CD7C, beam_grow, "c", .arguments = any_technique_beam, .exit = EXIT_RTS),
    MAIN(0x10CD9E, beam_shrink, "c", .arguments = any_technique_beam, .exit = EXIT_RTS),
    MAIN(0x10CDB5, beam_narrow, "c", .arguments = any_technique_beam, .exit = EXIT_RTS),
    MAIN(0x0FF1BC, screen_beam_start, "Y", TECHNIQUE),
    MAIN(0x0FF1F3, screen_beam_grow, "cY", TECHNIQUE),
    MAIN(0x0FF241, screen_sparks, "Y", SCRATCH({ 0x00, 0x05 }), TECHNIQUE),

    STATE(0x20E4EB, piccolo_state_ba),
    STATE(0x20E56F, piccolo_state_d3),
    HD_CHARACTER_STATES(CHARACTER_STATE)
    HD_OBJECT_ROUTINES(OBJECT_ROUTINE)
    MAIN(0x0FB5F5, object_owner_left, "cY", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FB628, object_target, "", STATE_SCRATCH, .exit = EXIT_RTL, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FB63D, object_beam_stretch, "Ym", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FB6B2, object_beam_follow, "Ym", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FB6F9, object_beam_stretch_from, "Ym", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FB9A9, object_palette_smoke, "Y", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    COPY(0x0FBA7F, object_palette_cycle, object_palette_cycle_1, .outputs = "Y", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    COPY(0x0FBF6D, object_palette_cycle, object_palette_cycle_2, .outputs = "Y", STATE_SCRATCH, .exit = EXIT_RTL, .wide = 1, .quiet = 1, OBJECT_TOOL),
    COPY(0x0FCA6A, object_palette_cycle, object_palette_cycle_5, .outputs = "Y", STATE_SCRATCH, .exit = EXIT_RTL, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FBDA9, object_head_present, "c", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FBDF4, object_image_from_frame, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    COPY(0x0FBE0C, object_cycle_image, object_cycle_5, .outputs = "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    COPY(0x0FBE2C, object_cycle_image, object_cycle_6, .outputs = "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FBE3D, object_palette_blink, "Y", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FC2E2, object_sound, "Y", STATE_SCRATCH, .exit = EXIT_RTL, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FC6B2, object_palette_alternate, "Y", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FC6C7, object_keep_on_screen, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FC96D, object_waver, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FCAE3, object_alternate_12, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FCB0D, object_cycle_3, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FCB3B, object_cycle_4, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FCBE4, object_fall, "", STATE_SCRATCH, .exit = EXIT_RTL, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FCE7B, object_blink, "", STATE_SCRATCH, .exit = EXIT_RTL, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FCE9A, object_target_place, "m", SCRATCH({ 0x64, 0x65 }), .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FDFA3, object_follow_begin, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FDFB6, object_follow_end, "XYm", STATE_SCRATCH, .exit = 0xB47D, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FE38B, object_place_beside, "Y", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FE41B, object_place_around, "", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .quiet = 1, .domain = domain_object_owned, .arguments = any_object_tool),
    MAIN(0x0FE4DE, object_flicker_move, "XYm", STATE_SCRATCH, .exit = 0xB47D, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FE4EB, object_move, "XYm", STATE_SCRATCH, .exit = 0xB47D, .wide = 1, .quiet = 1, OBJECT_TOOL),
    MAIN(0x0FE81F, fighter_enter_duel_end, "XYm", STATE_SCRATCH, .exit = EXIT_RTS, .wide = 1, .domain = domain_player_x, .arguments = any_duel_end),
    MAIN(0x009720, random_step, ""),

    MAIN(0x018382, fighter_graphics_load, "Y", SCRATCH({ 0x00, 0x05 }), .wide = 1, .domain = domain_graphics),
    MAIN(0x018369, fighter_graphics_update, "Y", SCRATCH({ 0x00, 0x05 }), .wide = 1, .domain = domain_graphics),
    MAIN(0x00C5FC, hud_ki_number, "", SCRATCH({ 0x00, 0x15 }), .wide = 1, .domain = domain_ki),
    MAIN(0x00C62D, hud_ki_bar, "XY", SCRATCH({ 0x00, 0x13 }), .wide = 1, .domain = domain_ki),
    MAIN(0x00C6DE, hud_ki_color, "X"),
    MAIN(0x00C57D, hud_ki_update, "XY", SCRATCH({ 0x00, 0x15 }), .wide = 1, .domain = domain_ki_shown),
    MAIN(0x00C5CE, hud_ki_colors, "XY"),
    MAIN(0x00C731, hud_recharge_number, "", SCRATCH({ 0x00, 0x0F }), .wide = 1, .domain = domain_recharge),
    MAIN(0x00C71C, hud_recharge_update, "XY", SCRATCH({ 0x00, 0x0F }), .wide = 1, .domain = domain_recharge),

    MAIN(0x0FB445, objects_update, "XY", STATE_SCRATCH, .wide = 1, .quiet = 1, .domain = domain_objects),
    MAIN(0x0DC4E5, fight_quit_check, ""),
    STEP_LIST(FIGHT_STEP)
    MAIN(0x0E8004, fight_start, "XY", START, .exit = 0x8215),
    MAIN(0x0DE0BF, circuit_start, "X", .domain = domain_start, .arguments = any_start),
    MAIN(0x018004, fighter_init, "Y", SCRATCH({ 0x00, 0x07 }), .domain = domain_init, .arguments = any_start),
    MAIN(0x018112, fighter_stats_init, "Y", SCRATCH({ 0x00, 0x07 }), .exit = EXIT_RTS, .domain = domain_stats, .arguments = any_start),
    MAIN(0x0182A3, fighters_palettes_load, "XY", FIGHT_SCRATCH, .wide = 1),
    MAIN(0x0189FB, shared_palette_load, "Y", FIGHT_SCRATCH, .wide = 1, .domain = domain_palette),
    MAIN(0x018280, objects_clear, ""),
    MAIN(0x0DECC9, inputs_clear, "X"),

    MAIN(0x00D85D, sound_reset, "X"),
    MAIN(0x00D879, sound_effect_send, ""),
    MAIN(0x00D8AF, sound_command_send, ""),
    MAIN(0x00D8DF, sound_command_wait, ""),
    MAIN(0x00DDC3, sound_queue_flush, "X"),
    MAIN(0x00DDA2, sound_restart, "X"),
    MAIN(0x00D914, sound_upload, "XY", .domain = domain_blocks),
    MAIN(0x00D980, sound_upload_at, "XY", .domain = domain_blocks),
    MAIN(0x00DE13, sound_bank_load, "XY", .domain = domain_bank),
    MAIN(0x00DE0A, music_load, "XY", .domain = domain_music),
    MAIN(0x0098C4, music_samples_load, "XY", .domain = domain_music),
    MAIN(0x0098EB, fighter_sounds_load, "Y", .domain = domain_player_x),
    MAIN(0x00DF40, music_fade, "", .arguments = any_fighter),
    MAIN(0x00DA00, voice_stop, ""),
    MAIN(0x00DA04, voice_refill, "", .arguments = any_voice),
    MAIN(0x00DA1D, voice_step, "XY", .domain = domain_voice, .arguments = any_voice),
    MAIN(0x00DA52, voice_send, "XY", .domain = domain_voice, .arguments = any_voice),

    MAIN(0x00969B, wait_vblank, ""),
    MAIN(0x00967C, nmi_enable, ""),
    MAIN(0x009619, display_registers_send, ""),
    MAIN(0x00A21C, vram_queue_flush, "X", .wide = 1),
    MAIN(0x00A35A, vram_upload_7e8000, "XY", .wide = 1, .domain = domain_upload),
    MAIN(0x00A3D0, windows_open_left, "Xm", .wide = 1, .arguments = any_change),
    MAIN(0x00A40A, windows_open_right, "Xm", .wide = 1, .arguments = any_change),
    MAIN(0x0DDF40, palette_save, "", .domain = domain_colors, .arguments = any_colors),
    MAIN(0x0DDF64, palette_fade_step, "c", SCRATCH({ 0x10, 0x13 }), .domain = domain_colors, .arguments = any_colors),
    MAIN(0x00B2F9, palette_load_entry, "XY", SCRATCH(LZSS_SCRATCH), .wide = 1, .domain = domain_colors_copied),
    MAIN(0x00B667, stage_set, "", .domain = domain_change),
    MAIN(0x00BBC4, stage_entry, "", .domain = domain_change),
    MAIN(0x00B683, stage_load, "XY", FIGHT_SCRATCH, .wide = 1, .domain = domain_change, .arguments = any_change),
    MAIN(0x00C15F, stage_animate, "XY", FIGHT_SCRATCH, .domain = domain_change, .arguments = any_change),
    MAIN(0x009EEE, floor_tiles_unpack, "XY", SCRATCH({ 0xBF, 0xC6 }), .wide = 1, .domain = domain_tiles),
    MAIN(0x009F7B, floor_map_unpack, "XY", SCRATCH({ 0x00, 0x02 }), .wide = 1, .domain = domain_floor),
    MAIN(0x009F46, floor_interleave, "XY", .wide = 1),
    MAIN(0x00BF6D, camera_publish, "XY", SCRATCH({ 0x00, 0x0D }, { 0x64, 0x65 }), .wide = 1, .domain = domain_change, .arguments = any_change),
    MAIN(0x00C430, hud_load, "XY", FIGHT_SCRATCH, .wide = 1, .domain = domain_step),
    MAIN(0x00C4A5, hud_names, "XY", SCRATCH({ 0x00, 0x01 }), .wide = 1),
    MAIN(0x00C4B5, hud_name, "XY", SCRATCH({ 0x00, 0x01 }), .wide = 1, .domain = domain_name, .arguments = any_name),

    MAIN(0x0DE158, stage_next, "Yc", SCRATCH({ 0x00, 0x03 }, { 0x64, 0x65 }), .domain = domain_way, .arguments = any_change),
    MAIN(0x0188FC, speed_lines_start, "XY", CHANGE),
    MAIN(0x018962, speed_lines_step, "X", CHANGE),
    MAIN(0x018E6D, speed_lines_table, "X", CHANGE),
    MAIN(0x2AA299, beam_windows_start, "XY", .wide = 1),
    MAIN(0x2AA333, beam_windows_clear, "XYm", .exit = EXIT_RTS, .wide = 1),
    MAIN(0x018B2E, fighters_replace, "", CHANGE, .exit = EXIT_RTS),
    MAIN(0x018A0E, change_side_leave, "XY", CHANGE),
    MAIN(0x018BB3, change_side_fly, "XY", CHANGE),
    MAIN(0x018C4A, change_side_arrive, "XY", CHANGE),
    MAIN(0x018CA4, change_height_leave, "XY", CHANGE),
    MAIN(0x018D17, change_height_arrive, "XY", CHANGE),
    MAIN(0x018DC1, change_height_end, "XY", CHANGE),
    MAIN(0x0E836B, fight_step_dispatch, "XY", FIGHT_SCRATCH, .wide = 1, .domain = domain_step, .arguments = any_change),
    MAIN(0x0DCEC5, fight_end_check, "XY"),
    MAIN(0x0E821C, fight_frame, "XY", FIGHT_SCRATCH, .wide = 1, .domain = domain_whole_frame, .arguments = any_frame),

    MAIN(0x0DD905, object_free_slot, "Ac"),
    SA1(0x0DD905, object_free_slot, "Ac"),
    SA1(0x0DD932, object_effect_slot, "Ac", .arguments = any_effect),
    MAIN(0x0FB613, object_owner, ""),
    SA1(0x0FB613, object_owner, ""),
    MAIN(0x0FB4ED, object_destroy, "", SCRATCH({ 0x00, 0x03 }), .domain = domain_object),
    SA1(0x0FB4ED, object_destroy, "", SCRATCH({ 0x3000, 0x3003 }), .domain = domain_object),

    SA1(0x2A8004, sa1_fighter_boxes, "Y", SCRATCH({ 0x3000, 0x3003 }, { 0x300E, 0x3019 })),
    SA1(0x2A87DE, sa1_boxes_world_1, "", .exit = EXIT_RTS),
    SA1(0x2A886A, sa1_boxes_world_2, "", .exit = EXIT_RTS),
    SA1(0x2A88F6, sa1_boxes_world_object, "Y", SCRATCH({ 0x3000, 0x3007 }), .exit = EXIT_RTS, .domain = domain_object_box),
    SA1(0x2A89D0, sa1_boxes_overlap, "Yn", SCRATCH({ 0x3019, 0x301F }), .exit = EXIT_RTS),
    SA1(0x2A80ED, sa1_bodies_touch, "XY", SCRATCH({ 0x3000, 0x301F })),
    SA1(0x2A8A66, sa1_bodies_separate, "", SCRATCH({ 0x3000, 0x3005 }), .exit = EXIT_RTS),
    SA1(0x2A8B92, sa1_fighter_protected, "Yc", .exit = EXIT_RTS),
    SA1(0x2A84B4, sa1_guard_covers, "Yc", SCRATCH({ 0x3000, 0x3003 }, { 0x3010, 0x3015 }), .exit = EXIT_RTS, .domain = domain_attacker),
    SA1(0x2A8537, sa1_blows_clash, "XYc", SCRATCH({ 0x3000, 0x301F }), .arguments = any_blows),
    SA1(0x2A8703, sa1_reflectors_check, "XY", SCRATCH({ 0x3000, 0x301F }), .arguments = any_reflector),
    SA1(0x2A8353, sa1_guards_check, "XY", SCRATCH({ 0x3000, 0x301F }, { 0x3064, 0x3065 })),
    SA1(0x2A811E, sa1_hits_check, "XY", SCRATCH({ 0x3000, 0x301F }, { 0x3064, 0x3065 })),
    SA1(0x2A8C4A, sa1_objects_clash, "", SCRATCH({ 0x3000, 0x3003 }), .domain = domain_clash, .arguments = any_objects_clash),
    SA1(0x2A8BFE, sa1_hit_record, ""),
    SA1(0x2A8E31, sa1_object_consequence, "XY", OBJECT_HIT, .domain = domain_object_hit),
    SA1(0x2A8C2F, sa1_object_hit_record, "XY", OBJECT_HIT, .domain = domain_object_meets),
    SA1(0x2A8D03, sa1_guard_record, ""),
    SA1(0x2A8D22, sa1_object_guard_record, "XY", OBJECT_HIT, .domain = domain_object_meets),
    SA1(0x2A8D45, sa1_spawn_hit_effect, ""),
    SA1(0x2A8DE2, sa1_spawn_guard_effect, ""),
    SA1(0x018518, sa1_fighter_set_state, "", .arguments = any_state),
    SA1(0x008DCC, sa1_command_10_collisions, "XY", SCRATCH({ 0x3000, 0x301F }, { 0x3064, 0x3065 }), .exit = SA1_DONE),

    SA1(0x0084C2, sa1_sprite_composite, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .domain = domain_sprite),
    SA1(0x008F02, sa1_sprite_composite_top, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .domain = domain_sprite, .arguments = any_sprite),
    SA1(0x0080C4, sa1_command_02_hide_sprites, "XY", .exit = SA1_DONE, .domain = domain_oam),
    SA1(0x0085B1, sa1_command_04_matrix, "XYm", .exit = SA1_DONE, .domain = domain_matrix, .arguments = any_matrix),
    SA1(0x008758, sa1_command_12_matrix_single, "XYm", .exit = SA1_DONE, .domain = domain_matrix, .arguments = any_matrix),
    SA1(0x008EF4, sa1_command_14_beams, "XYm", BEAM_SCRATCH, .exit = SA1_DONE, .domain = domain_beams, .arguments = any_beams),
    SA1(0x2AA36D, sa1_beam_windows, "XY", BEAM_SCRATCH, .domain = domain_beams, .arguments = any_beams),
    SA1(0x2AA3EF, sa1_beam_flare, "XY", BEAM_SCRATCH, .exit = EXIT_RTS, .domain = domain_beam, .arguments = any_beam),
    SA1(0x2AA58F, sa1_beam_disc, "XY", BEAM_SCRATCH, .exit = EXIT_RTS, .domain = domain_beam, .arguments = any_beam),
    SA1(0x2AA78D, sa1_beam_band, "XY", BEAM_SCRATCH, .exit = EXIT_RTS, .domain = domain_beam, .arguments = any_beam),
    SA1(0x2AA859, sa1_beam_cone, "XY", BEAM_SCRATCH, .exit = EXIT_RTS, .domain = domain_beam, .arguments = any_beam),
    SA1(0x0080E8, sa1_command_03_draw_fight, "XYm", SCRATCH({ 0x3000, 0x301F }), .exit = SA1_DONE, .domain = domain_draw),
    SA1(0x008157, sa1_fighter_draw, "XYm", SCRATCH({ 0x3000, 0x301F }), .domain = domain_draw),
    SA1(0x008212, sa1_fighter_shadow, "XY", SCRATCH({ 0x3000, 0x301F }), .domain = domain_oam),
    SA1(0x00843F, sa1_object_draw, "XY", SCRATCH({ 0x3000, 0x301F }), .domain = domain_object_draw),

    AI(0x2AAA26, ai_update, "Y", .exit = EXIT_RTL),
    AI(0x2AAA95, ai_hurry_up, "Yc", .exit = EXIT_RTS),
    AI(0x2AAAC7, ai_hit_when_down, "Yc", .exit = EXIT_RTS),
    AI(0x2AAB59, ai_knocked_up, "Yc", .exit = EXIT_RTS),
    AI(0x2AAB7F, ai_after_guard, "Yc", .exit = EXIT_RTS),
    AI(0x2AABE3, ai_blow_exchange, "Yc", .exit = EXIT_RTS),
    AI(0x2AAC19, ai_scene_buttons, "Yc", .exit = EXIT_RTS),
    AI(0x2AAC5B, ai_piccolo_scene, "Yc", .exit = EXIT_RTS),
    AI(0x2AAC75, ai_answer_object, "Yc", .exit = EXIT_RTL),
    AI(0x2AACCD, ai_answer_close, "Yc", .exit = EXIT_RTL),
    AI(0x2AAD89, ai_choose_often, "Yc", .exit = EXIT_RTL),
    AI(0x2AADD3, ai_choose_idle, "Yc", .exit = EXIT_RTS),
    AI(0x2AAE03, ai_choose_rarely, "Yc", .exit = EXIT_RTS),
    AI(0x2AAE3C, ai_action_run, "Y", .exit = EXIT_RTL),
    AI_PART(0x2AB2AF, ai_keep_action, "Yc", .domain = domain_keep_action, .arguments = any_ai),
    AI(0x2AB38F, ai_ignores_opponent, "Yc", .exit = EXIT_RTL),
    AI(0x2AB405, ai_choose, "Y", .exit = EXIT_RTL),
    AI(0x2AB47E, ai_choose_after_guard, "Y", .exit = EXIT_RTL),
    AI_PART(0x2AB4E1, ai_choose_against_object, "Y", .domain = domain_ai_object, .arguments = any_ai_object),
    AI(0x2AB546, ai_choose_calm, "Y", .exit = EXIT_RTL),
    AI(0x2AB597, ai_choose_bored, "Y", .exit = EXIT_RTL),
    AI(0x2AB5E8, ai_choose_knocked_up, "Y", .exit = EXIT_RTL),
    AI(0x2AB62D, ai_distance, "a", .exit = EXIT_RTL),
    AI_PART(0x2AB65F, ai_object_distance, "a", .domain = domain_ai_object, .arguments = any_ai_object),
    AI(0x2AB691, ai_much_ki, "a", .exit = EXIT_RTL),
    AI(0x2AB6A5, ai_opponent_doing, "a", .exit = EXIT_RTL),
    AI(0x2AB9A5, ai_position, "a", .exit = EXIT_RTL),
    AI_PART(0x2ABA17, ai_object_position, "a", .domain = domain_ai_object, .arguments = any_ai_object),
    AI_PART(0x2ABA89, ai_object_sort, "a", .domain = domain_ai_object, .arguments = any_ai_object),
    AI(0x2ABB8A, ai_action_set, "", .exit = EXIT_RTL),
    AI(0x2ABBB0, ai_hold_ahead, "", .exit = EXIT_RTL),
    AI_PART(0x2ABBC4, ai_play_sequence, "Y", .domain = domain_sequence, .arguments = any_ai),
    AI(0x2ABEFC, ai_hold_toward, "Y", .exit = EXIT_RTL),
    AI(0x2ABF1A, ai_dares, "c", .exit = EXIT_RTL),
    AI(0x2ABF4B, ai_next_step_if_frozen, "", .exit = EXIT_RTL),
    AI(0x2ABF5F, ai_object_coming, "c", .exit = EXIT_RTL),
    AI(0x2ABF8D, ai_opponent_long_attack, "c", .exit = EXIT_RTL),
    AI(0x2ABF97, ai_long_attack, "c", .exit = EXIT_RTL),
    AI(0x2AC00E, ai_next_step, "", .exit = EXIT_RTL),
    AI_ACTION(0x2AC07A), AI_ACTION(0x2AC09F), AI_ACTION(0x2AC0C6), AI_ACTION(0x2AC0ED), AI_ACTION(0x2AC114), AI_ACTION(0x2AC13B),
    AI_ACTION(0x2AC162), AI_ACTION(0x2AC189), AI_ACTION(0x2AC1B0), AI_ACTION(0x2AC1D7), AI_ACTION(0x2AC1FE), AI_ACTION(0x2AC225),
    AI_ACTION(0x2AC24C), AI_ACTION(0x2AC273), AI_ACTION(0x2AC29A), AI_ACTION(0x2AC2C1), AI_ACTION(0x2AC2E8), AI_ACTION(0x2AC30F),
    AI_ACTION(0x2AC336), AI_ACTION(0x2AC35D), AI_ACTION(0x2AC384), AI_ACTION(0x2AC3AB), AI_ACTION(0x2AC3D2), AI_ACTION(0x2AC3F9),
    AI_ACTION(0x2AC420), AI_ACTION(0x2AC447), AI_ACTION(0x2AC46E), AI_ACTION(0x2AC495), AI_ACTION(0x2AC4BC), AI_ACTION(0x2AC4E3),
    AI_ACTION(0x2AC50A), AI_ACTION(0x2AC531), AI_ACTION(0x2AC558), AI_ACTION(0x2AC57F), AI_ACTION(0x2AC5A6), AI_ACTION(0x2AC5CF),
    AI_ACTION(0x2AC5F8), AI_ACTION(0x2AC621), AI_ACTION(0x2AC64A), AI_ACTION(0x2AC673), AI_ACTION(0x2AC69C), AI_ACTION(0x2AC6C5),
    AI_ACTION(0x2AC6EE), AI_ACTION(0x2AC717), AI_ACTION(0x2AC740), AI_ACTION(0x2AC769), AI_ACTION(0x2AC792), AI_ACTION(0x2AC7BB),
    AI_ACTION(0x2AC7E4), AI_ACTION(0x2AC80D), AI_ACTION(0x2AC836), AI_ACTION(0x2AC85F), AI_ACTION(0x2AC888), AI_ACTION(0x2AC8AF),
    AI_ACTION(0x2AC8D6), AI_ACTION(0x2AC901), AI_ACTION(0x2AC92C), AI_ACTION(0x2AC95B), AI_ACTION(0x2AC98A), AI_ACTION(0x2AC9B5),
    AI_ACTION(0x2AC9E4), AI_ACTION(0x2ACA0F), AI_ACTION(0x2ACA36), AI_ACTION(0x2ACA61), AI_ACTION(0x2ACA8C), AI_ACTION(0x2ACABB),
    AI_ACTION(0x2ACAE2), AI_ACTION(0x2ACB09), AI_ACTION(0x2ACB30), AI_ACTION(0x2ACB61), AI_ACTION(0x2ACB92), AI_ACTION(0x2ACBBB),
    AI_ACTION(0x2ACBE4), AI_ACTION(0x2ACC0B), AI_ACTION(0x2ACC32), AI_ACTION(0x2ACC59), AI_ACTION(0x2ACC80), AI_ACTION(0x2ACCA7),
    AI_ACTION(0x2ACCCE), AI_ACTION(0x2ACCF5), AI_ACTION(0x2ACD1C), AI_ACTION(0x2ACD43), AI_ACTION(0x2ACD6A), AI_ACTION(0x2ACD91),
    AI_ACTION(0x2ACDB8), AI_ACTION(0x2ACDDF), AI_ACTION(0x2ACE06), AI_ACTION(0x2ACE2D), AI_ACTION(0x2ACE54), AI_ACTION(0x2ACE85),
    AI_ACTION(0x2ACEBA), AI_ACTION(0x2ACEEB), AI_ACTION(0x2ACF1A), AI_ACTION(0x2ACF45), AI_ACTION(0x2ACF76), AI_ACTION(0x2ACFA3),
    AI_ACTION(0x2ACFCE), AI_ACTION(0x2ACFFD), AI_ACTION(0x2AD02C), AI_ACTION(0x2AD05D), AI_ACTION(0x2AD096), AI_ACTION(0x2AD0C7),
    AI_ACTION(0x2AD0F8), AI_ACTION(0x2AD127), AI_ACTION(0x2AD152), AI_ACTION(0x2AD181), AI_ACTION(0x2AD1B2), AI_ACTION(0x2AD1E3),
    AI_ACTION(0x2AD210), AI_ACTION(0x2AD241), AI_ACTION(0x2AD272), AI_ACTION(0x2AD2A7), AI_ACTION(0x2AD2D8), AI_ACTION(0x2AD307),
    AI_ACTION(0x2AD332), AI_ACTION(0x2AD35D), AI_ACTION(0x2AD388), AI_ACTION(0x2AD3B3), AI_ACTION(0x2AD3E0), AI_ACTION(0x2AD40D),
    AI_ACTION(0x2AD43E), AI_ACTION(0x2AD469), AI_ACTION(0x2AD49E), AI_ACTION(0x2AD4D7), AI_ACTION(0x2AD508), AI_ACTION(0x2AD533),
    AI_ACTION(0x2AD564), AI_ACTION(0x2AD595), AI_ACTION(0x2AD5C6), AI_ACTION(0x2AD5F7), AI_ACTION(0x2AD628), AI_ACTION(0x2AD661),
    AI_ACTION(0x2AD692), AI_ACTION(0x2AD6C7), AI_ACTION(0x2AD6F4), AI_ACTION(0x2AD71F), AI_ACTION(0x2AD754), AI_ACTION(0x2AD78D),
    AI_ACTION(0x2AD7BC), AI_ACTION(0x2AD7F1), AI_ACTION(0x2AD822), AI_ACTION(0x2AD855), AI_ACTION(0x2AD886), AI_ACTION(0x2AD8B1),
    AI_ACTION(0x2AD8E6), AI_ACTION(0x2AD911), AI_ACTION(0x2AD946), AI_ACTION(0x2AD973), AI_ACTION(0x2AD99E), AI_ACTION(0x2AD9C9),
    AI_ACTION(0x2AD9F4), AI_ACTION(0x2ADA1F), AI_ACTION(0x2ADA50), AI_ACTION(0x2ADA7B), AI_ACTION(0x2ADAAE), AI_ACTION(0x2ADADF),
    AI_ACTION(0x2ADB14), AI_ACTION(0x2ADB49), AI_ACTION(0x2ADB7E), AI_ACTION(0x2ADBB1), AI_ACTION(0x2ADBD8), AI_ACTION(0x2ADC09),
    AI_ACTION(0x2ADC3A), AI_ACTION(0x2ADC6F), AI_ACTION(0x2ADC9A), AI_ACTION(0x2ADCCF), AI_ACTION(0x2ADCFE), AI_ACTION(0x2ADD35),
    AI_ACTION(0x2ADD62), AI_ACTION(0x2ADD8D), AI_ACTION(0x2ADDB4), AI_ACTION(0x2ADDDB), AI_ACTION(0x2ADE02), AI_ACTION(0x2ADE2D),
    AI_ACTION(0x2ADE54), AI_ACTION(0x2ADE7B), AI_ACTION(0x2ADEA2), AI_ACTION(0x2ADEC9), AI_ACTION(0x2ADEF0), AI_ACTION(0x2ADF17),
    AI_ACTION(0x2ADF3E), AI_ACTION(0x2ADF65), AI_ACTION(0x2ADF8C), AI_ACTION(0x2ADFB3), AI_ACTION(0x2ADFDA), AI_ACTION(0x2AE001),
    AI_ACTION(0x2AE028), AI_ACTION(0x2AE04F), AI_ACTION(0x2AE076), AI_ACTION(0x2AE09D), AI_ACTION(0x2AE0C4), AI_ACTION(0x2AE0EB),
    AI_ACTION(0x2AE112), AI_ACTION(0x2AE139), AI_ACTION(0x2AE160), AI_ACTION(0x2AE187), AI_ACTION(0x2AE1AE), AI_ACTION(0x2AE1D5),
    AI_ACTION(0x2AE1FC), AI_ACTION(0x2AE223), AI_ACTION(0x2AE24A), AI_ACTION(0x2AE271), AI_ACTION(0x2AE298), AI_ACTION(0x2AE2BF),
    AI_ACTION(0x2AE2E6), AI_ACTION(0x2AE30D), AI_ACTION(0x2AE338),

    MAIN(0x00A002, rotation_set, "X", SCRATCH({ 0x10, 0x10 }), .arguments = any_angle),
    MAIN(0x00BC94, background_scroll, "XY", SCRATCH({ 0x10, 0x10 }, { 0x64, 0x65 }), .wide = 1, .arguments = any_word_x),
    MAIN(0x00BC8C, background_scroll_unbounded, "XY", SCRATCH({ 0x10, 0x10 }, { 0x64, 0x65 }), .wide = 1, .arguments = any_word_x),
    MAIN(0x00BEF1, background_loop, "", SCRATCH({ 0x64, 0x65 })),

    MAIN(0x009342, frame_interrupt, "XY", SELECT_SCRATCH, .exit = EXIT_LOOP, .wide = 1, .domain = domain_any_frame, .menu = 1),
    MAIN(0x0092B7, mode_start, "XY", SELECT_SCRATCH, .exit = EXIT_LOOP, .wide = 1, .domain = domain_mode_start, .arguments = any_leftovers, .menu = 2),
    MAIN(0x0091F3, game_boot, "XY", MENU_SCRATCH, .exit = EXIT_LOOP, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x009430, mode_frame, "XY", SELECT_SCRATCH, .wide = 1, .domain = domain_any_frame, .menu = 1),
    MAIN(0x0096B2, pads_read, "", .menu = 1),
    MAIN(0x00CAF2, game_variables_init, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    SA1(0x008040, sa1_reset, "XY", SCRATCH({ 0x30A0, 0x30A1 }), .exit = 0x80BF),
    SA1_COPY(0x0080E1, sa1_command_05_sprite, sa1_sprite_composite, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .exit = SA1_DONE, .domain = domain_sprite),
    SA1_COPY(0x008EFB, sa1_command_15_sprite_top, sa1_sprite_composite_top, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .exit = SA1_DONE, .domain = domain_sprite, .arguments = any_sprite),
    MAIN(0x0096A6, nmi_disable, "", .menu = 1),
    MAIN(0x0096E8, display_off, "", .menu = 1),
    MAIN(0x00959C, display_reset, "XY", .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x0096F4, scroll_reset, "XY", .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x0096FC, scroll_send, "XY", .menu = 1),
    MAIN(0x0098AE, palettes_clear, "XY", .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x009EE4, sprites_finish, "XY", .domain = domain_oam_main, .menu = 1),
    MAIN(0x009E20, sprite_draw, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .domain = domain_sprite_asked, .menu = 1),
    MAIN(0x02FEFE, sprite_draw_top, "XY", SCRATCH({ 0x3004, 0x3008 }, { 0x3011, 0x301F }), .domain = domain_sprite_asked, .menu = 1),
    MAIN(0x00DDAA, sound_queues_clear, "", .menu = 1),
    MAIN(0x01850C, fighters_draw, "XY", SCRATCH({ 0x3000, 0x301F }), .domain = domain_draw, .menu = 1),

    MAIN(0x0288BF, palettes_keep, "XY", SCRATCH({ 0x00, 0x01 }), .menu = 1),
    MAIN(0x02896F, palettes_scale, "XY", SCRATCH({ 0x10, 0x11 }), .menu = 1),
    MAIN(0x02890C, palettes_fade_in, "XY", SCRATCH({ 0x00, 0x01 }, { 0x10, 0x11 }), .menu = 1),
    MAIN(0x028940, palettes_fade_out, "XY", SCRATCH({ 0x00, 0x01 }, { 0x10, 0x11 }), .menu = 1),
    MAIN(0x0293B4, palette_scripts_step, "XY", SCRATCH({ 0x20, 0x29 }), .domain = domain_scripts, .menu = 1),
    MAIN(0x00CB4C, test_setup, "XY", SELECT_SCRATCH, .exit = EXIT_LOOP, .wide = 1, .domain = domain_test_setup, .arguments = any_test_setup, .menu = 2),
    MAIN(0x00CC57, test_frame, "XY", SELECT_SCRATCH, .wide = 1, .arguments = any_test, .menu = 1),
    MAIN(0x00D3F2, test_page_values, "XYm", TEST_SCRATCH, .wide = 1, .arguments = any_test, .menu = 1),
    MAIN(0x00CC9C, test_line_run, "XYm", SELECT_SCRATCH, .exit = EXIT_RTS, .wide = 1, .domain = domain_test_x, .arguments = any_test, .menu = 1),
    SHOW(0x00CD06, test_stage_show), SHOW(0x00CDB5, test_fighters_show), SHOW(0x00CDEE, test_mode_show), SHOW(0x00CE02, test_switch_1_show),
    SHOW(0x00D0B8, test_switch_2_show), SHOW(0x00CE5E, test_resource_show), SHOW(0x00CFED, test_palette_show), SHOW(0x00D185, test_music_show),
    SHOW(0x00D1FC, test_sound_show),
    MAIN(0x00D25C, line_next, "XYm", .domain = domain_test, .arguments = any_test, .menu = 1),
    MAIN(0x00D26E, line_find, "XYm", .domain = domain_test, .arguments = any_test, .menu = 1),
    MAIN(0x00D27B, line_previous, "XYm", .domain = domain_test, .arguments = any_test, .menu = 1),
    MAIN(0x00D386, line_light, "XYm", TEST_SCRATCH, .wide = 1, .domain = domain_test, .arguments = any_test, .menu = 1),
    COPY(0x00D3B2, line_light, line_dim, "XYm", TEST_SCRATCH, .wide = 1, .domain = domain_test, .arguments = any_test, .menu = 1),
    MAIN(0x00D6F9, value_choose, "aXYm", TEST_SCRATCH, .arguments = any_test_value, .menu = 1),
    MAIN(0x00D6C2, switch_choose, "aXYm", TEST_SCRATCH, .arguments = any_test_value, .menu = 1),
    MAIN(0x00D74C, test_stage_scroll, "XYm", SELECT_SCRATCH, .wide = 1, .domain = domain_test, .arguments = any_test, .menu = 1),
    MAIN(0x00D456, test_tiles_map, "XYm", TEST_SCRATCH, .wide = 1, .domain = domain_test, .arguments = any_test, .menu = 1),
    COPY(0x009784, direction_repeats, right_repeats_0, "zn", TEST_SCRATCH, .arguments = any_test, .menu = 1),
    COPY(0x0097F0, direction_repeats, left_repeats_0, "zn", TEST_SCRATCH, .arguments = any_test, .menu = 1),
    COPY(0x0097BA, direction_repeats, right_repeats_1, "zn", TEST_SCRATCH, .arguments = any_test, .menu = 1),
    COPY(0x009826, direction_repeats, left_repeats_1, "zn", TEST_SCRATCH, .arguments = any_test, .menu = 1),
    MAIN(0x00B288, resource_show, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_resource_shown, .arguments = any_resource, .menu = 1),
    MAIN(0x00B468, hex_digit_draw, "XYm", TEST_SCRATCH, .wide = 1, .arguments = any_test_place, .menu = 1),
    MAIN(0x00B451, hex_byte_draw, "XYm", TEST_SCRATCH, .wide = 1, .arguments = any_test_place, .menu = 1),
    MAIN(0x00B58E, label_draw, "XYm", TEST_SCRATCH, .wide = 1, .domain = domain_word, .arguments = any_test_place, .menu = 1),
    MAIN(0x00A30E, upload_buffer_send, "XYm", .wide = 1, .domain = domain_test, .arguments = any_test, .menu = 1),
    MAIN(0x00A39D, map_upload, "XY", .wide = 1, .menu = 1),
    MAIN(0x00B341, map_clear, "XY", SCRATCH({ 0x00, 0x01 }), .wide = 1, .arguments = any_map, .menu = 2),
    MAIN(0x00B367, text_draw, "XY", SCRATCH({ 0x10, 0x11 }), .wide = 1, .domain = domain_text, .arguments = any_text, .menu = 1),
    MAIN(0x00B3B1, text_draw_line, "XY", SCRATCH({ 0x10, 0x11 }), .exit = EXIT_PLP, .wide = 1, .domain = domain_text, .arguments = any_text, .menu = 1),
    MAIN(0x00B3D8, tile16_write, "", .wide = 1, .menu = 1),
    MAIN(0x02B8C1, tile16_place, "", .wide = 1, .menu = 1),
    MAIN(0x02886F, line_color, "XY", .wide = 1, .menu = 1),
    COPY(0x028898, line_color, line_color_lit, "XY", .wide = 1, .menu = 1),
    COPY(0x009A3C, decimal_split, decimal_split_byte, "", SCRATCH({ 0x00, 0x03 }, { 0x14, 0x15 }), .menu = 1),
    MAIN(0x009A4F, decimal_split, "", SCRATCH({ 0x00, 0x03 }, { 0x15, 0x15 }), .menu = 1),
    MAIN(0x02B657, digits_draw, "XY", .wide = 1, .menu = 1),
    MAIN(0x02B12A, map_block_copy, "XY", SCRATCH({ 0x10, 0x15 }), .wide = 1, .domain = domain_block, .menu = 1),
    COPY(0x02B38B, map_block_add, map_block_darken, "XY", SCRATCH({ 0x10, 0x12 }), .wide = 1, .domain = domain_block_colored, .menu = 1),
    COPY(0x02B3B4, map_block_add, map_block_restore, "XY", SCRATCH({ 0x10, 0x12 }), .wide = 1, .domain = domain_block_colored, .menu = 1),

    MAIN(0x0287D4, light_up, "XY", .exit = EXIT_RTS, .menu = 1),
    MAIN(0x0287F7, light_down, "XY", .exit = EXIT_RTS, .menu = 1),
    MAIN(0x028A19, mosaic_grow, "XY", .menu = 1),
    MAIN(0x0289ED, mosaic_shrink, "XY", .menu = 1),
    MAIN(0x028004, title_setup, "XY", MENU_SCRATCH, .exit = 0x818E, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x0287BC, menu_lines_send, "XY", .menu = 1),
    MAIN(0x028A5C, menu_text_draw, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x028AFB, title_logo_draw, "XY", MENU_SCRATCH, .menu = 1),
    MAIN(0x028715, menu_line_show, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x02874A, sides_line_show, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x028191, title_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_screen, .menu = 1),
    MAIN(0x02851B, option_sound, "XY", .arguments = any_option, .menu = 1),
    MAIN(0x02853E, option_stage_color, "XY", .arguments = any_option, .menu = 1),
    MAIN(0x02856D, option_rush_battle, "XY", .arguments = any_option, .menu = 1),
    MAIN(0x028584, option_knock_away, "XY", .arguments = any_option, .menu = 1),
    MAIN(0x02859B, option_effect, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_option, .menu = 1),
    MAIN(0x02862C, option_music, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_option, .menu = 1),
    MAIN(0x0284E1, options_change, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_option, .menu = 1),
    MAIN(0x02869D, options_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_option, .menu = 1),
    MAIN(0x028783, options_line_show, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_option, .menu = 1),
    MAIN(0x028D98, intro_setup, "XY", MENU_SCRATCH, .exit = 0x8EC0, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x02921F, intro_disc_start, "XY", .menu = 1),
    COPY(0x029554, intro_ball_step, intro_ball_step_0, "XY", MENU_SCRATCH, .menu = 1),
    COPY(0x029590, intro_ball_step, intro_ball_step_1, "XY", MENU_SCRATCH, .menu = 1),
    COPY(0x0295E0, intro_ball_step, intro_ball_step_2, "XY", MENU_SCRATCH, .menu = 1),
    COPY(0x029630, intro_ball_step, intro_ball_step_3, "XY", MENU_SCRATCH, .menu = 1),
    COPY(0x029680, intro_ball_step, intro_ball_step_4, "XY", MENU_SCRATCH, .menu = 1),
    COPY(0x0296D0, intro_ball_step, intro_ball_step_5, "XY", MENU_SCRATCH, .menu = 1),
    COPY(0x029720, intro_ball_step, intro_ball_step_6, "XY", MENU_SCRATCH, .menu = 1),
    MAIN(0x029150, intro_wind_step, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_wind, .menu = 1),
    MAIN(0x028EC3, intro_frame, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_intro, .arguments = any_screen, .menu = 1),

    COPY(0x009734, button_repeats, button_repeats_0, "zn", .arguments = any_setting, .menu = 1),
    COPY(0x00975C, button_repeats, button_repeats_1, "zn", .arguments = any_setting, .menu = 1),
    MAIN(0x02B567, settings_send, "XY", .menu = 1),
    MAIN(0x02B585, settings_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_setting, .menu = 1),
    MAIN(0x02B517, settings_page_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_setting, .menu = 1),
    MAIN(0x02B61D, settings_line_show, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_setting, .menu = 1),
    MAIN(0x02B6B8, settings_change, "XY", .arguments = any_setting, .menu = 1),
    MAIN(0x02B6F7, setting_ki, "XY", .arguments = any_setting, .menu = 1),
    MAIN(0x02B76A, setting_attack, "XY", .arguments = any_setting, .menu = 1),
    MAIN(0x02B7D7, setting_defense, "XY", .arguments = any_setting, .menu = 1),
    MAIN(0x02B844, setting_level, "XY", .arguments = any_setting, .menu = 1),
    MAIN(0x02B883, setting_music, "XY", .arguments = any_setting, .menu = 1),
    MAIN(0x029D56, select_setup, "XY", MENU_SCRATCH, .exit = 0xA0BF, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    COPY(0x02AA21, cursor_step, cursor_step_0, "XY", .arguments = any_choice, .menu = 1),
    COPY(0x02ABFE, cursor_step, cursor_step_1, "XY", .arguments = any_choice, .menu = 1),
    COPY(0x02AE3C, cursor_draw, cursor_draw_0, "XY", MENU_SCRATCH, .arguments = any_choice, .menu = 1),
    COPY(0x02AED3, cursor_draw, cursor_draw_1, "XY", MENU_SCRATCH, .arguments = any_choice, .menu = 1),
    MAIN(0x02AE20, cursors_draw, "XY", MENU_SCRATCH, .arguments = any_choice, .menu = 1),
    COPY(0x02B084, portrait_name_draw, portrait_name_draw_0, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_choice, .menu = 1),
    COPY(0x02B0D7, portrait_name_draw, portrait_name_draw_1, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_choice, .menu = 1),
    COPY(0x02B164, portrait_tiles_send, portrait_tiles_send_0, "XY", .arguments = any_choice, .menu = 1),
    COPY(0x02B195, portrait_tiles_send, portrait_tiles_send_1, "XY", .arguments = any_choice, .menu = 1),
    COPY(0x02B1F5, portrait_palette_load, portrait_palette_load_0, "XY", .wide = 1, .arguments = any_choice, .menu = 1),
    COPY(0x02B224, portrait_palette_load, portrait_palette_load_1, "XY", .wide = 1, .arguments = any_choice, .menu = 1),
    MAIN(0x02B1C6, portraits_update, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_choice, .menu = 1),
    MAIN(0x02B253, portraits_clear, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x02A9EF, select_time_step, "XY", .menu = 1),
    MAIN(0x02B002, hourglass_step, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x02ADE0, hourglass_sand_draw, "XY", MENU_SCRATCH, .menu = 1),
    MAIN(0x02A8F4, choices_apply, "XY", MENU_SCRATCH, .arguments = any_choice, .menu = 1),
    COPY(0x02B421, stage_cursor_show, stage_cursor_show, "XYm", MENU_SCRATCH, .wide = 1, .domain = domain_places, .arguments = any_stage_choice, .menu = 1),
    COPY(0x02B493, stage_cursor_show, stage_cursor_show, "XYm", MENU_SCRATCH, .wide = 1, .domain = domain_stages, .arguments = any_stage_choice, .menu = 1),
    MAIN(0x02A844, stage_choose, "XYm", MENU_SCRATCH, .wide = 1, .domain = domain_stage_choice, .arguments = any_stage_choice, .menu = 1),
    COPY(0x02B2CA, spotlight_draw, spotlight_draw_0, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    COPY(0x02B328, spotlight_draw, spotlight_draw_1, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x02A7C5, presentation_step, "XY", SELECT_SCRATCH, .wide = 1, .domain = domain_presentation, .menu = 1),
    MAIN(0x02A0C6, select_frame, "XY", SELECT_SCRATCH, .wide = 1, .domain = domain_shown, .menu = 1),
    MAIN(0x02881A, light_raise, "XY", .exit = EXIT_RTS, .menu = 1),
    MAIN(0x028833, light_lower, "XY", .exit = EXIT_RTS, .menu = 1),
    MAIN(0x02884A, step_wait, "XY", .exit = EXIT_RTS, .menu = 1),
    MAIN(0x02BA1D, backdrop_start, "XY", .menu = 1),
    MAIN(0x02D40E, portraits_load, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_leftovers, .domain = domain_story, .menu = 2),
    MAIN(0x02EACC, line_map_send, "XY", .menu = 1),
    MAIN(0x02EAE6, dialogue_page_send, "XY", .arguments = any_dialogue, .menu = 1),
    MAIN(0x028A46, dialogue_page_clear, "XY", .wide = 1, .menu = 1),
    MAIN(0x02EBCD, dialogue_font_load, "XY", MENU_SCRATCH, .wide = 1, .menu = 1),
    MAIN(0x02EB90, dialogue_tiles_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_box_tiles, .menu = 1),
    MAIN(0x02EBF4, dialogue_box_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_box, .menu = 1),
    MAIN(0x028AAD, dialogue_glyph_draw, "", MENU_SCRATCH, .wide = 1, .domain = domain_glyph, .menu = 1),
    MAIN(0x02ED8D, dialogue_code, "XY", MENU_SCRATCH, .exit = EXIT_RTS, .arguments = any_dialogue, .menu = 1),
    MAIN(0x02EDAE, dialogue_code_apply, "XY", MENU_SCRATCH, .exit = EXIT_RTS, .wide = 1, .domain = domain_text_code, .menu = 1),
    MAIN(0x02EC59, dialogue_advance, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_dialogue, .menu = 1),
    MAIN(0x02EC43, dialogue_step, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_dialogue, .menu = 1),
    MAIN(0x02ECBE, dialogue_arrow_draw, "XY", MENU_SCRATCH, .arguments = any_dialogue, .menu = 1),

    MAIN(0x02BE74, entry_setup, "XY", MENU_SCRATCH, .exit = 0xC01A, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x02C021, entry_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_entry, .menu = 1),
    MAIN(0x02CE5F, entrant_frame_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_frame_at, .menu = 1),
    MAIN(0x02CE88, entrant_name_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_name_at, .menu = 1),
    MAIN(0x02CECF, entrants_map_send, "XY", .menu = 1),
    MAIN(0x02D000, entrant_tiles_send, "XY", .arguments = any_entry, .menu = 1),
    MAIN(0x02D039, entrant_palette_load, "XY", .wide = 1, .arguments = any_entry, .menu = 1),
    MAIN(0x02CEE9, entrant_face_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_entry, .menu = 1),
    MAIN(0x02D101, entrant_step, "XY", MENU_SCRATCH, .arguments = any_entry, .menu = 1),
    MAIN(0x02D07F, entrant_cursor_draw, "XY", MENU_SCRATCH, .arguments = any_entry, .menu = 1),
    MAIN(0x02D354, entrants_labels_draw, "XY", MENU_SCRATCH, .arguments = any_match, .menu = 1),
    MAIN(0x02D3D5, entrant_label_draw, "XY", MENU_SCRATCH, .exit = EXIT_RTS, .domain = domain_label, .menu = 1),
    MAIN(0x02C08E, table_setup, "XY", MENU_SCRATCH, .exit = 0xC2C2, .wide = 1, .domain = domain_table, .arguments = any_table, .menu = 2),
    MAIN(0x02C2C9, table_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_match, .menu = 1),
    MAIN(0x02C2F6, match_prepare, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_match, .arguments = any_match, .menu = 1),
    MAIN(0x02D254, match_text_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_match, .arguments = any_match, .menu = 1),
    MAIN(0x02D323, number_place, "XY", .exit = EXIT_RTS, .wide = 1, .domain = domain_number, .menu = 1),
    MAIN(0x02CC2E, match_lines_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_match, .arguments = any_match, .menu = 1),
    MAIN(0x02CF2B, match_wait, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_match_joined, .arguments = any_match, .menu = 1),
    COPY(0x02C87D, match_line_at, match_line_at_1, "aXYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    COPY(0x02CA1F, match_line_draw, match_line_draw_1, "XYm", .exit = EXIT_RTS, .domain = domain_line, .wide = 1, .arguments = any_match, .menu = 1),
    COPY(0x02C8BC, match_line_at, match_line_at_2, "aXYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    COPY(0x02CA74, match_line_draw, match_line_draw_2, "XYm", .exit = EXIT_RTS, .domain = domain_line, .wide = 1, .arguments = any_match, .menu = 1),
    COPY(0x02C8FB, match_line_at, match_line_at_3, "aXYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    COPY(0x02CACC, match_line_draw, match_line_draw_3, "XYm", .exit = EXIT_RTS, .domain = domain_line, .wide = 1, .arguments = any_match, .menu = 1),
    COPY(0x02C93A, match_line_at, match_line_at_4, "aXYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    COPY(0x02CB21, match_line_draw, match_line_draw_4, "XYm", .exit = EXIT_RTS, .domain = domain_line, .wide = 1, .arguments = any_match, .menu = 1),
    COPY(0x02C979, match_line_at, match_line_at_5, "aXYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    COPY(0x02CB76, match_line_draw, match_line_draw_5, "XYm", .exit = EXIT_RTS, .domain = domain_line, .wide = 1, .arguments = any_match, .menu = 1),
    COPY(0x02C9B8, match_line_at, match_line_at_6, "aXYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    COPY(0x02CBD2, match_line_draw, match_line_draw_6, "XYm", .exit = EXIT_RTS, .domain = domain_line, .wide = 1, .arguments = any_match, .menu = 1),
    COPY(0x02C9F7, match_line_at, match_line_at_7, "axYm", .exit = EXIT_RTS, .domain = domain_line, .arguments = any_match, .menu = 1),
    MAIN(0x02A503, quote_setup, "XY", MENU_SCRATCH, .exit = 0xA61C, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x02A634, quote_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_result, .menu = 1),
    MAIN(0x02B8DC, results_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_result, .menu = 1),
    MAIN(0x02D720, story_setup, "XY", SELECT_SCRATCH, .exit = EXIT_LOOP, .wide = 1, .domain = domain_story, .arguments = any_story_start, .menu = 2),
    MAIN(0x02DA73, story_frame, "XY", SELECT_SCRATCH, .wide = 1, .arguments = any_scene, .menu = 1),
    MAIN(0x02E42E, story_continue_wait, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_scene, .menu = 1),
    COPY(0x02E4B2, story_portrait_keep, story_portrait_keep_0, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_scene, .menu = 1),
    COPY(0x02E4BF, story_portrait_keep, story_portrait_keep_1, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_scene, .menu = 1),
    MAIN(0x02ED05, dialogue_write_all, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_dialogue, .menu = 1),
    MAIN(0x02ED39, dialogue_play, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_dialogue, .menu = 1),
    MAIN(0x02E665, continue_setup, "XY", MENU_SCRATCH, .exit = 0xE7FE, .wide = 1, .domain = domain_story, .arguments = any_story_start, .menu = 2),
    MAIN(0x02E801, continue_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_continue, .menu = 1),
    MAIN(0x02EB0A, continue_draw, "XY", MENU_SCRATCH, .wide = 1, .domain = domain_continue, .arguments = any_continue, .menu = 1),
    MAIN(0x02EF42, ending_setup, "XY", MENU_SCRATCH, .exit = 0xF089, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x02F08C, ending_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    MAIN(0x02FCE1, balls_return, "XY", MENU_SCRATCH, .exit = EXIT_RTS, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FD18, ball_return_step, ball_return_step_0, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FD35, ball_return_step, ball_return_step_1, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FD52, ball_return_step, ball_return_step_2, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FD6F, ball_return_step, ball_return_step_3, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FD8C, ball_return_step, ball_return_step_4, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FDA9, ball_return_step, ball_return_step_5, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    COPY(0x02FDC6, ball_return_step, ball_return_step_6, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_ending, .menu = 1),
    MAIN(0x02F18B, epilogue_setup, "XY", MENU_SCRATCH, .exit = 0xF2EC, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x02F2F3, epilogue_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_epilogue, .menu = 1),
    MAIN(0x02F48F, epilogue_wave, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_epilogue, .menu = 1),
    MAIN(0x02F4C4, epilogue_stars_move, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_epilogue, .menu = 1),
    MAIN(0x02F5E1, epilogue_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_epilogue, .menu = 1),
    MAIN(0x02F762, credits_setup, "XY", MENU_SCRATCH, .exit = 0xF908, .wide = 1, .domain = domain_story, .arguments = any_leftovers, .menu = 2),
    MAIN(0x02F90B, credits_frame, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_credits, .menu = 1),
    MAIN(0x02FCAB, credits_draw, "XY", MENU_SCRATCH, .wide = 1, .arguments = any_credits, .menu = 1),
};
const int HD_ROUTINE_COUNT = sizeof HD_ROUTINES / sizeof *HD_ROUTINES;
