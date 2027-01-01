#include "console.h"
#include "sa1_bus.h"

#include <stdlib.h>
#include <string.h>

/* Carte du bus par pages de 256 octets, tirée de hd_sa1_resolve : genre sur 8 bits, puis décalage. */
static uint32_t pages[2][0x10000];

static void build_pages(uint32_t rom_size)
{
    hd_sa1_bus bus = { rom_size, { 0x80, 0x81, 0x82, 0x83 } };
    for (int id = 0; id < 2; id++) {
        for (uint32_t page = 0; page < 0x10000; page++) {
            hd_location at = hd_sa1_resolve(&bus, id ? HD_CPU_SA1 : HD_CPU_MAIN, page << 8);
            uint32_t offset = at.kind == HD_MEM_BWRAM_WINDOW ? page << 8 : at.offset;
            if (at.kind == HD_MEM_BWRAM || at.kind == HD_MEM_BWRAM_WINDOW) {
                offset &= HD_BWRAM_SIZE - 1;
                at.kind = HD_MEM_BWRAM;
            }
            pages[id][page] = (uint32_t)at.kind << 24 | (offset & 0xFFFFFF);
        }
    }
}

static void fail(hd_console *c, int id, const char *message)
{
    if (!c->error) {
        c->error = message;
        c->error_pc = (uint32_t)c->cpu[id].pb << 16 | c->cpu[id].pc;
    }
}

/* --- Registres du S-CPU */

static void video_write(hd_console *c, uint16_t reg, uint8_t value)
{
    hd_video *v = c->video;
    if (!v)
        return;
    switch (reg) {
    case 0x2102: v->oam_address = (uint16_t)((v->oam_address & 0x200) | value << 1); break;
    case 0x2103: v->oam_address = (uint16_t)((v->oam_address & 0x1FE) | (value & 1) << 9); break;
    case 0x2104: v->oam[v->oam_address % sizeof v->oam] = value; v->oam_address = (uint16_t)((v->oam_address + 1) & 0x3FF); break;
    case 0x2116: v->vram_address = (uint16_t)((v->vram_address & 0xFF00) | value); break;
    case 0x2117: v->vram_address = (uint16_t)((v->vram_address & 0x00FF) | value << 8); break;
    case 0x2118: case 0x2119: {
        static const uint8_t STEPS[4] = { 1, 32, 128, 128 };
        v->vram[(uint16_t)(v->vram_address << 1 | (reg & 1))] = value;
        if ((c->vram_mode >> 7) == (reg & 1))
            v->vram_address = (uint16_t)(v->vram_address + STEPS[c->vram_mode & 3]);
        break;
    }
    case 0x2121: v->cgram_address = (uint16_t)(value << 1); break;
    case 0x2122: v->cgram[v->cgram_address & 0x1FF] = value; v->cgram_address++; break;
    default: break;
    }
}

static uint8_t bus_read(hd_console *c, int id, uint32_t address);

static void main_write(hd_console *c, uint16_t reg, uint8_t value);
static void sa1_begin(hd_console *c);

static void run_dma(hd_console *c, uint8_t channels)
{
    static const uint8_t PATTERNS[8][4] = { { 0, 0, 0, 0 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 },
                                            { 0, 1, 2, 3 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 } };
    for (int channel = 0; channel < 8; channel++) {
        if (!(channels >> channel & 1))
            continue;
        uint8_t *r = &c->dma[channel * 16];
        uint32_t size = (uint32_t)(r[5] | r[6] << 8), bank = (uint32_t)r[4] << 16;
        uint16_t source = (uint16_t)(r[2] | r[3] << 8);
        if (r[0] & 0x80)
            fail(c, CPU_MAIN, "DMA vers la mémoire non gérée");
        for (uint32_t i = 0; i < (size ? size : 0x10000); i++) {
            main_write(c, (uint16_t)(0x2100 | (uint8_t)(r[1] + PATTERNS[r[0] & 7][i & 3])), bus_read(c, CPU_MAIN, bank | source));
            if (!(r[0] & 0x08))
                source = (uint16_t)(source + (r[0] & 0x10 ? -1 : 1));
        }
        r[2] = (uint8_t)source;
        r[3] = (uint8_t)(source >> 8);
        r[5] = r[6] = 0;
    }
}

/* Le pilote recopie dans un port l'ordre reçu ; pendant un envoi, le port 0 rend le compteur. */
static void apu_write(hd_console *c, int port, uint8_t value)
{
    uint8_t previous = c->apu[0];
    if (!port && c->apu_answers && !--c->apu_answers)
        c->apu_silent = true;
    if (!port && c->apu_silent)
        return;
    c->apu[port] = value;
    if (port)
        return;
    if (c->apu_ready && value == 0xCC) {
        c->apu_ready = false;
        c->apu_loading = c->apu[1] != 0;
    } else if (c->apu_loading) {
        if (value != (uint8_t)(previous + 1) && value != 0)
            c->apu_loading = c->apu[1] != 0;
    } else if (value == 0xFF) {
        c->apu_ready = true;
    }
}

static uint8_t apu_read(const hd_console *c, int port)
{
    if (c->apu_ready && port < 2)
        return port ? 0xBB : 0xAA;
    switch (port) {
    case 2: return c->apu[0];
    case 3: return 0;
    default: return c->apu[port];
    }
}

static void main_write(hd_console *c, uint16_t reg, uint8_t value)
{
    switch (reg) { /* calcul : sans effet visible, donc hors de l'empreinte */
    case 0x4202: c->factor = value; return;
    case 0x4203: c->product = (uint16_t)(c->factor * value); return;
    case 0x4204: c->dividend = (uint16_t)((c->dividend & 0xFF00) | value); return;
    case 0x4205: c->dividend = (uint16_t)((c->dividend & 0x00FF) | value << 8); return;
    case 0x4206:
        c->quotient = value ? c->dividend / value : 0xFFFF;
        c->product = value ? c->dividend % value : c->dividend;
        return;
    default: break;
    }
    c->written = (c->written ^ ((uint64_t)reg << 8 | value)) * 0x100000001B3u;
    if (reg >= 0x2140 && reg < 0x2180) {
        apu_write(c, reg & 3, value);
    } else if (reg == 0x2180) {
        c->m.wram[c->wram_address] = value;
        c->high_wram = true;
        c->wram_address = (c->wram_address + 1) & 0x1FFFF;
    } else if (reg >= 0x2181 && reg < 0x2184) {
        int shift = 8 * (reg - 0x2181);
        c->wram_address = ((c->wram_address & ~(0xFFu << shift)) | (uint32_t)value << shift) & 0x1FFFF;
    } else if (reg == 0x2115) {
        c->vram_mode = value;
    } else if (reg < 0x2140) {
        video_write(c, reg, value);
    } else if (reg == 0x4200) {
        c->nmi_enabled = value & 0x80;
    } else if (reg == 0x420B) {
        run_dma(c, value);
    } else if (reg >= 0x4300 && reg < 0x4380) {
        c->dma[reg - 0x4300] = value;
    } else if (reg == 0x2203 || reg == 0x2204) {
        int shift = 8 * (reg - 0x2203);
        c->sa1_start = (uint16_t)((c->sa1_start & 0xFF00 >> shift) | value << shift);
    } else if (reg == 0x2200) {
        if (!(value & 0x20) && (c->sa1_control & 0x20))
            sa1_begin(c);
        c->sa1_control = value;
    }
}

static uint8_t main_read(hd_console *c, uint16_t reg)
{
    if (reg >= 0x2140 && reg < 0x2180)
        return apu_read(c, reg & 3);
    switch (reg) {
    case 0x213E: return 0x01;
    case 0x213F: return 0x03;                       /* console NTSC */
    case 0x4210: return 0x82;
    case 0x4212: c->vblank = !c->vblank; return c->vblank ? 0x80 : 0;
    case 0x4214: return (uint8_t)c->quotient;
    case 0x4215: return (uint8_t)(c->quotient >> 8);
    case 0x4216: return (uint8_t)c->product;
    case 0x4217: return (uint8_t)(c->product >> 8);
    case 0x4218: return (uint8_t)c->pads[0];
    case 0x4219: return (uint8_t)(c->pads[0] >> 8);
    case 0x421A: return (uint8_t)c->pads[1];
    case 0x421B: return (uint8_t)(c->pads[1] >> 8);
    default:
        fail(c, CPU_MAIN, "lecture d'un registre non géré");
        return 0;
    }
}

/* --- Registres du SA-1 */

static void sa1_compute(hd_console *c)
{
    int32_t left = (int16_t)c->sa1_factor;
    if (c->sa1_math & 2) {
        c->sa1_result = (c->sa1_result + (uint64_t)(int64_t)(left * (int16_t)c->sa1_operand)) & 0xFFFFFFFFFF;
    } else if (!(c->sa1_math & 1)) {
        c->sa1_result = (uint32_t)(left * (int16_t)c->sa1_operand);
    } else if (!c->sa1_operand) {
        c->sa1_result = 0;
    } else {
        int32_t divisor = c->sa1_operand, rest = ((left % divisor) + divisor) % divisor;
        c->sa1_result = (uint32_t)rest << 16 | (uint16_t)((left - rest) / divisor);
        c->sa1_factor = 0;
    }
    c->sa1_operand = 0;
}

static void sa1_write(hd_console *c, uint16_t reg, uint8_t value)
{
    switch (reg) {
    case 0x2250: c->sa1_math = value & 3; if (value & 2) c->sa1_result = 0; break;
    case 0x2251: c->sa1_factor = (uint16_t)((c->sa1_factor & 0xFF00) | value); break;
    case 0x2252: c->sa1_factor = (uint16_t)((c->sa1_factor & 0x00FF) | value << 8); break;
    case 0x2253: c->sa1_operand = (uint16_t)((c->sa1_operand & 0xFF00) | value); break;
    case 0x2254: c->sa1_operand = (uint16_t)((c->sa1_operand & 0x00FF) | value << 8); sa1_compute(c); break;
    default: break;                                /* protections et interruptions : fixées en $00:8040 */
    }
}

/* --- Bus */

static uint8_t bus_read(hd_console *c, int id, uint32_t address)
{
    uint32_t page = pages[id][address >> 8], at = (page & 0xFFFFFF) + (address & 0xFF);
    if (c->on_read)
        c->on_read(c, (hd_mem_kind)(page >> 24), at);
    switch ((hd_mem_kind)(page >> 24)) {
    case HD_MEM_ROM: return c->m.rom[at];
    case HD_MEM_WRAM: return c->m.wram[at];
    case HD_MEM_IRAM: return c->m.iram[at];
    case HD_MEM_BWRAM: return c->m.bwram[at];
    case HD_MEM_MMIO:
        if (id == CPU_MAIN)
            return main_read(c, (uint16_t)address);
        address &= 0xFFFF;
        if (address >= 0x2306 && address < 0x230B)
            return (uint8_t)(c->sa1_result >> 8 * (address - 0x2306));
        break;
    default: break;
    }
    fail(c, id, "lecture hors de toute mémoire");
    return 0;
}

static void bus_write(hd_console *c, int id, uint32_t address, uint8_t value)
{
    uint32_t page = pages[id][address >> 8], at = (page & 0xFFFFFF) + (address & 0xFF);
    if (c->on_write)
        c->on_write(c, (hd_mem_kind)(page >> 24), at);
    switch ((hd_mem_kind)(page >> 24)) {
    case HD_MEM_WRAM:
        c->m.wram[at] = value;
        c->high_wram |= at >= 0x2000;
        break;
    case HD_MEM_IRAM:
        c->m.iram[at] = value;
        if (id == CPU_MAIN && at == 0x20)
            c->sa1_request = value != 0;
        break;
    case HD_MEM_BWRAM: c->m.bwram[at] = value; break;
    case HD_MEM_BWRAM_BITMAP: hd_w8(&c->m, address, value); break;
    case HD_MEM_MMIO:
        if (id == CPU_SA1)
            sa1_write(c, (uint16_t)address, value);
        else
            main_write(c, (uint16_t)address, value);
        break;
    case HD_MEM_ROM:
        if (id == CPU_MAIN && address == 0x008000)
            break;                                 /* $02:EFD7 : un tour de trop en vidant la BW-RAM ; sans effet sur la console */
        /* fall through */
    default: fail(c, id, "écriture hors de toute mémoire"); break;
    }
}

static uint8_t main_bus_read(void *c, uint32_t a) { return bus_read(c, CPU_MAIN, a); }
static uint8_t sa1_bus_read(void *c, uint32_t a) { return bus_read(c, CPU_SA1, a); }
static void main_bus_write(void *c, uint32_t a, uint8_t v) { bus_write(c, CPU_MAIN, a, v); }
static void sa1_bus_write(void *c, uint32_t a, uint8_t v) { bus_write(c, CPU_SA1, a, v); }

/* --- Matériel vu par le code reconstruit */

static void hardware_write(hd_machine *m, uint16_t reg, uint8_t value) { main_write((hd_console *)m, reg, value); }

static uint8_t hardware_read(hd_machine *m, uint16_t reg) { return main_read((hd_console *)m, reg); }

static void hardware_sa1(hd_machine *m, uint8_t command)
{
    hd_w16(m, 0x3020, command);
    console_sa1((hd_console *)m);
}

static const hd_hardware HARDWARE = { hardware_write, hardware_read, hardware_sa1 };

/* --- Exécution */

uint32_t console_rom_offset(const hd_console *c, int id)
{
    const hd_regs *r = &c->cpu[id];
    return (pages[id][r->pb << 8 | r->pc >> 8] & 0xFFFFFF) + (r->pc & 0xFF);
}

void console_init(hd_console *c, const uint8_t *rom, uint32_t rom_size, hd_video *video)
{
    build_pages(rom_size);
    memset(c, 0, sizeof *c);
    c->m.rom = rom;
    c->m.rom_size = rom_size;
    c->m.hardware = &HARDWARE;
    c->video = video;
    c->limit = UINT64_MAX;
}

static void start(hd_console *c, uint32_t main_pc, uint16_t stack)
{
    hd_regs main = { .s = stack, .pc = (uint16_t)main_pc, .pb = (uint8_t)(main_pc >> 16), .p = F_M | F_I };
    hd_regs sa1 = { .s = 0x07FE, .pc = 0x80BF, .p = F_M };
    c->cpu[CPU_MAIN] = main;
    c->cpu[CPU_SA1] = sa1;
    c->lowest[CPU_MAIN] = main.s;
    c->lowest[CPU_SA1] = sa1.s;
    hd_w16(&c->m, 0x3040, 0x94F3);                  /* ce que fait $00:8073 */
}

void console_reset(hd_console *c)
{
    start(c, 0x0091F3, 0x1FFF);
    c->apu_ready = true;
}

/* Départ du SA-1. Le mode émulation, où il se trouve d'abord, ne dure que trois instructions : SEI, CLC et XCE. */
static void sa1_begin(hd_console *c)
{
    hd_regs sa1 = { .s = 0x07FE, .pc = c->sa1_start, .p = F_M | F_I };
    c->cpu[CPU_SA1] = sa1;
    c->lowest[CPU_SA1] = 0x07FE;
    if (c->hook)
        c->hook(c, CPU_SA1, 0);
    console_sa1(c);
}

enum { MAIN_STACK = 0x1FFE, MODE_SETUPS = 0x009315 };

uint32_t console_main_loop(int mode)
{
    switch (mode) {
    case 0: return 0x00CC54;
    case 1: return 0x0E8215;
    case 4: return 0x02818E;
    case 5: return 0x028EC0;
    case 6: return 0x02A0BF;
    case 7: return 0x02C01A;
    case 8: return 0x02C2C2;
    case 9: return 0x02A61C;
    case 10: return 0x02DA1F;
    case 11: return 0x02E7FE;
    case 12: return 0x02F089;
    case 13: return 0x02F2EC;
    case 14: return 0x02F908;
    default: return 0;
    }
}

bool console_idle(const hd_console *c)
{
    const hd_regs *r = &c->cpu[CPU_MAIN];
    return r->s == MAIN_STACK && ((uint32_t)r->pb << 16 | r->pc) == console_main_loop(c->m.wram[0x36]);
}

void console_enter_mode(hd_console *c)
{
    int mode = c->m.wram[0x32] & 0x7F;
    c->nmi_enabled = !(c->m.wram[0x32] & 0x80);
    start(c, c->nmi_enabled ? console_main_loop(mode) : hd_r24(&c->m, MODE_SETUPS + (uint32_t)mode * 3), MAIN_STACK);
}

bool console_prepare(hd_console *c)
{
    if (!console_idle(c) && c->hook)
        c->hook(c, CPU_MAIN, 0);
    while (!console_idle(c)) {
        if (!console_step(c, CPU_MAIN))
            return false;
    }
    return true;
}

bool console_step(hd_console *c, int id)
{
    static const hd_cpu_bus BUSES[2] = { { 0, main_bus_read, main_bus_write }, { 0, sa1_bus_read, sa1_bus_write } };
    hd_cpu_bus bus = BUSES[id];
    hd_regs *r = &c->cpu[id];
    bus.context = c;
    if (c->executed[id]) {
        uint32_t at = console_rom_offset(c, id);
        c->executed[id][at >> 3] |= (uint8_t)(1 << (at & 7));
    }
    int op = hd_cpu_step(r, &bus);
    if (r->s < c->lowest[id])
        c->lowest[id] = r->s;
    if (op < 0)
        fail(c, id, "instruction non gérée");
    if (++c->steps > c->limit)
        fail(c, id, "trop d'instructions");
    if (c->error)
        return false;
    if (c->sa1_request && !console_sa1(c))
        return false;
    if (c->hook) {
        switch (op) {
        case 0x20: case 0x22: case 0xFC: case 0x4C: case 0x5C: case 0x6C: case 0x7C: case 0xDC: case 0x82:
            c->hook(c, id, 0);
            break;
        case 0x60: case 0x6B: case 0x40:
            c->hook(c, id, op);
            break;
        default: break;
        }
    }
    return !c->error;
}

bool console_sa1(hd_console *c)
{
    c->sa1_request = false;
    do {                                           /* jusqu'à l'attente de la commande suivante */
        if (!console_step(c, CPU_SA1))
            return false;
    } while (c->cpu[CPU_SA1].pc != 0x80BF || c->cpu[CPU_SA1].pb || hd_r16(&c->m, 0x30A0) != 0x80BF);
    return true;
}

bool console_nmi(hd_console *c)
{
    hd_regs *r = &c->cpu[CPU_MAIN];
    const uint8_t frame[4] = { r->pb, (uint8_t)(r->pc >> 8), (uint8_t)r->pc, r->p };
    for (int i = 0; i < 4; i++)
        bus_write(c, CPU_MAIN, r->s--, frame[i]);
    r->p |= F_I;
    r->pb = 0;
    r->pc = 0xFF01;
    while (console_step(c, CPU_MAIN)) {
        if (console_idle(c))
            return true;
    }
    return false;
}
