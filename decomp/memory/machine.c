#include "machine.h"
#include "sa1_bus.h"

/* Octet désigné par une adresse, ou NULL. */
static const uint8_t *locate(const hd_machine *m, uint32_t address)
{
    uint32_t bank = address >> 16 & 0xFF, low = address & 0xFFFF;
    if (bank == 0x7E || bank == 0x7F)
        return &m->wram[address & 0x1FFFF];
    if (!(bank & 0x40) && low < 0x8000) {
        if (low < 0x2000)
            return &m->wram[low];
        if (low >= 0x3000 && low < 0x3800)
            return &m->iram[low & 0x7FF];
        if (low >= 0x6000)
            return &m->bwram[low & (HD_BWRAM_SIZE - 1)];
        return 0;
    }
    if (bank >= 0x40 && bank < 0x50)
        return &m->bwram[address & (HD_BWRAM_SIZE - 1)];
    const hd_sa1_bus bus = { m->rom_size, { 0x80, 0x81, 0x82, 0x83 } }; /* choix du jeu en $00:91F9 */
    uint32_t offset = hd_sa1_rom_offset(&bus, address);
    return offset == HD_NO_OFFSET ? 0 : &m->rom[offset];
}

/* Banques $60 à $6F du SA-1 : la BW-RAM vue comme une image, un point de 4 bits par adresse. Le jeu ne choisit jamais l'autre format
 * ($223F), et tout le reste de ces adresses ne répond pas. */
static bool bitmap(uint32_t address) { return (address >> 20 & 15) == 6; }
static uint32_t bitmap_at(uint32_t address) { return (address & 0xFFFFF) >> 1 & (HD_BWRAM_SIZE - 1); }

static void count(const hd_machine *m, bool write)
{
    if (m->accesses)
        m->accesses[write]++;
}

void hd_spend(hd_machine *m, uint32_t reads)
{
    if (m->accesses)
        m->accesses[0] += reads;
}

void hd_toil(hd_machine *m, uint32_t clocks)
{
    if (m->accesses)
        m->accesses[2] += clocks;
}

uint8_t hd_r8(const hd_machine *m, uint32_t address)
{
    count(m, false);
    const uint8_t *p = locate(m, address);
    if (p)
        return *p;
    return bitmap(address) ? m->bwram[bitmap_at(address)] >> (address & 1) * 4 & 15 : 0;
}

uint16_t hd_r16(const hd_machine *m, uint32_t address)
{
    return (uint16_t)(hd_r8(m, address) | hd_r8(m, address + 1) << 8);
}

uint32_t hd_r24(const hd_machine *m, uint32_t address)
{
    return hd_r16(m, address) | (uint32_t)hd_r8(m, address + 2) << 16;
}

int hd_rs16(const hd_machine *m, uint32_t address)
{
    return (int16_t)hd_r16(m, address);
}

void hd_w8(hd_machine *m, uint32_t address, int value)
{
    count(m, true);
    const uint8_t *p = locate(m, address);
    if (!p) {
        if (bitmap(address)) {
            uint8_t *points = &m->bwram[bitmap_at(address)], shift = address & 1 ? 4 : 0;
            *points = (uint8_t)((*points & 0xF0 >> shift) | (value & 15) << shift);
        }
        return;
    }
    if (p >= m->wram && p < m->wram + HD_WRAM_SIZE)
        m->wram[p - m->wram] = (uint8_t)value;
    else if (p >= m->iram && p < m->iram + HD_IRAM_SIZE)
        m->iram[p - m->iram] = (uint8_t)value;
    else if (p >= m->bwram && p < m->bwram + HD_BWRAM_SIZE)
        m->bwram[p - m->bwram] = (uint8_t)value;
}

void hd_w16(hd_machine *m, uint32_t address, int value)
{
    hd_w8(m, address, value);
    hd_w8(m, address + 1, value >> 8);
}

void hd_add8(hd_machine *m, uint32_t address, int delta)
{
    hd_w8(m, address, hd_r8(m, address) + delta);
}

void hd_add16(hd_machine *m, uint32_t address, int delta)
{
    hd_w16(m, address, hd_r16(m, address) + delta);
}

void hd_set8(hd_machine *m, uint32_t address, int bits)
{
    hd_w8(m, address, hd_r8(m, address) | bits);
}

void hd_clear8(hd_machine *m, uint32_t address, int bits)
{
    hd_w8(m, address, hd_r8(m, address) & ~bits);
}

void hd_out16(hd_machine *m, uint16_t reg, int value)
{
    m->hardware->write(m, reg, (uint8_t)value);
    m->hardware->write(m, (uint16_t)(reg + 1), (uint8_t)(value >> 8));
}

void hd_copy(hd_machine *m, uint32_t to, uint32_t from, uint32_t size)
{
    for (uint32_t i = 0; i < size; i++)
        hd_w8(m, to + i, hd_r8(m, from + i));
}

uint16_t hd_distance(uint16_t a, uint16_t b)
{
    uint16_t gap = (uint16_t)(a - b);
    return gap & 0x8000 ? (uint16_t)(b - a) : gap;
}
