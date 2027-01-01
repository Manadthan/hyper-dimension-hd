/* Mémoires du jeu, partagées par toutes les routines reconstruites.
 *
 * Les adresses sont celles du S-CPU : WRAM en $0000-$1FFF et $7E-$7F, I-RAM en $3000-$37FF, BW-RAM en $6000-$7FFF et $40,
 * ROM ailleurs. Le SA-1 voit en plus l'I-RAM en $0000-$07FF : le code reconstruit écrit toujours $3000-$37FF.
 * Les routines gardent ainsi la disposition d'origine, ce qui permet de comparer toute la mémoire octet par octet.
 */
#ifndef HD_MACHINE_H
#define HD_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

#define HD_WRAM_SIZE 0x20000u
#define HD_IRAM_SIZE 0x800u
#define HD_BWRAM_SIZE 0x2000u

typedef struct hd_machine hd_machine;

/* Ce que les routines demandent au matériel. */
typedef struct {
    void (*write)(hd_machine *m, uint16_t reg, uint8_t value); /* écriture d'un registre $2100-$43FF */
    uint8_t (*read)(hd_machine *m, uint16_t reg);              /* lecture : ports du son, début et fin de l'affichage */
    void (*sa1)(hd_machine *m, uint8_t command);               /* commande exécutée par le SA-1, jusqu'à sa fin */
} hd_hardware;

/* Une image composée que le SA-1 vient d'assembler : ce que le mode HD lit pour la remplacer. Le jeu n'en sait rien. */
typedef struct {
    uint32_t name;        /* HD_FIGHTER ou HD_OBJECT ; 0 : sans nom */
    uint32_t mark;        /* son premier sprite, tel qu'écrit dans l'OAM, si `count` n'est pas nul : permet de vérifier que c'est toujours lui qui est montré */
    int16_t x, y;         /* point d'ancrage à l'écran */
    uint8_t flags;        /* retournement, priorité et palette, comme l'octet haut des attributs d'un sprite */
    uint8_t first, count; /* ses sprites dans l'OAM */
} hd_drawn;

/* Un sprite que l'original écarte parce qu'il commence à droite de l'écran, entre 256 et HD_BEYOND_END. Une image plus large le montre. */
typedef struct {
    int16_t x;
    uint8_t y, number, flags, large;
    uint8_t item;         /* rang de son image dans `items` */
} hd_beyond;

enum { HD_DRAWN_MAX = 64, HD_BEYOND_MAX = 64, HD_BEYOND_END = 352 };

typedef struct {
    hd_drawn items[HD_DRAWN_MAX];
    unsigned count;
    hd_beyond beyond[HD_BEYOND_MAX];
    unsigned beyond_count;
    uint8_t stage;        /* décor à l'écran : le jeu change de numéro une trame avant que l'image ne suive */
    bool formed[2];       /* transformations du mode HD (engine/characters/forms.h), par joueur */
    bool finished;        /* la trame est assemblée : la prochaine image en commence une autre */
} hd_drawing;

#define HD_FIGHTER(character, image) (0x10000000u | (uint32_t)(character) << 16 | (uint32_t)(image))
#define HD_OBJECT(family, number, image) (0x20000000u | (uint32_t)(family) << 16 | (uint32_t)(number) << 8 | (uint32_t)(image))

struct hd_machine {
    const uint8_t *rom;   /* fournie par l'utilisateur */
    uint32_t rom_size;
    const hd_hardware *hardware;
    uint32_t *accesses;   /* trois compteurs dont le moteur tire une durée : octets lus, octets écrits, et hd_toil ; NULL : rien n'est compté */
    hd_drawing *drawing;  /* images assemblées, dans l'ordre de l'OAM ; NULL : rien n'est relevé */
    uint8_t wram[HD_WRAM_SIZE];
    uint8_t iram[HD_IRAM_SIZE];
    uint8_t bwram[HD_BWRAM_SIZE];
};

/* Lectures et écritures petit-boutistes. Une lecture hors de toute mémoire rend 0, une écriture y est ignorée. */
uint8_t hd_r8(const hd_machine *m, uint32_t address);
uint16_t hd_r16(const hd_machine *m, uint32_t address);
uint32_t hd_r24(const hd_machine *m, uint32_t address);
int hd_rs16(const hd_machine *m, uint32_t address); /* mot signé */
void hd_w8(hd_machine *m, uint32_t address, int value); /* seuls les 8 ou 16 bits bas sont écrits */
void hd_w16(hd_machine *m, uint32_t address, int value);

/* Compte du travail fait sans toucher à la mémoire, par exemple une multiplication par les registres de calcul, en octets lus dont
 * la lecture durerait autant. Sans autre effet. */
/* Durée seulement : impulsions d'un calcul plus long que ses octets ne le disent, à ajouter s'il a lieu dans une trame ordinaire. */
void hd_toil(hd_machine *m, uint32_t clocks);
void hd_spend(hd_machine *m, uint32_t reads);

/* Registre de deux octets, ou deux registres voisins : octet bas d'abord. */
void hd_out16(hd_machine *m, uint16_t reg, int value);

/* Copie octet par octet, dans l'ordre des adresses. */
void hd_copy(hd_machine *m, uint32_t to, uint32_t from, uint32_t size);

/* Écart entre deux positions : |a − b| sur 16 bits signés. */
uint16_t hd_distance(uint16_t a, uint16_t b);

/* Modifie en place, comme INC, DEC, TSB et TRB. */
void hd_add8(hd_machine *m, uint32_t address, int delta);
void hd_add16(hd_machine *m, uint32_t address, int delta);
void hd_set8(hd_machine *m, uint32_t address, int bits);
void hd_clear8(hd_machine *m, uint32_t address, int bits);

#endif
