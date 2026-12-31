#include "cpu65816.h"

#include <stdbool.h>

typedef struct {
    hd_regs *r;
    const hd_cpu_bus *bus;
} cpu;

static uint8_t rd8(cpu *c, uint32_t a) { return c->bus->read(c->bus->context, a & 0xFFFFFF); }
static void wr8(cpu *c, uint32_t a, uint8_t v) { c->bus->write(c->bus->context, a & 0xFFFFFF, v); }

/* Une donnée de 16 bits lue en page directe ou sur la pile reste dans la banque 0. */
static uint32_t next(uint32_t a, bool bank0) { return bank0 ? ((a + 1) & 0xFFFF) : a + 1; }

static uint8_t fetch8(cpu *c)
{
    uint8_t v = rd8(c, (uint32_t)c->r->pb << 16 | c->r->pc);
    c->r->pc++;
    return v;
}
static uint16_t fetch16(cpu *c)
{
    uint8_t low = fetch8(c);
    return (uint16_t)(low | fetch8(c) << 8);
}
static uint32_t fetch24(cpu *c)
{
    uint16_t low = fetch16(c);
    return low | (uint32_t)fetch8(c) << 16;
}

static void push8(cpu *c, uint8_t v) { wr8(c, c->r->s, v); c->r->s--; }
static void push16(cpu *c, uint16_t v) { push8(c, (uint8_t)(v >> 8)); push8(c, (uint8_t)v); }
static uint8_t pull8(cpu *c) { c->r->s++; return rd8(c, c->r->s); }
static uint16_t pull16(cpu *c)
{
    uint8_t low = pull8(c);
    return (uint16_t)(low | pull8(c) << 8);
}

static void flag(cpu *c, int f, bool on) { c->r->p = (uint8_t)(on ? c->r->p | f : c->r->p & ~f); }
static void set_nz(cpu *c, uint16_t v, bool byte)
{
    flag(c, F_Z, byte ? !(v & 0xFF) : !v);
    flag(c, F_N, v >> (byte ? 7 : 15) & 1);
}
static void set_p(cpu *c, uint8_t p)
{
    c->r->p = p;
    if (p & F_X) {
        c->r->x &= 0xFF;
        c->r->y &= 0xFF;
    }
}

/* Modes d'adressage. `bank0` signale une donnée qui ne sort pas de la banque 0. */
typedef enum { M_IMM, M_DP, M_DPX, M_DPY, M_ABS, M_ABSX, M_ABSY, M_LONG, M_LONGX, M_IND, M_INDX, M_INDY, M_INDL, M_INDLY,
               M_SR, M_SRY } mode;

static uint32_t direct(cpu *c, uint16_t index) { return (uint16_t)(c->r->d + fetch8(c) + index); }
static uint16_t direct_word(cpu *c, uint32_t at) { return (uint16_t)(rd8(c, at) | rd8(c, (at + 1) & 0xFFFF) << 8); }

static uint32_t effective(cpu *c, mode m, bool *bank0)
{
    hd_regs *r = c->r;
    uint32_t db = (uint32_t)r->db << 16, at;
    *bank0 = false;
    switch (m) {
    case M_DP: *bank0 = true; return direct(c, 0);
    case M_DPX: *bank0 = true; return direct(c, r->x);
    case M_DPY: *bank0 = true; return direct(c, r->y);
    case M_ABS: return db | fetch16(c);
    case M_ABSX: return db + fetch16(c) + r->x;
    case M_ABSY: return db + fetch16(c) + r->y;
    case M_LONG: return fetch24(c);
    case M_LONGX: return fetch24(c) + r->x;
    case M_IND: return db | direct_word(c, direct(c, 0));
    case M_INDX: return db | direct_word(c, direct(c, r->x));
    case M_INDY: return db + direct_word(c, direct(c, 0)) + r->y;
    case M_INDL: case M_INDLY:
        at = direct(c, 0);
        at = direct_word(c, at) | (uint32_t)rd8(c, (at + 2) & 0xFFFF) << 16;
        return m == M_INDLY ? at + r->y : at;
    case M_SR: *bank0 = true; return (uint16_t)(r->s + fetch8(c));
    case M_SRY: return db + direct_word(c, (uint16_t)(r->s + fetch8(c))) + r->y;
    default: return 0;
    }
}

static uint16_t load(cpu *c, mode m, bool byte)
{
    bool bank0;
    if (m == M_IMM)
        return byte ? fetch8(c) : fetch16(c);
    uint32_t a = effective(c, m, &bank0);
    uint8_t low = rd8(c, a);
    return byte ? low : (uint16_t)(low | rd8(c, next(a, bank0)) << 8);
}

static void store(cpu *c, mode m, bool byte, uint16_t v)
{
    bool bank0;
    uint32_t a = effective(c, m, &bank0);
    wr8(c, a, (uint8_t)v);
    if (!byte)
        wr8(c, next(a, bank0), (uint8_t)(v >> 8));
}

static void set_a(cpu *c, uint16_t v, bool byte)
{
    c->r->a = byte ? (uint16_t)((c->r->a & 0xFF00) | (v & 0xFF)) : v;
    set_nz(c, v, byte);
}
static void set_index(cpu *c, uint16_t *reg, uint16_t v)
{
    bool byte = c->r->p & F_X;
    *reg = byte ? v & 0xFF : v;
    set_nz(c, v, byte);
}

static void compare(cpu *c, uint16_t left, uint16_t right, bool byte)
{
    if (byte) {
        left &= 0xFF;
        right &= 0xFF;
    }
    flag(c, F_C, left >= right);
    set_nz(c, (uint16_t)(left - right), byte);
}

static void add(cpu *c, uint16_t v, bool byte)
{
    uint32_t mask = byte ? 0xFF : 0xFFFF, sign = byte ? 0x80 : 0x8000, a = c->r->a & mask;
    uint32_t sum = a + (v & mask) + (c->r->p & F_C);
    flag(c, F_V, ~(a ^ v) & (a ^ sum) & sign);
    flag(c, F_C, sum > mask);
    set_a(c, (uint16_t)(sum & mask), byte);
}

/* Les huit opérations du groupe principal : bits 7 à 5 du code. */
static void group_one(cpu *c, int operation, mode m)
{
    bool byte = c->r->p & F_M;
    if (operation == 4) {
        store(c, m, byte, c->r->a);
        return;
    }
    uint16_t v = load(c, m, byte);
    switch (operation) {
    case 0: set_a(c, c->r->a | v, byte); break;
    case 1: set_a(c, c->r->a & v, byte); break;
    case 2: set_a(c, c->r->a ^ v, byte); break;
    case 3: add(c, v, byte); break;
    case 5: set_a(c, v, byte); break;
    case 6: compare(c, c->r->a, v, byte); break;
    default: add(c, (uint16_t)~v, byte); break;
    }
}

typedef enum { R_ASL, R_ROL, R_LSR, R_ROR, R_DEC, R_INC, R_TSB, R_TRB } rmw;

static uint16_t modify(cpu *c, rmw op, uint16_t v, bool byte)
{
    uint16_t sign = byte ? 0x80 : 0x8000, a = byte ? c->r->a & 0xFF : c->r->a;
    bool carry = c->r->p & F_C;
    switch (op) {
    case R_ASL: flag(c, F_C, v & sign); v = (uint16_t)(v << 1); break;
    case R_ROL: flag(c, F_C, v & sign); v = (uint16_t)(v << 1 | carry); break;
    case R_LSR: flag(c, F_C, v & 1); v >>= 1; break;
    case R_ROR: flag(c, F_C, v & 1); v = (uint16_t)(v >> 1 | (carry ? sign : 0)); break;
    case R_DEC: v--; break;
    case R_INC: v++; break;
    case R_TSB: flag(c, F_Z, !(v & a)); return v | a;
    case R_TRB: flag(c, F_Z, !(v & a)); return (uint16_t)(v & ~a);
    }
    set_nz(c, v, byte);
    return v;
}

static void modify_memory(cpu *c, rmw op, mode m)
{
    bool byte = c->r->p & F_M, bank0;
    uint32_t a = effective(c, m, &bank0);
    uint16_t v = rd8(c, a);
    if (!byte)
        v = (uint16_t)(v | rd8(c, next(a, bank0)) << 8);
    v = modify(c, op, v, byte);
    if (!byte)
        wr8(c, next(a, bank0), (uint8_t)(v >> 8));
    wr8(c, a, (uint8_t)v);
}

static void modify_a(cpu *c, rmw op)
{
    bool byte = c->r->p & F_M;
    uint16_t v = modify(c, op, byte ? c->r->a & 0xFF : c->r->a, byte);
    c->r->a = byte ? (uint16_t)((c->r->a & 0xFF00) | (v & 0xFF)) : v;
}

static void bit(cpu *c, mode m)
{
    bool byte = c->r->p & F_M;
    uint16_t v = load(c, m, byte);
    flag(c, F_Z, !(v & c->r->a & (byte ? 0xFF : 0xFFFF)));
    if (m != M_IMM) {
        flag(c, F_N, v >> (byte ? 7 : 15) & 1);
        flag(c, F_V, v >> (byte ? 6 : 14) & 1);
    }
}

static void branch(cpu *c, bool taken)
{
    int8_t offset = (int8_t)fetch8(c);
    if (taken)
        c->r->pc = (uint16_t)(c->r->pc + offset);
}

static void block_move(cpu *c, int step)
{
    hd_regs *r = c->r;
    uint8_t to = fetch8(c), from = fetch8(c);
    uint16_t mask = r->p & F_X ? 0xFF : 0xFFFF;
    r->db = to;
    do {
        wr8(c, (uint32_t)to << 16 | r->y, rd8(c, (uint32_t)from << 16 | r->x));
        r->x = (uint16_t)(r->x + step) & mask;
        r->y = (uint16_t)(r->y + step) & mask;
    } while (r->a-- != 0);
}

static void push_width(cpu *c, uint16_t v, bool byte)
{
    if (byte)
        push8(c, (uint8_t)v);
    else
        push16(c, v);
}
static uint16_t pull_width(cpu *c, bool byte) { return byte ? pull8(c) : pull16(c); }

int hd_cpu_step(hd_regs *r, const hd_cpu_bus *bus)
{
    cpu context = { r, bus }, *c = &context;
    int op = fetch8(c);
    bool mb = r->p & F_M, xb = r->p & F_X;
    static const int8_t MODES[32] = { /* mode du groupe principal selon les 5 bits bas */
        -1, M_INDX, -1, M_SR, -1, M_DP, -1, M_INDL, -1, M_IMM, -1, -1, -1, M_ABS, -1, M_LONG,
        -1, M_INDY, M_IND, M_SRY, -1, M_DPX, -1, M_INDLY, -1, M_ABSY, -1, -1, -1, M_ABSX, -1, M_LONGX };
    if (MODES[op & 31] >= 0 && op != 0x89) {
        group_one(c, op >> 5, (mode)MODES[op & 31]);
        return op;
    }
    uint32_t target;
    uint16_t v;
    switch (op) {
    /* Sauts */
    case 0x10: branch(c, !(r->p & F_N)); break;
    case 0x30: branch(c, r->p & F_N); break;
    case 0x50: branch(c, !(r->p & F_V)); break;
    case 0x70: branch(c, r->p & F_V); break;
    case 0x80: branch(c, true); break;
    case 0x90: branch(c, !(r->p & F_C)); break;
    case 0xB0: branch(c, r->p & F_C); break;
    case 0xD0: branch(c, !(r->p & F_Z)); break;
    case 0xF0: branch(c, r->p & F_Z); break;
    case 0x82: v = fetch16(c); r->pc = (uint16_t)(r->pc + v); break;
    case 0x4C: r->pc = fetch16(c); break;
    case 0x5C: target = fetch24(c); r->pc = (uint16_t)target; r->pb = (uint8_t)(target >> 16); break;
    case 0x6C: r->pc = direct_word(c, fetch16(c)); break;
    case 0x7C: case 0xFC:
        v = (uint16_t)(fetch16(c) + r->x);
        if (op == 0xFC)
            push16(c, (uint16_t)(r->pc - 1));
        target = (uint32_t)r->pb << 16;
        r->pc = (uint16_t)(rd8(c, target | v) | rd8(c, target | (uint16_t)(v + 1)) << 8);
        break;
    case 0xDC: v = fetch16(c); r->pc = direct_word(c, v); r->pb = rd8(c, (uint16_t)(v + 2)); break;
    case 0x20: v = fetch16(c); push16(c, (uint16_t)(r->pc - 1)); r->pc = v; break;
    case 0x22:
        target = fetch24(c);
        push8(c, r->pb);
        push16(c, (uint16_t)(r->pc - 1));
        r->pc = (uint16_t)target;
        r->pb = (uint8_t)(target >> 16);
        break;
    case 0x60: r->pc = (uint16_t)(pull16(c) + 1); break;
    case 0x6B: r->pc = (uint16_t)(pull16(c) + 1); r->pb = pull8(c); break;
    case 0x40: set_p(c, pull8(c)); r->pc = pull16(c); r->pb = pull8(c); break;

    /* Indicateurs */
    case 0x18: flag(c, F_C, false); break;
    case 0x38: flag(c, F_C, true); break;
    case 0xFB: return r->p & F_C ? -1 : op;                /* XCE : seul le mode natif est connu ici */
    case 0x58: flag(c, F_I, false); break;
    case 0x78: flag(c, F_I, true); break;
    case 0xB8: flag(c, F_V, false); break;
    case 0xD8: flag(c, F_D, false); break;
    case 0xC2: set_p(c, (uint8_t)(r->p & ~fetch8(c))); break;
    case 0xE2: set_p(c, r->p | fetch8(c)); break;

    /* Transferts */
    case 0xAA: set_index(c, &r->x, r->a); break;
    case 0xA8: set_index(c, &r->y, r->a); break;
    case 0x8A: set_a(c, r->x, mb); break;
    case 0x98: set_a(c, r->y, mb); break;
    case 0x9B: set_index(c, &r->y, r->x); break;
    case 0xBB: set_index(c, &r->x, r->y); break;
    case 0x9A: r->s = r->x; break;
    case 0xBA: set_index(c, &r->x, r->s); break;
    case 0x1B: r->s = r->a; break;
    case 0x3B: r->a = r->s; set_nz(c, r->a, false); break;
    case 0x5B: r->d = r->a; set_nz(c, r->a, false); break;
    case 0x7B: r->a = r->d; set_nz(c, r->a, false); break;
    case 0xEB: r->a = (uint16_t)(r->a >> 8 | r->a << 8); set_nz(c, r->a, true); break;

    /* Pile */
    case 0x48: push_width(c, r->a, mb); break;
    case 0xDA: push_width(c, r->x, xb); break;
    case 0x5A: push_width(c, r->y, xb); break;
    case 0x68: set_a(c, pull_width(c, mb), mb); break;
    case 0xFA: set_index(c, &r->x, pull_width(c, xb)); break;
    case 0x7A: set_index(c, &r->y, pull_width(c, xb)); break;
    case 0x08: push8(c, r->p); break;
    case 0x28: set_p(c, pull8(c)); break;
    case 0x8B: push8(c, r->db); break;
    case 0x4B: push8(c, r->pb); break;
    case 0xAB: r->db = pull8(c); set_nz(c, r->db, true); break;
    case 0x0B: push16(c, r->d); break;
    case 0x2B: r->d = pull16(c); set_nz(c, r->d, false); break;
    case 0xF4: push16(c, fetch16(c)); break;
    case 0xD4: push16(c, direct_word(c, direct(c, 0))); break;
    case 0x62: v = fetch16(c); push16(c, (uint16_t)(r->pc + v)); break;

    /* Registres d'index */
    case 0xE8: set_index(c, &r->x, (uint16_t)(r->x + 1)); break;
    case 0xC8: set_index(c, &r->y, (uint16_t)(r->y + 1)); break;
    case 0xCA: set_index(c, &r->x, (uint16_t)(r->x - 1)); break;
    case 0x88: set_index(c, &r->y, (uint16_t)(r->y - 1)); break;
    case 0xA2: set_index(c, &r->x, load(c, M_IMM, xb)); break;
    case 0xA6: set_index(c, &r->x, load(c, M_DP, xb)); break;
    case 0xB6: set_index(c, &r->x, load(c, M_DPY, xb)); break;
    case 0xAE: set_index(c, &r->x, load(c, M_ABS, xb)); break;
    case 0xBE: set_index(c, &r->x, load(c, M_ABSY, xb)); break;
    case 0xA0: set_index(c, &r->y, load(c, M_IMM, xb)); break;
    case 0xA4: set_index(c, &r->y, load(c, M_DP, xb)); break;
    case 0xB4: set_index(c, &r->y, load(c, M_DPX, xb)); break;
    case 0xAC: set_index(c, &r->y, load(c, M_ABS, xb)); break;
    case 0xBC: set_index(c, &r->y, load(c, M_ABSX, xb)); break;
    case 0x86: store(c, M_DP, xb, r->x); break;
    case 0x96: store(c, M_DPY, xb, r->x); break;
    case 0x8E: store(c, M_ABS, xb, r->x); break;
    case 0x84: store(c, M_DP, xb, r->y); break;
    case 0x94: store(c, M_DPX, xb, r->y); break;
    case 0x8C: store(c, M_ABS, xb, r->y); break;
    case 0xE0: compare(c, r->x, load(c, M_IMM, xb), xb); break;
    case 0xE4: compare(c, r->x, load(c, M_DP, xb), xb); break;
    case 0xEC: compare(c, r->x, load(c, M_ABS, xb), xb); break;
    case 0xC0: compare(c, r->y, load(c, M_IMM, xb), xb); break;
    case 0xC4: compare(c, r->y, load(c, M_DP, xb), xb); break;
    case 0xCC: compare(c, r->y, load(c, M_ABS, xb), xb); break;

    /* Mise à zéro, bits */
    case 0x64: store(c, M_DP, mb, 0); break;
    case 0x74: store(c, M_DPX, mb, 0); break;
    case 0x9C: store(c, M_ABS, mb, 0); break;
    case 0x9E: store(c, M_ABSX, mb, 0); break;
    case 0x89: bit(c, M_IMM); break;
    case 0x24: bit(c, M_DP); break;
    case 0x34: bit(c, M_DPX); break;
    case 0x2C: bit(c, M_ABS); break;
    case 0x3C: bit(c, M_ABSX); break;
    case 0x04: modify_memory(c, R_TSB, M_DP); break;
    case 0x0C: modify_memory(c, R_TSB, M_ABS); break;
    case 0x14: modify_memory(c, R_TRB, M_DP); break;
    case 0x1C: modify_memory(c, R_TRB, M_ABS); break;

    /* Décalages, incréments */
    case 0x0A: modify_a(c, R_ASL); break;
    case 0x2A: modify_a(c, R_ROL); break;
    case 0x4A: modify_a(c, R_LSR); break;
    case 0x6A: modify_a(c, R_ROR); break;
    case 0x1A: modify_a(c, R_INC); break;
    case 0x3A: modify_a(c, R_DEC); break;
    case 0x06: case 0x26: case 0x46: case 0x66: case 0xC6: case 0xE6:
    case 0x16: case 0x36: case 0x56: case 0x76: case 0xD6: case 0xF6:
    case 0x0E: case 0x2E: case 0x4E: case 0x6E: case 0xCE: case 0xEE:
    case 0x1E: case 0x3E: case 0x5E: case 0x7E: case 0xDE: case 0xFE: {
        static const rmw OPS[8] = { R_ASL, R_ROL, R_LSR, R_ROR, R_ASL, R_ASL, R_DEC, R_INC };
        static const mode PLACES[4] = { M_DP, M_ABS, M_DPX, M_ABSX };
        modify_memory(c, OPS[op >> 5], PLACES[op >> 3 & 3]);
        break;
    }

    case 0x54: block_move(c, 1); break;
    case 0x44: block_move(c, -1); break;
    case 0xEA: break;
    default: return -1; /* BRK, COP, WAI, STP, WDM, SED : absents du code suivi */
    }
    return r->p & F_D ? -1 : op;
}
