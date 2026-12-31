/* Bus mémoire d'une cartouche SA-1, vu par chacun des deux processeurs.
 *
 * Module autonome (C11, sans dépendance), destiné à la reconstruction et au moteur natif.
 * Équivalent Python : tools/snes/bus.py ; tests/cpu/test_bus.py compare les deux sur tout
 * l'espace 24 bits. Sources matérielles : docs/memory_map.md.
 */
#ifndef HD_SA1_BUS_H
#define HD_SA1_BUS_H

#include <stdint.h>

typedef enum { HD_CPU_MAIN, HD_CPU_SA1 } hd_cpu;

typedef enum {
    HD_MEM_OPEN,          /* rien ne répond à cette adresse */
    HD_MEM_ROM,
    HD_MEM_WRAM,
    HD_MEM_IRAM,
    HD_MEM_BWRAM,
    HD_MEM_BWRAM_WINDOW,  /* bloc choisi par BMAPS ($2224) ou BMAP ($2225) */
    HD_MEM_BWRAM_BITMAP,
    HD_MEM_MMIO           /* offset = adresse basse du registre */
} hd_mem_kind;

#define HD_NO_OFFSET UINT32_MAX

typedef struct {
    hd_mem_kind kind;
    uint32_t offset;      /* HD_NO_OFFSET pour HD_MEM_OPEN et HD_MEM_BWRAM_WINDOW */
} hd_location;

typedef struct {
    uint32_t rom_size;    /* en octets, non nul */
    uint8_t mmc[4];       /* registres CXB, DXB, EXB, FXB ($2220-$2223) */
} hd_sa1_bus;

/* Bus dans l'état de mise sous tension. */
hd_sa1_bus hd_sa1_bus_reset(uint32_t rom_size);

/* Offset ROM d'une adresse 24 bits, ou HD_NO_OFFSET si elle ne désigne pas la ROM. */
uint32_t hd_sa1_rom_offset(const hd_sa1_bus *bus, uint32_t address);

hd_location hd_sa1_resolve(const hd_sa1_bus *bus, hd_cpu cpu, uint32_t address);

#endif
