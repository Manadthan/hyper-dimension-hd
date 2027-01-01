/* Durée du travail d'une trame sur la console, estimée à partir des octets lus et écrits par le code reconstruit.
 *
 * Le moteur n'exécute pas les instructions d'origine : il ne peut pas connaître leur durée exacte. Cette estimation est ajustée
 * sur des trames mesurées dans Mesen (docs/engine.md). Elle sert à trois choses que le joueur perçoit : les
 * ralentissements, la longueur des chargements et la suite du hasard.
 */
#ifndef HD_TIMING_H
#define HD_TIMING_H

#include <stdbool.h>
#include <stdint.h>

enum {
    LINE_CLOCKS = 1364,        /* impulsions de l'horloge de 21,477 MHz */
    PICTURE_CLOCKS = 357366,   /* 262 lignes ; une image sur deux en compte 4 de moins */
    RANDOM_CLOCKS = 415        /* un tour de la boucle qui tire des nombres en attendant l'image suivante */
};

/* Travail fait pendant une trame. Octets lus, puis écrits. */
typedef struct {
    uint32_t main[2];          /* par le S-CPU */
    uint32_t sa1[16][2];       /* par le SA-1, pour chaque commande */
    uint32_t dma[2];           /* par les transferts */
    /* Par le S-CPU encore, pendant un envoi de sons ou de partition, et pendant celui d'une voix : ce sont des boucles serrées. */
    uint32_t upload[2], voice[2];
    uint32_t port_reads, upload_reads, port_writes; /* ports du processeur sonore ; les attentes y sont faites de lectures */
} engine_work;

/* `loading` : l'interruption d'affichage a été coupée, le jeu prépare un autre écran. */
int32_t work_clocks(const engine_work *work, bool loading);

/* Impulsions de la console en cycles du processeur sonore, qui a sa propre horloge : 32 040 × 32 par seconde. */
uint64_t sound_cycles(uint64_t clocks);

/* Vrai pour les modes dont la boucle principale tire des nombres ; les autres attendent sans rien faire. */
bool mode_draws_random(int mode);

#endif
