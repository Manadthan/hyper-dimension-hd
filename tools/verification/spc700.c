#include "spc700.h"

/* La retenue intermédiaire (H) et les deux instructions décimales qui la lisent manquent : le pilote ne s'en sert pas. */

/* Durée de chaque instruction ; un saut pris en ajoute deux. */
static const uint8_t CYCLES[256] = {
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 4, 6, 8,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 6, 5, 2, 2, 4, 6,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 4, 5, 2,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 6, 5, 2, 2, 3, 8,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 4, 6, 6,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 4, 5, 2, 2, 4, 3,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 4, 5, 5,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 3, 6,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 6, 5, 4, 5, 2, 4, 5,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 12, 5,
    3, 8, 4, 5, 3, 4, 3, 6, 2, 6, 4, 4, 5, 2, 4, 4,
    2, 8, 4, 5, 4, 5, 5, 6, 5, 5, 5, 5, 2, 2, 3, 4,
    3, 8, 4, 5, 4, 5, 4, 7, 2, 5, 6, 4, 5, 2, 4, 9,
    2, 8, 4, 5, 5, 6, 6, 7, 4, 5, 5, 5, 2, 2, 6, 3,
    2, 8, 4, 5, 3, 4, 3, 6, 2, 4, 5, 3, 4, 3, 4, 3,
    2, 8, 4, 5, 4, 5, 5, 6, 3, 4, 5, 4, 2, 2, 4, 3
};

static uint8_t read_from(spc700 *c, uint16_t at, spc_address kind)
{
    if (c->on_access)
        c->on_access(c, at, false, kind);
    return at >= 0xF0 && at < 0x100 ? c->apu->hardware->read(c->apu, (uint8_t)at) : c->apu->ram[at];
}

static void write_to(spc700 *c, uint16_t at, uint8_t value, spc_address kind)
{
    if (c->on_access)
        c->on_access(c, at, true, kind);
    if (at >= 0xF0 && at < 0x100)
        c->apu->hardware->write(c->apu, (uint8_t)at, value);
    else
        c->apu->ram[at] = value;
}

static uint8_t fetch(spc700 *c) { return c->apu->ram[c->pc++]; }

static uint16_t fetch16(spc700 *c)
{
    uint8_t low = fetch(c);
    return (uint16_t)(low | fetch(c) << 8);
}

static uint16_t page(const spc700 *c, int low) { return (uint16_t)((c->p & SPC_P ? 0x100 : 0) | (low & 0xFF)); }

static uint16_t pointer(spc700 *c, int low)
{
    uint8_t first = read_from(c, page(c, low), SPC_FIXED);
    return (uint16_t)(first | read_from(c, page(c, low + 1), SPC_FIXED) << 8);
}

void spc_push(spc700 *c, uint8_t value) { c->apu->ram[0x100 | c->sp--] = value; }
static uint8_t pull(spc700 *c) { return c->apu->ram[0x100 | ++c->sp]; }

static void flag(spc700 *c, int which, bool on) { c->p = (uint8_t)(on ? c->p | which : c->p & ~which); }

static uint8_t signs(spc700 *c, int value)
{
    flag(c, SPC_N, value & 0x80);
    flag(c, SPC_Z, !(value & 0xFF));
    return (uint8_t)value;
}

static void signs16(spc700 *c, int value)
{
    flag(c, SPC_N, value & 0x8000);
    flag(c, SPC_Z, !(value & 0xFFFF));
}

static uint8_t add(spc700 *c, uint8_t left, uint8_t right)
{
    int sum = left + right + (c->p & SPC_C);
    flag(c, SPC_C, sum > 0xFF);
    flag(c, SPC_V, ~(left ^ right) & (left ^ sum) & 0x80);
    return signs(c, sum);
}

static void compare(spc700 *c, uint8_t left, uint8_t right)
{
    flag(c, SPC_C, left >= right);
    signs(c, left - right);
}

/* OR, AND, EOR, CMP, ADC, SBC, dans l'ordre des opcodes ; rend la valeur à ranger. */
static uint8_t combine(spc700 *c, int operation, uint8_t left, uint8_t right)
{
    switch (operation) {
    case 0: return signs(c, left | right);
    case 1: return signs(c, left & right);
    case 2: return signs(c, left ^ right);
    case 3: compare(c, left, right); return left;
    case 4: return add(c, left, right);
    default: return add(c, left, (uint8_t)~right);
    }
}

/* ASL, ROL, LSR, ROR. */
static uint8_t shift(spc700 *c, int operation, uint8_t value)
{
    int in = operation & 1 ? c->p & SPC_C : 0;
    bool right = operation & 2;
    flag(c, SPC_C, value & (right ? 1 : 0x80));
    return signs(c, right ? value >> 1 | in << 7 : value << 1 | in);
}

static void jump_if(spc700 *c, bool taken)
{
    int8_t distance = (int8_t)fetch(c);
    if (taken) {
        c->pc = (uint16_t)(c->pc + distance);
        c->cycles += 2;
    }
}

/* Adresse d'un opérande des colonnes 4 à 7 : d, a, (x), (d+x), ou sur les rangées impaires d+x, a+x, a+y, (d)+y. */
static uint16_t operand(spc700 *c, int op, spc_address *kind)
{
    bool odd = op & 0x10;
    *kind = (op & 3) == 3 ? SPC_POINTED : odd || (op & 3) == 2 ? SPC_INDEXED : SPC_FIXED;
    switch (op & 3) {
    case 0: return page(c, fetch(c) + (odd ? c->x : 0));
    case 1: return (uint16_t)(fetch16(c) + (odd ? c->x : 0));
    case 2: return odd ? (uint16_t)(fetch16(c) + c->y) : page(c, c->x);
    default: return odd ? (uint16_t)(pointer(c, fetch(c)) + c->y) : pointer(c, fetch(c) + c->x);
    }
}

static void multiply(spc700 *c)
{
    int product = c->y * c->a;
    c->a = (uint8_t)product;
    c->y = signs(c, product >> 8);
}

static void divide(spc700 *c)
{
    int value = c->y << 8 | c->a, by = c->x;
    flag(c, SPC_V, c->y >= c->x);
    if (c->y < by * 2) {
        c->a = (uint8_t)(value / by);
        c->y = (uint8_t)(value % by);
    } else {                                       /* quotient de plus de 9 bits */
        c->a = (uint8_t)(255 - (value - by * 512) / (256 - by));
        c->y = (uint8_t)(by + (value - by * 512) % (256 - by));
    }
    signs(c, c->a);
}

/* Colonne A : mots de la page directe, et bits isolés, que le pilote n'emploie pas. */
static bool words(spc700 *c, int op)
{
    if (op == 0xFA) {
        uint8_t from = fetch(c), to = fetch(c);
        write_to(c, page(c, to), read_from(c, page(c, from), SPC_FIXED), SPC_FIXED);
        return true;
    }
    if (!(op & 0x10))
        return false;
    uint8_t low = fetch(c);
    int ya = c->y << 8 | c->a, value = op == 0xDA ? 0 : pointer(c, low), result;
    switch (op) {
    case 0x1A:
    case 0x3A: result = value + (op == 0x3A ? 1 : -1); break;
    case 0x5A: flag(c, SPC_C, ya >= value); signs16(c, ya - value); return true;
    case 0x7A:
    case 0x9A:
        result = op == 0x7A ? ya + value : ya - value;
        flag(c, SPC_C, op == 0x7A ? result > 0xFFFF : result >= 0);
        flag(c, SPC_V, (op == 0x7A ? ~(ya ^ value) : ya ^ value) & (ya ^ result) & 0x8000);
        c->a = (uint8_t)result;
        c->y = (uint8_t)(result >> 8);
        signs16(c, result);
        return true;
    case 0xBA: c->a = (uint8_t)value; c->y = (uint8_t)(value >> 8); signs16(c, value); return true;
    default: result = ya; break;
    }
    write_to(c, page(c, low), (uint8_t)result, SPC_FIXED);
    write_to(c, page(c, low + 1), (uint8_t)(result >> 8), SPC_FIXED);
    if (op != 0xDA)
        signs16(c, result);
    return true;
}

/* Colonnes B et C : décalages, DEC, INC et transferts de Y. */
static void step_memory(spc700 *c, int op)
{
    bool wide = (op & 15) == 0x0C, odd = op & 0x10;
    if (wide && odd) {
        switch (op >> 5) {
        case 4: c->a = signs(c, c->a - 1); return;
        case 5: c->a = signs(c, c->a + 1); return;
        case 6: c->y = signs(c, c->y - 1); return;
        case 7: c->y = signs(c, c->y + 1); return;
        default: c->a = shift(c, op >> 5, c->a); return;
        }
    }
    spc_address kind = odd ? SPC_INDEXED : SPC_FIXED;
    uint16_t at = wide ? fetch16(c) : page(c, fetch(c) + (odd ? c->x : 0));
    if (op >> 5 == 6) {
        write_to(c, at, c->y, kind);
        return;
    }
    uint8_t value = read_from(c, at, kind);
    switch (op >> 5) {
    case 4: write_to(c, at, signs(c, value - 1), kind); break;
    case 5: write_to(c, at, signs(c, value + 1), kind); break;
    case 7: c->y = signs(c, value); break;
    default: write_to(c, at, shift(c, op >> 5, value), kind); break;
    }
}

static bool transfer(spc700 *c, int op)
{
    switch (op) {
    case 0x0D: spc_push(c, c->p); break;
    case 0x2D: spc_push(c, c->a); break;
    case 0x4D: spc_push(c, c->x); break;
    case 0x6D: spc_push(c, c->y); break;
    case 0x8E: c->p = pull(c); break;
    case 0xAE: c->a = pull(c); break;
    case 0xCE: c->x = pull(c); break;
    case 0xEE: c->y = pull(c); break;
    case 0x1D: c->x = signs(c, c->x - 1); break;
    case 0x3D: c->x = signs(c, c->x + 1); break;
    case 0x5D: c->x = signs(c, c->a); break;
    case 0x7D: c->a = signs(c, c->x); break;
    case 0x9D: c->x = signs(c, c->sp); break;
    case 0xBD: c->sp = c->x; break;
    case 0xDD: c->a = signs(c, c->y); break;
    case 0xFD: c->y = signs(c, c->a); break;
    case 0x8D: c->y = signs(c, fetch(c)); break;
    case 0xCD: c->x = signs(c, fetch(c)); break;
    case 0xAD: compare(c, c->y, fetch(c)); break;
    case 0xC8: compare(c, c->x, fetch(c)); break;
    case 0x1E: compare(c, c->x, read_from(c, fetch16(c), SPC_FIXED)); break;
    case 0x3E: compare(c, c->x, read_from(c, page(c, fetch(c)), SPC_FIXED)); break;
    case 0x5E: compare(c, c->y, read_from(c, fetch16(c), SPC_FIXED)); break;
    case 0x7E: compare(c, c->y, read_from(c, page(c, fetch(c)), SPC_FIXED)); break;
    case 0xC9: write_to(c, fetch16(c), c->x, SPC_FIXED); break;
    case 0xE9: c->x = signs(c, read_from(c, fetch16(c), SPC_FIXED)); break;
    case 0xD8: write_to(c, page(c, fetch(c)), c->x, SPC_FIXED); break;
    case 0xF8: c->x = signs(c, read_from(c, page(c, fetch(c)), SPC_FIXED)); break;
    case 0xE8: c->a = signs(c, fetch(c)); break;
    case 0x9E: divide(c); break;
    case 0xCF: multiply(c); break;
    case 0x9F: c->a = signs(c, c->a >> 4 | c->a << 4); break;
    case 0xED: c->p ^= SPC_C; break;
    case 0x00: break;
    case 0x20: flag(c, SPC_P, false); break;
    case 0x40: flag(c, SPC_P, true); break;
    case 0x60: flag(c, SPC_C, false); break;
    case 0x80: flag(c, SPC_C, true); break;
    default: return false;
    }
    return true;
}

static bool jump(spc700 *c, int op)
{
    static const uint8_t TESTED[] = { SPC_N, SPC_V, SPC_C, SPC_Z };
    uint16_t to;
    uint8_t low, value;
    if ((op & 0x1F) == 0x10) {                     /* BPL, BMI, BVC, BVS, BCC, BCS, BNE, BEQ */
        jump_if(c, !(c->p & TESTED[op >> 6]) == !(op & 0x20));
        return true;
    }
    if ((op & 15) == 3) {                          /* BBS, BBC */
        value = read_from(c, page(c, fetch(c)), SPC_FIXED);
        jump_if(c, !(value >> (op >> 5) & 1) == !!(op & 0x10));
        return true;
    }
    switch (op) {
    case 0x2F: jump_if(c, true); break;
    case 0x5F: c->pc = fetch16(c); break;
    case 0x1F: to = (uint16_t)(fetch16(c) + c->x); c->pc = apu_r16(c->apu, to); break;
    case 0x3F:
        to = fetch16(c);
        spc_push(c, (uint8_t)(c->pc >> 8));
        spc_push(c, (uint8_t)c->pc);
        c->pc = to;
        break;
    case 0x6F: low = pull(c); c->pc = (uint16_t)(low | pull(c) << 8); break;
    case 0x2E: value = read_from(c, page(c, fetch(c)), SPC_FIXED); jump_if(c, c->a != value); break;
    case 0xDE: value = read_from(c, page(c, fetch(c) + c->x), SPC_INDEXED); jump_if(c, c->a != value); break;
    case 0xFE: jump_if(c, --c->y); break;
    case 0x6E:
        to = page(c, fetch(c));
        value = (uint8_t)(read_from(c, to, SPC_FIXED) - 1);
        write_to(c, to, value, SPC_FIXED);
        jump_if(c, value);
        break;
    default: return false;
    }
    return true;
}

bool spc_step(spc700 *c)
{
    if (c->executed)
        c->executed[c->pc] = 1;
    c->steps++;
    int op = fetch(c), column = op & 15, row = op >> 4;
    spc_address kind = SPC_FIXED;
    c->cycles += CYCLES[op];
    if (column >= 4 && column <= 7) {
        uint16_t at = operand(c, op, &kind);
        if (row >= 14)
            c->a = signs(c, read_from(c, at, kind));
        else if (row >= 12)
            write_to(c, at, c->a, kind);
        else
            c->a = combine(c, row >> 1, c->a, read_from(c, at, kind));
        return true;
    }
    if (column == 8 && row < 12) {
        uint8_t value = fetch(c);
        if (!(op & 0x10)) {
            c->a = combine(c, row >> 1, c->a, value);
            return true;
        }
        uint16_t at = page(c, fetch(c));
        value = combine(c, row >> 1, read_from(c, at, SPC_FIXED), value);
        if (row >> 1 != 3)
            write_to(c, at, value, SPC_FIXED);
        return true;
    }
    if (column == 9 && row < 12 && !(op & 0x10)) {
        uint8_t value = read_from(c, page(c, fetch(c)), SPC_FIXED);
        uint16_t at = page(c, fetch(c));
        value = combine(c, row >> 1, read_from(c, at, SPC_FIXED), value);
        if (row >> 1 != 3)
            write_to(c, at, value, SPC_FIXED);
        return true;
    }
    if (op == 0x8F) {
        uint8_t value = fetch(c);
        write_to(c, page(c, fetch(c)), value, SPC_FIXED);
        return true;
    }
    if (column == 2) {
        uint16_t at = page(c, fetch(c));
        uint8_t value = read_from(c, at, SPC_FIXED), bit = (uint8_t)(1 << (op >> 5));
        write_to(c, at, op & 0x10 ? value & (uint8_t)~bit : value | bit, SPC_FIXED);
        return true;
    }
    if (column == 10 ? words(c, op) : column == 11 || column == 12 ? (step_memory(c, op), true) : transfer(c, op) || jump(c, op))
        return true;
    c->error = "instruction non gérée";
    return false;
}
