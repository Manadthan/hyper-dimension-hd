/* Images HD : un fichier fabriqué par tools/sprite_converter, lu ici sans rien copier. Décrit dans docs/hd_mode.md.
 *
 * Le fichier peut venir de n'importe qui : tout y est vérifié à l'ouverture, et rien n'y est relu sans borne ensuite.
 */
#ifndef HD_PACK_H
#define HD_PACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { PACK_COLORS = 256, PACK_SIDE_MAX = 4096, PACK_SCALE_MAX = 16 };

typedef struct {
    uint32_t name;             /* HD_FIGHTER ou HD_OBJECT (machine.h) */
    unsigned scale;            /* points HD pour un point d'origine */
    unsigned width, height;
    int anchor_x, anchor_y;    /* point d'ancrage dans l'image, en points HD */
    const uint8_t *colors;     /* 4 octets par couleur : rouge, vert, bleu, couleur d'origine qu'elle suit (0 : la plus proche) */
    unsigned color_count;      /* la couleur k du fichier porte l'indice k + 1 ; 0 : transparent */
    const uint8_t *rows;       /* place de chaque ligne dans `data`, sur 4 octets */
} pack_image;

typedef struct {
    const uint8_t *data;
    size_t size;
    unsigned count;
} hd_pack;

/* Rend NULL, ou ce qui ne va pas. `data` reste à l'appelant et doit durer autant que le paquet. */
const char *pack_open(hd_pack *p, const uint8_t *data, size_t size);

bool pack_find(const hd_pack *p, uint32_t name, pack_image *out);

/* Une ligne de l'image : `width` indices. */
void pack_row(const hd_pack *p, const pack_image *image, unsigned row, uint8_t *out);

#endif
