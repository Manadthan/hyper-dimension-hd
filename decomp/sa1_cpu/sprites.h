/* Assemblage des sprites par le SA-1, dans la copie de l'OAM en $3400 (table haute en $35C0). */
#ifndef HD_SPRITES_H
#define HD_SPRITES_H

#include "machine.h"

/* Une image : liste d'entrées de 4 octets (x, y, attributs) terminée par x = $80. */
typedef struct {
    uint32_t image;        /* adresse sur 24 bits */
    uint8_t flags;         /* octet haut des attributs, combiné par OU exclusif ; bits 6 et 7 : retournée */
    uint16_t tiles;        /* ajouté aux attributs : première tuile */
    uint16_t x, y;
    uint32_t name;         /* HD_FIGHTER, HD_OBJECT ou 0 : sans effet sur le jeu */
} hd_sprite;

void sa1_sprite_composite(hd_machine *m, const hd_sprite *sprite);
void sa1_sprite_composite_top(hd_machine *m, const hd_sprite *sprite);
void sa1_command_02_hide_sprites(hd_machine *m);
void sa1_command_03_draw_fight(hd_machine *m);
void sa1_fighter_draw(hd_machine *m, uint16_t fighter);
bool sa1_fighter_shadow(hd_machine *m, uint16_t fighter);
void sa1_object_draw(hd_machine *m, uint16_t object);

#endif
