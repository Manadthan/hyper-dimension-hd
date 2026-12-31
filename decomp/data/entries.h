/* Accès aux tables de la ROM : ressources, palettes, données des coups. */
#ifndef HD_ENTRIES_H
#define HD_ENTRIES_H

#include "machine.h"

uint32_t multiply_8x16(hd_machine *m, uint8_t factor, uint16_t value);
void resource_entry(hd_machine *m, uint16_t number);
void resource_load(hd_machine *m, uint16_t number);
void palette_entry(hd_machine *m, uint16_t number);
void palette_load(hd_machine *m, uint16_t number, uint16_t to);
void palette_load_entry(hd_machine *m, uint16_t to);
uint32_t move_data_find(const hd_machine *m, uint8_t character, uint8_t state, uint8_t phase);

/* Donnée d'un projectile : 5 octets par genre et par numéro. */
uint32_t object_data_find(const hd_machine *m, uint8_t type, uint8_t number);

#endif
