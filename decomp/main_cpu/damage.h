/* Conséquences d'un coup, d'après ce que les collisions ont noté chez la victime. */
#ifndef HD_DAMAGE_H
#define HD_DAMAGE_H

#include "machine.h"

/* Coup donné par la routine d'une projection ou d'une technique, sans passer par les collisions. */
typedef struct {
    uint16_t damage, state;     /* état pris par la victime */
    uint16_t facing;            /* bit 6 : elle part vers la gauche */
    int speed_x, speed_y;       /* 16 bits bas */
    uint16_t stun;
} hd_scripted_hit;

uint16_t fighter_scripted_damage(hd_machine *m, uint16_t attacker, const hd_scripted_hit *hit);
void fighter_hit_result(hd_machine *m, uint16_t victim);
void fighter_guard_result(hd_machine *m, uint16_t victim);
void hit_by_fighter(hd_machine *m, uint16_t victim);
void hit_by_object(hd_machine *m, uint16_t victim);
void damage_apply_modifiers(hd_machine *m, uint16_t victim, uint8_t damage);
void fighter_set_reaction(hd_machine *m, uint16_t victim, uint8_t reaction);
bool fighter_crouched(const hd_machine *m, uint16_t fighter);
void fighter_knocked_out(hd_machine *m, uint16_t fighter);
uint8_t direction_between(const hd_machine *m, uint16_t from_x, uint16_t from_y, uint16_t to_x, uint16_t to_y);
void direction_vector(const hd_machine *m, uint8_t direction, uint16_t speed, uint16_t *x, uint16_t *y);

#endif
