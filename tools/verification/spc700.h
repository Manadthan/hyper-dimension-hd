/* Interpréteur du SPC700, le processeur sonore, pour contrôler le pilote reconstruit (decomp/audio). */
#ifndef HD_SPC700_H
#define HD_SPC700_H

#include "apu.h"

enum { SPC_C = 1, SPC_Z = 2, SPC_P = 0x20, SPC_V = 0x40, SPC_N = 0x80 };

typedef struct spc700 spc700;
typedef enum { SPC_FIXED, SPC_INDEXED, SPC_POINTED } spc_address;      /* adresse écrite dans l'instruction, avec index, ou lue en mémoire */
struct spc700 {
    hd_apu *apu;
    uint8_t a, x, y, sp, p;
    uint16_t pc;
    uint64_t steps, cycles;
    const char *error;
    uint8_t *executed;                             /* un octet par adresse, si non nul */
    void (*on_access)(spc700 *c, uint16_t address, bool write, spc_address kind);
    void *context;
};

bool spc_step(spc700 *c);                          /* faux si l'instruction n'est pas gérée */
void spc_push(spc700 *c, uint8_t value);

#endif
