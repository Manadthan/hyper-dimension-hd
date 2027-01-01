/* Générateur de son de la console (S-DSP) : huit voix, enveloppes, bruit, écho. Ne connaît ni le jeu ni le reste du moteur.
 *
 * La puce fait un échantillon stéréo en 32 pas. Chaque registre est lu à un pas précis, et le calcul d'une voix s'étale sur une
 * trentaine de pas ; cet ordre est conservé, parce qu'il décide de ce que donne un registre changé en cours de route.
 */
#ifndef HD_DSP_H
#define HD_DSP_H

#include <stdbool.h>
#include <stdint.h>

enum { DSP_VOICES = 8, DSP_STEPS = 32 };

typedef struct {
    int16_t samples[12];       /* trois blocs de quatre valeurs décodées, à la suite en boucle */
    uint8_t first;             /* la plus ancienne des quatre */
    uint16_t block;            /* bloc BRR en cours, et octet dans ce bloc */
    uint8_t offset;
    int32_t position;          /* entre les valeurs, sur 12 bits ; les deux bits du dessus en choisissent une parmi quatre */
    uint8_t phase;             /* de l'enveloppe */
    uint8_t delay;             /* échantillons avant qu'une note lancée ne sonne */
    int32_t envelope, envelope_before;             /* la seconde n'est pas bornée */
    uint8_t envelope_read;     /* ce que montrera le registre ENVX */
} dsp_voice;

typedef struct {
    uint8_t *ram;              /* 64 Kio partagés avec le processeur sonore */
    uint8_t registers[128];
    dsp_voice voices[DSP_VOICES];
    uint8_t step;
    int32_t counter;
    int32_t noise;
    bool second;               /* les débuts et fins de note ne sont lus qu'un échantillon sur deux */
    uint8_t keys_asked, keys_on, keys_off;
    /* Valeurs gardées d'un pas à l'autre, communes aux huit voix qui se suivent. */
    uint8_t ended, envelope_out, sample_out;       /* ENDX, ENVX et OUTX, avant d'être visibles */
    uint8_t modulated, noisy, echoed, directory, source, adsr_1, header, data, looped;
    uint16_t entry, block_next;
    int32_t pitch, output;
    int32_t main[2], echo[2], echo_in[2], sound_left;
    int16_t history[8][2];
    uint8_t history_at, echo_page, echo_flags;
    uint16_t echo_at, echo_offset, echo_length;
    int16_t gauss[512];
} hd_dsp;

void dsp_init(hd_dsp *d, uint8_t *ram);
uint8_t dsp_get(const hd_dsp *d, uint8_t reg);
void dsp_set(hd_dsp *d, uint8_t reg, uint8_t value);

/* Un pas. Vrai quand un échantillon est prêt : gauche puis droite. */
bool dsp_step(hd_dsp *d, int16_t out[2]);

#endif
