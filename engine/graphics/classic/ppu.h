/* Affichage du mode Classic : les images de la console d'origine, pixel pour pixel, à partir de la mémoire vidéo et des registres.
 *
 * Ce module ne connaît ni le jeu ni la plateforme. Il reproduit ce que le jeu emploie : plans des modes 0 à 3 et 7, décalage par
 * colonne (mode 2), sprites et leurs limites par ligne, fenêtres, second écran, calculs de couleurs, mosaïque, luminosité et
 * HDMA. Une fonction absente est signalée dans `unsupported`, jamais remplacée en silence par autre chose.
 */
#ifndef HD_PPU_H
#define HD_PPU_H

#include <stdbool.h>
#include <stdint.h>

enum { PPU_WIDTH = 256, PPU_HEIGHT = 224, PPU_CHANNELS = 8 };

/* Fonctions de la console que le rendu ne reproduit pas, et que l'image demandait. */
enum {
    PPU_NO_MODE = 1,           /* modes 4 à 6 */
    PPU_NO_BIG_TILES = 2,      /* tuiles de 16 × 16 */
    PPU_NO_SETINI = 4,         /* entrelacement, 239 lignes, haute résolution ou second plan du mode 7 */
    PPU_NO_MODE_7_OPTION = 8,  /* miroir ou débordement, $211A */
    PPU_NO_SPRITE_ROTATION = 16 /* premier sprite choisi par $2103 */
};

typedef struct {
    uint16_t across, down;
} ppu_scroll;

/* Un canal HDMA, tel que réglé en $43x0-$43x7. */
typedef struct {
    uint8_t control, target, bank, data_bank;
    uint16_t table;
} ppu_channel;

typedef struct {
    uint8_t vram[0x10000], cgram[0x200], oam[0x220];
    uint8_t registers[0x40];   /* dernière valeur écrite en $2100-$213F */
    ppu_scroll scroll[4];
    uint16_t scroll_7[2];      /* mode 7 : défilement propre, et centre */
    uint16_t center[2];
    uint16_t matrix[4];
    uint16_t fixed_color;      /* mot BGR555 */
    uint8_t scroll_latch, scroll_fine_latch, latch_7, cgram_latch, oam_latch;
    uint16_t vram_address, cgram_address, oam_address;
    unsigned unsupported;
} hd_ppu;

void ppu_init(hd_ppu *p);
bool ppu_is_off(const hd_ppu *p);
void ppu_write(hd_ppu *p, uint16_t reg, uint8_t value); /* $2100-$2133 */

typedef uint8_t (*ppu_read)(const void *context, uint32_t address);

/* Dessine une image : PPU_HEIGHT lignes de PPU_WIDTH mots BGR555. Les registres gardent les valeurs laissées par la HDMA. */
void ppu_draw(hd_ppu *p, const ppu_channel channels[PPU_CHANNELS], uint8_t enabled, ppu_read read, const void *context,
              uint16_t *picture);

#endif
