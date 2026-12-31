#include "sa1_bus.h"

/* Adresse effective dans une puce dont la taille n'est pas forcément une puissance de 2. */
static uint32_t mirror(uint32_t address, uint32_t size)
{
    uint32_t base = 0;
    uint32_t mask = 1u << 23;
    while (address >= size) {
        while (!(address & mask))
            mask >>= 1;
        address -= mask;
        if (size > mask) {
            size -= mask;
            base += mask;
        }
        mask >>= 1;
    }
    return base + address;
}

static hd_location at(hd_mem_kind kind, uint32_t offset)
{
    hd_location location = { kind, offset };
    return location;
}

hd_sa1_bus hd_sa1_bus_reset(uint32_t rom_size)
{
    hd_sa1_bus bus = { rom_size, { 0, 1, 2, 3 } };
    return bus;
}

uint32_t hd_sa1_rom_offset(const hd_sa1_bus *bus, uint32_t address)
{
    uint32_t bank = address >> 16 & 0xFF;
    uint32_t linear;
    if ((address & 0x408000) == 0x008000) {        /* $00-3F/$80-BF:8000-FFFF */
        linear = (bank & 0x80) << 14 | (bank & 0x3F) << 15 | (address & 0x7FFF);
        uint32_t reg = bus->mmc[linear >> 20];
        if (reg & 0x80)                            /* la fenêtre suit aussi le registre */
            linear = (reg & 7) << 20 | (linear & 0xFFFFF);
    } else if (bank >= 0xC0) {                     /* $C0-FF:0000-FFFF */
        linear = (uint32_t)(bus->mmc[bank >> 4 & 3] & 7) << 20 | (address & 0xFFFFF);
    } else {
        return HD_NO_OFFSET;
    }
    return mirror(linear, bus->rom_size);
}

hd_location hd_sa1_resolve(const hd_sa1_bus *bus, hd_cpu cpu, uint32_t address)
{
    uint32_t bank = address >> 16 & 0xFF;
    uint32_t low = address & 0xFFFF;
    uint32_t rom = hd_sa1_rom_offset(bus, address);

    if (rom != HD_NO_OFFSET)
        return at(HD_MEM_ROM, rom);

    if (!(bank & 0x40)) {                          /* $00-3F et $80-BF, moitié basse */
        if (low >= 0x2200 && low < 0x2400)
            return at(HD_MEM_MMIO, low);
        if (low >= 0x3000 && low < 0x3800)
            return at(HD_MEM_IRAM, low & 0x7FF);
        if (low >= 0x6000)
            return at(HD_MEM_BWRAM_WINDOW, HD_NO_OFFSET);
        if (cpu == HD_CPU_SA1)
            return low < 0x800 ? at(HD_MEM_IRAM, low) : at(HD_MEM_OPEN, HD_NO_OFFSET);
        if (low < 0x2000)
            return at(HD_MEM_WRAM, low);
        if ((low >= 0x2100 && low < 0x2200) || (low >= 0x4000 && low < 0x4400))
            return at(HD_MEM_MMIO, low);
        return at(HD_MEM_OPEN, HD_NO_OFFSET);
    }

    if (cpu == HD_CPU_MAIN) {
        if (bank >= 0x7E)
            return at(HD_MEM_WRAM, address & 0x1FFFF);
        return bank < 0x50 ? at(HD_MEM_BWRAM, address & 0xFFFFF) : at(HD_MEM_OPEN, HD_NO_OFFSET);
    }
    if (bank < 0x60)
        return at(HD_MEM_BWRAM, address & 0xFFFFF);
    return bank < 0x70 ? at(HD_MEM_BWRAM_BITMAP, address & 0xFFFFF) : at(HD_MEM_OPEN, HD_NO_OFFSET);
}
