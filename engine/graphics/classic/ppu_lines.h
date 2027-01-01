/* Morceaux de l'affichage, ligne par ligne, pour un autre dessinateur que le mode Classic. Mêmes calculs, même ordre. */
#ifndef HD_PPU_LINES_H
#define HD_PPU_LINES_H

#include "ppu.h"

enum { PPU_SPRITES = 0, PPU_BACKDROP = 5 };         /* sources d'un pixel ; les plans sont numérotés de 1 à 4 */
enum { PPU_SPRITE_COUNT = 128 };

#define PPU_REG(registers, address) ((registers)[(address) - 0x2100])

typedef struct {
    uint8_t index[PPU_WIDTH];  /* couleur dans la palette, 0 : rien */
    uint8_t depth[PPU_WIDTH];  /* du plus lointain, 1, au plus proche ; non écrit là où il n'y a rien */
} layer_line;

/* Profondeurs d'un mode : plans, selon la priorité de la tuile, puis sprites, selon la leur. bits : 0 pour un plan absent. */
typedef struct {
    uint8_t bits[4], planes[4][2], sprites[4];
} mode_layout;

mode_layout ppu_layout(const hd_ppu *p);
unsigned ppu_mosaic(const hd_ppu *p, unsigned plane);   /* côté des blocs, 1 sans mosaïque */
void ppu_background(const hd_ppu *p, unsigned plane, unsigned bits, unsigned y, const uint8_t depths[2], layer_line *out);

/* Mode 7 : point de la carte montré à gauche de la ligne y, et pas d'un point au suivant, en 256es de point. */
typedef struct {
    int x, y, step_x, step_y;
} ppu_trip;

ppu_trip ppu_trip_7(const hd_ppu *p, unsigned y);
uint8_t ppu_point_7(const hd_ppu *p, int x, int y);

/* Sprites d'une ligne. Ceux de `skip` sont laissés de côté, et les limites de la console ne comptent que si `limited`. `owners`, s'il est là, reçoit
 * le numéro du sprite visible en chaque point. */
void ppu_sprites(const hd_ppu *p, unsigned y, const uint8_t depths[4], const bool *skip, bool limited, layer_line *out, uint8_t *owners);

/* Parcourt une image : règle les registres de chaque ligne, de 1 à PPU_HEIGHT, comme la HDMA, puis appelle `line`. */
typedef void ppu_line(hd_ppu *p, unsigned y, void *owner);
void ppu_walk(hd_ppu *p, const ppu_channel channels[PPU_CHANNELS], uint8_t enabled, ppu_read read, const void *context, ppu_line *line, void *owner);

#endif
