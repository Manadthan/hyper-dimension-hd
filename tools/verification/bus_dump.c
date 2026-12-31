/* Affiche la carte complète du bus, une ligne par page de 256 octets, pour la comparer à la
 * version Python. Usage : bus_dump TAILLE_ROM CXB DXB EXB FXB (hexadécimal) */
#include "sa1_bus.h"

#include <stdio.h>
#include <stdlib.h>

static const char *const NAMES[] = { "open", "rom", "wram", "iram", "bwram", "bwram_window", "bwram_bitmap", "mmio" };

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage : %s TAILLE_ROM CXB DXB EXB FXB\n", argv[0]);
        return 2;
    }
    hd_sa1_bus bus = hd_sa1_bus_reset((uint32_t)strtoul(argv[1], NULL, 16));
    if (bus.rom_size == 0) {
        fprintf(stderr, "taille de ROM invalide\n");
        return 2;
    }
    for (int i = 0; i < 4; i++)
        bus.mmc[i] = (uint8_t)strtoul(argv[2 + i], NULL, 16);
    for (int cpu = HD_CPU_MAIN; cpu <= HD_CPU_SA1; cpu++) {
        for (uint32_t address = 0; address < 0x1000000; address += 0x100) {
            hd_location l = hd_sa1_resolve(&bus, (hd_cpu)cpu, address);
            printf("%d %06X %s %d\n", cpu, (unsigned)address, NAMES[l.kind], l.offset == HD_NO_OFFSET ? -1 : (int)l.offset);
        }
    }
    return 0;
}
