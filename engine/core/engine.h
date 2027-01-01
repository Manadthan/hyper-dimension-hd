/* Moteur du mode Classic : fait tourner le code reconstruit du jeu, image par image, et en tire l'image à montrer.
 *
 * Le code reconstruit parle à la console d'origine par ses registres ; ce module y répond. Il ne connaît ni fenêtre, ni
 * haut-parleur, ni manette réelle : la plateforme lui donne les boutons et reprend les images. Aucune variable globale : deux
 * moteurs peuvent tourner côte à côte.
 */
#ifndef HD_ENGINE_H
#define HD_ENGINE_H

#include "machine.h"
#include "ppu.h"
#include "timing.h"

#include <stdbool.h>
#include <stdint.h>

/* Boutons, dans l'ordre des registres $4218 et $421A. */
enum {
    PAD_R = 0x0010, PAD_L = 0x0020, PAD_X = 0x0040, PAD_A = 0x0080, PAD_RIGHT = 0x0100, PAD_LEFT = 0x0200, PAD_DOWN = 0x0400,
    PAD_UP = 0x0800, PAD_START = 0x1000, PAD_SELECT = 0x2000, PAD_Y = 0x4000, PAD_B = 0x8000
};

/* Le processeur sonore, vu à travers ses quatre ports. */
typedef struct {
    void (*write)(void *context, unsigned port, uint8_t value);
    uint8_t (*read)(void *context, unsigned port);
    void *context;
} engine_sound;

typedef enum { ENGINE_OK, ENGINE_BAD_ROM } engine_status;

typedef struct {
    hd_machine m;              /* premier membre : le matériel retrouve le moteur à partir de lui */
    hd_ppu ppu;
    uint8_t dma[0x80];         /* $4300-$437F */
    uint8_t hdma;              /* $420C : canaux en marche */
    uint16_t pads[2];
    bool vblank;
    bool loading;              /* l'interruption d'affichage a été coupée pendant le travail en cours */
    int32_t left;              /* impulsions qu'il reste à ce travail au début de l'image ; négatif : attente déjà passée */
    engine_work work;
    engine_sound sound;
    uint16_t picture[PPU_WIDTH * PPU_HEIGHT]; /* mots BGR555 */
} hd_engine;

/* `rom` reste à l'appelant, et doit durer autant que le moteur. Seule la version étudiée est acceptée. */
engine_status engine_init(hd_engine *e, const uint8_t *rom, uint32_t rom_size, const engine_sound *sound);

/* Mise sous tension. Les premières images sont celles du chargement. */
void engine_boot(hd_engine *e);

typedef enum {
    ENGINE_PLAYED,             /* le jeu a avancé d'une trame */
    ENGINE_LATE,               /* ralentissement : la trame précédente n'est pas finie */
    ENGINE_LOADING
} engine_step_kind;

/* Une image de la console, au rythme d'origine : 60,099 par seconde. `picture` contient ensuite ce qu'elle montre. */
engine_step_kind engine_step(hd_engine *e, uint16_t pad_1, uint16_t pad_2);

/* --- Morceaux d'engine_step, pour rejouer une partie dont le rythme est connu d'avance. */

/* L'interruption d'affichage, et avec elle tout le jeu. `late` : elle arrive avant la fin de la trame précédente. */
void engine_frame(hd_engine *e, uint16_t pad_1, uint16_t pad_2, bool late);
void engine_draw(hd_engine *e);                    /* l'image de l'état présent */

#endif
