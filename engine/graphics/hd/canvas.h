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

enum { CANVAS_SCALE = 4, CANVAS_WIDTH = PPU_WIDTH * CANVAS_SCALE, CANVAS_WIDE = PPU_WIDE * CANVAS_SCALE, CANVAS_HEIGHT = PPU_HEIGHT * CANVAS_SCALE, CANVAS_IMAGES = 32 };

typedef struct {
    bool smooth;               /* contours agrandis en suivant leur forme ; sinon, chaque point devient un carré */
    bool fine;                 /* sol en perspective, rayons et halos calculés à la taille HD */
    bool wide;                 /* 16/9 : en combat, plus de décor de chaque côté ; ailleurs, l'image d'origine entre deux bandes noires */
    bool limited;              /* limites de sprites par ligne de la console ; pour les comparaisons */
} canvas_options;

enum { CANVAS_PLANES = 3, CANVAS_MAP = 512 * CANVAS_SCALE };                 /* plans 1 et 2, puis le sol ; le plus grand fait 512 points de côté */

/* Le dessin d'un plan du décor, étalé en mémoire à la taille de l'image : la ligne y montre des points de toutes ses lignes quand le sol tourne. */
typedef struct {
    bool present;
    unsigned color_count;
    uint8_t colors[PACK_COLORS][3], sources[PACK_COLORS];      /* sources : couleur du jeu, de 1 à 127, que suit chaque couleur ; 0 : aucune */
    uint16_t references[PACK_COLORS];                          /* ce que vaut cette couleur dans la palette pour laquelle le plan est dessiné */
    uint8_t points[CANVAS_MAP][CANVAS_MAP];
} canvas_plane;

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
    int from;                  /* point de la console montré à gauche, pour les sprites et les fenêtres */
    bool drawn[2];             /* plans 1 et 2, ou le sol, montrés par leur dessin */
    bool open;                 /* montre ce qui dépasse de l'écran d'origine */
} canvas_line;

/* Jusqu'où va vraiment un rayon que l'original coupe au bord de l'écran. */
typedef struct {
    int left, right, x, y, radius;                 /* radius : 0 pour autre chose qu'un disque */
} canvas_beam;

typedef struct {
    canvas_options options;
    unsigned width;            /* en points de la console */
    bool fight, bands, sea;    /* en combat ; entre deux décors, derrière les bandes de vitesse ; au-dessus de la mer */
    bool short_sky;            /* le ciel de ce décor s'arrête à 384 points : il ne suit plus le décor près des bords */
    int world, shift;          /* position du décor, et de combien l'image large s'en écarte pour ne pas dépasser ses bords */
    bool parked;               /* avant la traversée, le jeu gare les combattants juste hors de son écran : l'image large ne doit pas les montrer */
    bool slid;                 /* quelque chose a glissé dans la dernière image reçue */
    canvas_beam beams[2];
    const hd_form *forms[2];   /* transformation à peindre sur les images d'origine de chaque joueur ; NULL : aucune */
    ppu_sprite more[HD_BEYOND_MAX];
    unsigned more_count;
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
    int stage;                 /* décor dont `planes` contient les dessins ; -1 : aucun */
    canvas_plane planes[CANVAS_PLANES];
    ppu_places places[2][PPU_HEIGHT];
    uint8_t owners[PPU_HEIGHT][PPU_WIDE];
    uint8_t hair[PPU_HEIGHT * PPU_WIDE];           /* pour teindre les cheveux */
    unsigned queue[PPU_HEIGHT * PPU_WIDE];
    uint8_t palettes[PPU_HEIGHT][0x200];
    unsigned palette_count;
} hd_canvas;

/* `machine`, `shown` et `pack` doivent durer autant que la toile. */
void canvas_init(hd_canvas *c, const hd_machine *machine, const hd_drawing *shown, const hd_pack *pack, canvas_options options);

/* À donner au moteur comme `painter`, avec la toile pour `painter_owner`. */
void canvas_take(hd_ppu *p, unsigned y, void *canvas);

/* Dessine les lignes `from` à `to` exclue, comptées en lignes de la console, de la dernière image reçue : mots XRGB, CANVAS_WIDTH par ligne, ou CANVAS_WIDE avec `wide`. À appeler avant
 * que le moteur ne reparte. Deux fils peuvent dessiner deux parties de la même image. */
void canvas_paint(const hd_canvas *c, unsigned from, unsigned to, uint32_t *picture);

#endif
