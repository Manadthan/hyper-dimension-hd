/* Processeur sonore de la console : le pilote reconstruit, son minuteur, ses ports et le générateur de son.
 *
 * Sur la console il travaille en même temps que le reste. Ici il avance à la demande : tout accès à un port le mène d'abord jusqu'à
 * l'instant de cet accès. Le pilote reconstruit ne connaît pas la durée de ses instructions ; elle est estimée (apu_spend).
 */
#ifndef HD_PROCESSOR_H
#define HD_PROCESSOR_H

#include "apu.h"
#include "dsp.h"

#include <stdbool.h>
#include <stdint.h>

enum {
    SOUND_CYCLES_PER_SAMPLE = DSP_STEPS,
    SOUND_RATE = 32040,        /* échantillons par seconde : mesuré sur des consoles, et valeur de Mesen ; la théorie dit 32 000 */
    SOUND_QUEUE = 1 << 18      /* échantillons gardés, huit secondes : un chargement se calcule d'un coup, et dure deux secondes */
};

typedef struct { uint64_t at; uint8_t port, value; } port_change;

typedef struct {
    hd_apu apu;                /* premier membre : le matériel retrouve le processeur à partir de lui */
    hd_dsp dsp;
    uint8_t dsp_register;
    uint8_t in[4], out[4];     /* ports, vus par le pilote et par le S-CPU */
    port_change changes[32];   /* écrits par le morceau de travail en cours, pas encore arrivés */
    uint8_t change_count;
    bool starting;             /* le programme de démarrage de la console attend un envoi */
    uint64_t time;             /* cycle où le prochain morceau de travail commence */
    uint64_t dsp_time;
    uint64_t timer_start, periods;                 /* minuteur de 2 ms ; périodes déjà lues */
    bool timer_on;
    int16_t queue[SOUND_QUEUE][2];
    uint32_t taken, made;      /* échantillons, depuis le début */
} hd_processor;

void processor_init(hd_processor *s);

/* Les instants sont en cycles du processeur sonore (1,025 MHz) depuis la mise sous tension. */
void processor_run(hd_processor *s, uint64_t until);
void processor_write(hd_processor *s, uint64_t now, unsigned port, uint8_t value);
uint8_t processor_read(hd_processor *s, uint64_t now, unsigned port);

bool processor_receives(const hd_processor *s);    /* un envoi de sons ou de partition est en cours */
bool processor_listens(const hd_processor *s);     /* une voix arrive */

/* Échantillons stéréo produits avant `until`, au plus `room` ; rend leur nombre. */
uint32_t processor_samples(hd_processor *s, uint64_t until, int16_t (*out)[2], uint32_t room);

#endif
