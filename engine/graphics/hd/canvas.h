/* Affichage du mode HD : quatre points sur quatre pour chaque point de la console.
 *
 * Le jeu reste celui du mode Classic. La toile reçoit du moteur les mêmes lignes que l'affichage Classic (`painter`), garde chaque plan à part, et les
 * réunit à la taille HD avec les mêmes règles : ordre, fenêtres, second écran, mélanges, luminosité. Une image composée que le paquet connaît est
 * remplacée par son dessin HD ; le reste est agrandi, faute de dessin. Rien ici ne modifie le jeu. Décrit dans docs/hd_mode.md.
 */
#ifndef HD_CANVAS_H
#define HD_CANVAS_H

#include "machine.h"
#include "pack.h"
#include "ppu_lines.h"

enum { CANVAS_SCALE = 4, CANVAS_WIDTH = PPU_WIDTH * CANVAS_SCALE, CANVAS_HEIGHT = PPU_HEIGHT * CANVAS_SCALE, CANVAS_IMAGES = 32 };

typedef struct {
    bool smooth;               /* contours agrandis en suivant leur forme ; sinon, chaque point devient un carré */
    bool fine;                 /* sol en perspective, rayons et halos calculés à la taille HD */
    bool limited;              /* limites de sprites par ligne de la console ; pour les comparaisons */
} canvas_options;

typedef struct {
    hd_drawn drawn;
    pack_image image;
} canvas_image;

typedef struct {
    uint8_t registers[0x40];
    uint16_t fixed_color;
    mode_layout layout;
    unsigned palette;          /* rang dans `palettes` */
    ppu_trip trip;
} canvas_line;

typedef struct {
    canvas_options options;
    const hd_machine *machine; /* pour les couleurs de référence, dans la ROM */
    const hd_pack *pack;       /* NULL : aucun dessin */
    const hd_drawing *shown;
    const hd_ppu *ppu;
    canvas_image images[CANVAS_IMAGES];
    unsigned image_count;
    bool replaced[PPU_SPRITE_COUNT];
    canvas_line lines[PPU_HEIGHT];
    layer_line layers[PPU_BACKDROP][PPU_HEIGHT];   /* sprites, puis plans 1 à 4 */
    bool used[PPU_BACKDROP][PPU_HEIGHT];
    uint8_t owners[PPU_HEIGHT][PPU_WIDTH];
    uint8_t palettes[PPU_HEIGHT][0x200];
    unsigned palette_count;
} hd_canvas;

/* `machine`, `shown` et `pack` doivent durer autant que la toile. */
void canvas_init(hd_canvas *c, const hd_machine *machine, const hd_drawing *shown, const hd_pack *pack, canvas_options options);

/* À donner au moteur comme `painter`, avec la toile pour `painter_owner`. */
void canvas_take(hd_ppu *p, unsigned y, void *canvas);

/* Dessine les lignes `from` à `to` exclue, comptées en lignes de la console, de la dernière image reçue : mots XRGB, CANVAS_WIDTH par ligne. À appeler avant
 * que le moteur ne reparte. Deux fils peuvent dessiner deux parties de la même image. */
void canvas_paint(const hd_canvas *c, unsigned from, unsigned to, uint32_t *picture);

#endif
