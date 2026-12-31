/* Outils communs aux routines des projectiles et effets. */
#ifndef HD_OBJECT_TOOLS_H
#define HD_OBJECT_TOOLS_H

#include "machine.h"

#include <stddef.h>

/* Une dizaine de numéros ne font rien. */
void object_idle(hd_machine *m, uint16_t object);

/* Propriétaire et adversaire */
uint16_t object_target(uint16_t object);
bool object_owner_left(const hd_machine *m, uint16_t object, uint8_t state);
bool object_head_present(const hd_machine *m, uint16_t object);

/* Vie d'un objet : combien de trames, au plus, et tant que son propriétaire est dans un de ces états */
bool object_aged(hd_machine *m, uint16_t object, int limit);
bool object_expires(hd_machine *m, uint16_t object, int limit);
bool object_orphaned(hd_machine *m, uint16_t object, const uint8_t *states, size_t count);
#define OWNER_LEFT(m, object, ...) \
    object_orphaned(m, object, (const uint8_t[]){ __VA_ARGS__ }, sizeof (const uint8_t[]){ __VA_ARGS__ })
bool object_head_left(hd_machine *m, uint16_t object, uint8_t ground, uint8_t flight);

/* Mouvement */
void object_move(hd_machine *m, uint16_t object);
void object_flicker_move(hd_machine *m, uint16_t object);
void object_fall(hd_machine *m, uint16_t object);
void object_waver(hd_machine *m, uint16_t object);
void object_keep_on_screen(hd_machine *m, uint16_t object);
void object_drift(hd_machine *m, uint16_t object);
void object_move_x(hd_machine *m, uint16_t object);
void object_fall_y(hd_machine *m, uint16_t object);
void object_speed_ahead(hd_machine *m, uint16_t object, uint16_t speed);
void object_rise_to_target(hd_machine *m, uint16_t object);
void object_on_owner(hd_machine *m, uint16_t object, int ahead, int down);
void object_on_owner_screen(hd_machine *m, uint16_t object);
void object_place_beside(hd_machine *m, uint16_t object);
void object_place_around(hd_machine *m, uint16_t object);
void object_target_place(const hd_machine *m, uint16_t object, uint16_t *x, uint16_t *y);
void object_aim(hd_machine *m, uint16_t object, uint16_t x, uint16_t y);

/* Image, couleurs et son. Une animation finie reprend à l'image `again`, ou emporte l'objet. */
enum { OBJECT_ONCE = -1 };
void object_animate(hd_machine *m, uint16_t object, int frames, int count, int again);
void object_animate_by(hd_machine *m, uint16_t object, uint32_t durations, int count, int again);
void object_image_by_time(hd_machine *m, uint16_t object, uint32_t images);
void object_play_once(hd_machine *m, uint16_t object, uint32_t images, int count);
void object_play_loop(hd_machine *m, uint16_t object, uint32_t images, int count);
void object_blink(hd_machine *m, uint16_t object);
void object_image_from_frame(hd_machine *m, uint16_t object);
void object_cycle_image(hd_machine *m, uint16_t object, uint8_t count);
void object_alternate_12(hd_machine *m, uint16_t object);
void object_cycle_3(hd_machine *m, uint16_t object);
void object_cycle_4(hd_machine *m, uint16_t object);
void object_become(hd_machine *m, uint16_t object, uint16_t type_number);
void object_palette_smoke(hd_machine *m, uint16_t object);
void object_palette_cycle(hd_machine *m, uint16_t object, uint32_t numbers);
void object_palette_next(hd_machine *m, uint16_t object, uint32_t counter, uint32_t numbers);
void object_palette_blink(hd_machine *m, uint16_t object);
void object_palette_alternate(hd_machine *m, uint16_t object);
void object_sound(hd_machine *m, uint16_t object);

/* Tête d'un rayon : elle en tire le bord, et le fait grossir. */
void object_beam_stretch(hd_machine *m, uint16_t object, uint8_t largest);
void object_beam_stretch_from(hd_machine *m, uint16_t object, uint8_t largest, uint16_t ahead);
void object_beam_follow(hd_machine *m, uint16_t object, uint8_t largest);

void object_beam_pulse(hd_machine *m, uint16_t object, uint8_t largest, uint32_t sizes, uint8_t base);

/* Objet attaché à celui de la première place */
uint16_t object_follow_begin(hd_machine *m, uint16_t object);
void object_follow_end(hd_machine *m, uint16_t object, uint16_t followed);
void object_follow(hd_machine *m, uint16_t object, int right, int down, uint32_t durations, int count);

void random_step(hd_machine *m);
void fighter_enter_duel_end(hd_machine *m, uint16_t fighter);

#endif
