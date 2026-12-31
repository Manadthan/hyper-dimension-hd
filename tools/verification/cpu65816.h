/* Interpréteur du 65C816 en mode natif, limité à ce que le jeu utilise : ni mode décimal, ni durée des instructions.
 * Il sert d'arbitre : le code original y est exécuté, puis comparé au code reconstruit. */
#ifndef HD_CPU65816_H
#define HD_CPU65816_H

#include <stdint.h>

enum { F_C = 1, F_Z = 2, F_I = 4, F_D = 8, F_X = 16, F_M = 32, F_V = 64, F_N = 128 };

typedef struct {
    uint16_t a, x, y, s, d, pc;
    uint8_t pb, db, p;
} hd_regs;

typedef struct {
    void *context;
    uint8_t (*read)(void *context, uint32_t address);
    void (*write)(void *context, uint32_t address, uint8_t value);
} hd_cpu_bus;

/* Exécute une instruction et rend son code opération, ou -1 si elle n'est pas gérée. */
int hd_cpu_step(hd_regs *r, const hd_cpu_bus *bus);

#endif
