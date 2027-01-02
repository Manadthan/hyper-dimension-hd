/* Images HD : un fichier fabriqué par tools/sprite_converter, lu ici sans rien copier. Décrit dans docs/hd_mode.md.
 *
 * Le fichier peut venir de n'importe qui : tout y est vérifié à l'ouverture, et rien n'y est relu sans borne ensuite.
 */
#ifndef HD_PACK_H
#define HD_PACK_H

#include "forms.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Un plan de décor : 1 ou 2 pour les plans de la console, HD_FLOOR pour le sol en perspective. Dessin entier, ancre en 0, 0. */
#define HD_STAGE(stage, plane) (0x30000000u | (uint32_t)(stage) << 16 | (uint32_t)(plane))
enum { HD_FLOOR = 3 };

/* La même image d'un combattant, transformé. */
#define HD_FORMED(name) ((name) | 0x01000000u)

/* Image vide, un simple avis : les dessins de ce combattant contiennent déjà ce que montre cette suite de ses objets, par exemple des cheveux que le jeu pose à part. */
#define HD_INCLUDED(character, number) (0x40000000u | (uint32_t)(character) << 16 | (uint32_t)(number))

enum { PACK_COLORS = 256, PACK_SIDE_MAX = 4096, PACK_SCALE_MAX = 16 };

typedef struct {
    uint32_t name;             /* HD_FIGHTER, HD_OBJECT (machine.h) ou HD_STAGE */
    unsigned scale;            /* points HD pour un point d'origine */
    unsigned width, height;
    unsigned palette;          /* numéro, dans la ROM du joueur, de la palette d'origine pour laquelle il est dessiné ; 0 : inconnue */
    int anchor_x, anchor_y;    /* point d'ancrage dans l'image, en points HD */
    const uint8_t *colors;     /* 4 octets par couleur : rouge, vert, bleu, couleur d'origine qu'elle suit (0 : la plus proche) */
    unsigned color_count;      /* la couleur k du fichier porte l'indice k + 1 ; 0 : transparent */
    const uint8_t *rows;       /* place de chaque ligne dans `data`, sur 4 octets */
} pack_image;

typedef struct {
    const uint8_t *data;
    size_t size;
    unsigned count;
    size_t entries;            /* place de la table des images */
    hd_form forms[FORMS_MAX];
    unsigned form_count;
} hd_pack;

/* Rend NULL, ou ce qui ne va pas. `data` reste à l'appelant et doit durer autant que le paquet. */
const char *pack_open(hd_pack *p, const uint8_t *data, size_t size);

bool pack_find(const hd_pack *p, uint32_t name, pack_image *out);

/* Une ligne de l'image : `width` indices. */
void pack_row(const hd_pack *p, const pack_image *image, unsigned row, uint8_t *out);

#endif
