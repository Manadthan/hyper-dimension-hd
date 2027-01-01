/* Processeur sonore (SPC700) vu par le pilote : 64 Kio de mémoire et seize registres, $F0 à $FF. */
#ifndef HD_APU_H
#define HD_APU_H

#include <stdbool.h>
#include <stdint.h>

typedef struct hd_apu hd_apu;

typedef struct {
    uint8_t (*read)(hd_apu *a, uint8_t reg);
    void (*write)(hd_apu *a, uint8_t reg, uint8_t value);
} hd_apu_hardware;

struct hd_apu {
    uint8_t ram[0x10000];
    const hd_apu_hardware *hardware;
    uint32_t cycles;           /* durée estimée du travail fait depuis la mise à zéro de ce compteur, voir apu_spend */
    /* Où en est le programme, que l'original garde dans PC et dans ses registres. Voir driver_step. */
    uint8_t stage, transfer;
    uint8_t order_before;      /* dernier ordre, gardé pendant une voix */
    uint8_t number;            /* du prochain octet attendu */
    uint16_t to;               /* adresse du prochain octet */
};

enum {
    APU_CONTROL = 0xF1,        /* minuteurs, effacement des ports, programme de démarrage */
    APU_DSP_REGISTER = 0xF2, APU_DSP_VALUE = 0xF3,
    APU_PORT_0 = 0xF4, APU_PORT_1, APU_PORT_2, APU_PORT_3,
    APU_TIMER = 0xFA,          /* période du minuteur 0, en huitièmes de milliseconde */
    APU_TICKS = 0xFD           /* périodes écoulées depuis la dernière lecture */
};

/* Cycles du SPC700 (1,024 MHz), par morceau de travail : ajustés sur le programme d'origine interprété (docs/audio.md). Le C ne se sert pas de
 * ce compte ; il permet à qui l'appelle de savoir à peu près quand chaque registre serait écrit. */
enum {
    COST_REGISTER = 4, COST_DSP = 6, COST_TURN = 13, COST_TICK = 120, COST_TRACK = 196, COST_PLAY = 137, COST_STEP = 149, COST_BYTE = 62, COST_NOTE = 340, COST_LOOK = 53,
    COST_DIVIDE = 70, COST_SLOPE = 44, COST_WAVE = 31, COST_BETWEEN = 77, COST_SEND = 952, COST_PITCH = 530, COST_VOLUME = 339, COST_DEFAULTS = 286, COST_START = 133,
    COST_ORDER = 40, COST_RECEIVE = 6, COST_STORE = 13, COST_IDLE = 3, COST_CLEAR = 3072, COST_RESET = 15440, COST_SETTLE = 1534
};
static inline void apu_spend(hd_apu *a, unsigned cost) { a->cycles += cost; }

static inline uint8_t apu_in(hd_apu *a, uint8_t reg)
{
    apu_spend(a, COST_REGISTER);
    return a->hardware->read(a, reg);
}

static inline void apu_out(hd_apu *a, uint8_t reg, int value)
{
    apu_spend(a, COST_REGISTER);
    a->hardware->write(a, reg, (uint8_t)value);
}

static inline uint16_t apu_r16(const hd_apu *a, uint16_t at)
{
    return (uint16_t)(a->ram[at] | a->ram[(uint16_t)(at + 1)] << 8);
}

static inline void apu_w16(hd_apu *a, uint16_t at, int value)
{
    a->ram[at] = (uint8_t)value;
    a->ram[(uint16_t)(at + 1)] = (uint8_t)(value >> 8);
}

/* $0FA9 et $0FB0 — SPC700. Registres du générateur de son. */
static inline void dsp_write(hd_apu *a, uint8_t reg, int value)
{
    apu_spend(a, COST_DSP);
    apu_out(a, APU_DSP_REGISTER, reg);
    apu_out(a, APU_DSP_VALUE, value);
}

static inline uint8_t dsp_read(hd_apu *a, uint8_t reg)
{
    apu_spend(a, COST_DSP);
    apu_out(a, APU_DSP_REGISTER, reg);
    return apu_in(a, APU_DSP_VALUE);
}

#endif
