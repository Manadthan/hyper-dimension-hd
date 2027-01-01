/* Moteur du mode Classic : fait tourner le code reconstruit du jeu, image par image, et en tire l'image à montrer.
 *
 * Le code reconstruit parle à la console d'origine par ses registres ; ce module y répond. Il ne connaît ni fenêtre, ni
 * haut-parleur, ni manette réelle : la plateforme lui donne les boutons et reprend les images. Aucune variable globale : deux
 * moteurs peuvent tourner côte à côte.
 */
#ifndef HD_ENGINE_H
#define HD_ENGINE_H

#include "forms.h"
#include "machine.h"
#include "ppu_lines.h"
#include "processor.h"
#include "timing.h"

#include <stdbool.h>
#include <stdint.h>

/* Boutons, dans l'ordre des registres $4218 et $421A. */
enum {
    PAD_R = 0x0010, PAD_L = 0x0020, PAD_X = 0x0040, PAD_A = 0x0080, PAD_RIGHT = 0x0100, PAD_LEFT = 0x0200, PAD_DOWN = 0x0400,
    PAD_UP = 0x0800, PAD_START = 0x1000, PAD_SELECT = 0x2000, PAD_Y = 0x4000, PAD_B = 0x8000
};

enum { ENGINE_SAMPLES = 600 };  /* au plus, par image ; 533 ou 534 d'ordinaire */

typedef enum { ENGINE_OK, ENGINE_BAD_ROM } engine_status;

typedef struct {
    hd_machine m;              /* premier membre : le matériel retrouve le moteur à partir de lui */
    hd_ppu ppu;
    uint8_t dma[0x80];         /* $4300-$437F */
    uint8_t hdma;              /* $420C : canaux en marche */
    uint16_t pads[2];
    bool vblank;
    bool loading;              /* l'interruption d'affichage a été coupée pendant le travail en cours */
    uint64_t clock;            /* début de l'image en cours, en impulsions depuis la mise sous tension */
    uint64_t busy;             /* fin du travail en cours */
    bool beams_wait;           /* les rayons (commande 14) sont demandés, pas encore calculés */
    engine_work work;
    uint64_t reached;          /* instant où en est ce travail : ne recule jamais */
    hd_processor sound;
    int16_t samples[ENGINE_SAMPLES][2];            /* son de l'image, à SOUND_RATE échantillons par seconde */
    uint32_t sample_count;
    uint16_t picture[PPU_WIDTH * PPU_HEIGHT]; /* mots BGR555 */
    /* Mode HD : un autre dessinateur reçoit les lignes, et `picture` n'est plus écrite. Il trouve dans `shown` les images composées à l'écran. */
    ppu_line *painter;
    void *painter_owner;
    hd_drawing prepared, shown;
    hd_forms forms;            /* transformations : aucune tant que forms_set n'en donne pas, et jamais en mode Classic */
} hd_engine;

/* Vrai pour la seule version étudiée, sans en-tête. */
bool engine_knows(const uint8_t *rom, uint32_t rom_size);

/* `rom` reste à l'appelant, et doit durer autant que le moteur. Seule la version étudiée est acceptée. */
engine_status engine_init(hd_engine *e, const uint8_t *rom, uint32_t rom_size);

/* Mise sous tension. Les premières images sont celles du chargement. */
void engine_boot(hd_engine *e);

typedef enum {
    ENGINE_PLAYED,             /* le jeu a avancé d'une trame */
    ENGINE_LATE,               /* ralentissement : la trame précédente n'est pas finie */
    ENGINE_LOADING
} engine_step_kind;

/* Une image de la console, au rythme d'origine : 60,099 par seconde. `picture` et `samples` contiennent ensuite ce
 * qu'elle montre et fait entendre. */
engine_step_kind engine_step(hd_engine *e, uint16_t pad_1, uint16_t pad_2);

/* --- Morceaux d'engine_step, pour rejouer une partie dont le rythme est connu d'avance. */

/* Place le moteur au début d'une image, comptée depuis la mise sous tension. */
void engine_at(hd_engine *e, uint32_t image);

/* L'interruption d'affichage, et avec elle tout le jeu. `late` : elle arrive avant la fin de la trame précédente. */
void engine_frame(hd_engine *e, uint16_t pad_1, uint16_t pad_2, bool late);
void engine_draw(hd_engine *e);                    /* l'image de l'état présent */
void engine_listen(hd_engine *e);                  /* le son, jusqu'à la fin de l'image */

#endif
