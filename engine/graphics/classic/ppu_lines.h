/* Morceaux de l'affichage, ligne par ligne, pour un autre dessinateur que le mode Classic. Mêmes calculs, même ordre. */
#ifndef HD_PPU_LINES_H
#define HD_PPU_LINES_H

#include "ppu.h"

enum { PPU_SPRITES = 0, PPU_BACKDROP = 5 };         /* sources d'un pixel ; les plans sont numérotés de 1 à 4 */
enum { PPU_SPRITE_COUNT = 128 };
enum { PPU_MARGIN = 46, PPU_WIDE = PPU_WIDTH + 2 * PPU_MARGIN };      /* 348 points : 16/9, avec des points larges de 8/7 */

/* Points à calculer : `width`, au plus PPU_WIDE, à partir du point `from` de l'écran de la console, qui va de 0 à 255. */
typedef struct {
    int from;
    unsigned width;
} ppu_view;

#define PPU_REG(registers, address) ((registers)[(address) - 0x2100])

typedef struct {
    uint8_t index[PPU_WIDE];   /* couleur dans la palette, 0 : rien */
    uint8_t depth[PPU_WIDE];   /* du plus lointain, 1, au plus proche ; non écrit là où il n'y a rien */
} layer_line;

/* Profondeurs d'un mode : plans, selon la priorité de la tuile, puis sprites, selon la leur. bits : 0 pour un plan absent. */
typedef struct {
    uint8_t bits[4], planes[4][2], sprites[4];
} mode_layout;

mode_layout ppu_layout(const hd_ppu *p);
unsigned ppu_mosaic(const hd_ppu *p, unsigned plane);   /* côté des blocs, 1 sans mosaïque */
void ppu_background(const hd_ppu *p, unsigned plane, unsigned bits, unsigned y, const uint8_t depths[2], ppu_view view, layer_line *out);

/* D'où vient chaque point d'une ligne de plan : sa place dans la carte, et la profondeur que lui donne sa tuile, qu'elle soit vide ou non à cet endroit. Sans mosaïque. */
typedef struct {
    uint16_t x[PPU_WIDE], y[PPU_WIDE];
    uint8_t depth[PPU_WIDE];
} ppu_places;

void ppu_background_places(const hd_ppu *p, unsigned plane, unsigned y, const uint8_t depths[2], ppu_view view, ppu_places *out);

/* Mode 7 : point de la carte montré à gauche de la ligne y, et pas d'un point au suivant, en 256es de point. */
typedef struct {
    int x, y, step_x, step_y;
} ppu_trip;

ppu_trip ppu_trip_7(const hd_ppu *p, unsigned y);
uint8_t ppu_point_7(const hd_ppu *p, int x, int y);

enum { PPU_MORE = 64 };                             /* sprites de plus, au plus */

/* Un sprite, avec sa vraie place : la mémoire des sprites n'en garde que neuf bits. */
typedef struct {
    int x;
    uint8_t y, number, flags, owner;
    bool large;
} ppu_sprite;

/* Sprites d'une ligne, puis, derrière eux, les `count` de `more`. Ceux de `skip` sont laissés de côté, et les limites de la console ne comptent que si `limited`. `owners`, s'il est là, reçoit
 * le numéro du sprite visible en chaque point. */
void ppu_sprites(const hd_ppu *p, unsigned y, const uint8_t depths[4], const bool *skip, bool limited, ppu_view view, const ppu_sprite *more, unsigned count,
                 layer_line *out, uint8_t *owners);

/* Parcourt une image : règle les registres de chaque ligne, de 1 à PPU_HEIGHT, comme la HDMA, puis appelle `line`. */
typedef void ppu_line(hd_ppu *p, unsigned y, void *owner);
void ppu_walk(hd_ppu *p, const ppu_channel channels[PPU_CHANNELS], uint8_t enabled, ppu_read read, const void *context, ppu_line *line, void *owner);

#endif
