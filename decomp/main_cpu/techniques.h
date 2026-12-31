/* Outils communs aux techniques des personnages : retrouver un projectile, tenir l'adversaire, ouvrir un rayon. */
#ifndef HD_TECHNIQUES_H
#define HD_TECHNIQUES_H

#include "machine.h"

/* Combattant */
void fighter_forward(hd_machine *m, uint16_t fighter, int speed);
void fighter_hit_palette_end(hd_machine *m, uint16_t fighter);
void fighter_ignore_hit(hd_machine *m, uint16_t fighter);
void fighter_technique_palette(hd_machine *m, uint16_t fighter);
void fighter_technique_graphics(hd_machine *m, uint16_t fighter);
void fighter_body_palette_load(hd_machine *m, uint16_t fighter, uint16_t number);
void fighter_jump_attack_count(hd_machine *m, uint16_t fighter);
void fighter_leap_to_opponent(hd_machine *m, uint16_t fighter);

/* Prises : les tables donnent la place et l'image de l'adversaire à chaque étape, personnage par personnage. */
void fighter_hold_opponent(hd_machine *m, uint16_t fighter, uint32_t places);
void fighter_carry_opponent(hd_machine *m, uint16_t fighter, uint32_t places);
void fighter_pose_opponent_first(hd_machine *m, uint16_t fighter, uint32_t images);
void fighter_pose_opponent(hd_machine *m, uint16_t fighter, uint32_t images);

/* Projectiles du combattant ; `kind` porte la famille en bits 0 à 3 et le numéro en bits 8 à 15. */
uint16_t object_of_kind(const hd_machine *m, uint16_t fighter, uint16_t kind);
uint16_t object_of_kinds(const hd_machine *m, uint16_t fighter, uint16_t first, uint16_t last);
uint16_t object_of_kind_or_end(const hd_machine *m, uint16_t fighter, uint16_t kind);
uint16_t object_shield(const hd_machine *m, uint16_t fighter);

/* Rayons */
void beam_place(hd_machine *m, uint16_t fighter, uint16_t ahead);
void beam_widen(hd_machine *m, uint16_t fighter, uint16_t ahead);
bool beam_grow(hd_machine *m, uint16_t fighter);
bool beam_shrink(hd_machine *m, uint16_t fighter);
bool beam_narrow(hd_machine *m, uint16_t fighter);
void screen_beam_start(hd_machine *m, uint16_t fighter);
bool screen_beam_grow(hd_machine *m, uint16_t fighter);
void screen_sparks(hd_machine *m, uint16_t fighter);

#endif
