/* Exécute le code original dans la console minimale et le compare au code reconstruit. Piloté par verification/decomp.py.
 *
 *   hd_check replay ROM ÉTAT TRAMES SORTIE       rejoue l'original et écrit les mémoires après chaque trame
 *   hd_check calls  ROM ÉTAT TRAMES EXÉCUTÉ N [NOMS]   compare chaque appel, puis N variantes au hasard par état retenu
 *   hd_check play   ROM ÉTAT N GRAINE TRAMES GENRE   joue N trames au plus, hasard tiré de GRAINE, et écrit TRAMES ; GENRE :
 *                                                boutons au hasard, « techniques » du personnage, ou « menus »
 *   hd_check swap   ROM ÉTAT TRAMES [NOMS]       remplace l'original par le code reconstruit, et compare chaque trame ;
 *                                                NOMS limite le remplacement (a,b) ou en exclut (-a,b), pour isoler un écart
 *   hd_check list                                écrit le registre : processeur, adresse, nom
 *
 * ÉTAT : WRAM, I-RAM et BW-RAM à la fin d'une image (début d'un vidage de hd_trace) ; fichier vide : mise sous tension.
 * TRAMES : par trame, trois mots de 16 bits : graine du hasard ($62), manette 1, manette 2.
 * EXÉCUTÉ : fichier écrit, deux tables (S-CPU, SA-1) d'un bit par octet de ROM, pour les instructions exécutées pendant les comparaisons.
 */
#include "console.h"
#include "game.h"
#include "objects.h"
#include "routines.h"

#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { LOW_WRAM = 0x2000, MAX_DEPTH = 24, KEPT = 24, FULL_COMPARE = 64 };

typedef struct {
    uint64_t calls, mismatches, variants, discarded, seen;
    char first[400];
    hd_console *kept[KEPT];      /* états d'entrée retenus pour les variantes */
    int kept_count;
} result;

typedef struct {
    int routine;
    uint16_t stack[2];           /* S des deux processeurs à l'entrée */
    uint16_t saved_lowest[2];
    bool saved_high;
    hd_console *entry;
} pending;

static result *results;
static pending stack[2][MAX_DEPTH];
static int depth[2];
static uint16_t *routine_at[2];  /* numéro + 1 de la routine à chaque place de la ROM */
static uint8_t *executed[2];
static size_t executed_size;
static const char *current = "";

static uint64_t random_state = 0x9E3779B97F4A7C15u;
static uint32_t next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return (uint32_t)(random_state >> 16);
}

static void *allocate(size_t count, size_t size)
{
    void *p = calloc(count, size);
    if (!p) {
        fprintf(stderr, "mémoire insuffisante\n");
        exit(2);
    }
    return p;
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f || fseek(f, 0, SEEK_END)) {
        fprintf(stderr, "lecture impossible : %s\n", path);
        exit(2);
    }
    *size = (size_t)ftell(f);
    rewind(f);
    uint8_t *data = allocate(*size + 1, 1);
    if (fread(data, 1, *size, f) != *size)
        exit(2);
    fclose(f);
    return data;
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

/* --- Comparaison */

static bool in_scratch(const hd_routine *r, uint32_t address)
{
    for (int i = 0; i < 6 && r->scratch[i].last; i++) {
        if (address >= r->scratch[i].first && address <= r->scratch[i].last)
            return true;
    }
    return false;
}

static int differences(const uint8_t *expected, const uint8_t *got, uint32_t base, uint32_t size, const hd_routine *r,
                       uint16_t stack_low, uint16_t stack_high, char *text, size_t room)
{
    int count = 0;
    if (!memcmp(expected, got, size))
        return 0;
    for (uint32_t i = 0; i < size; i++) {
        while (!(i & 63) && i + 64 <= size && !memcmp(expected + i, got + i, 64))
            i += 64;
        if (i >= size)
            break;
        uint32_t address = base + i;
        if (expected[i] == got[i] || (r && in_scratch(r, address)) || (address > stack_low && address <= stack_high))
            continue;
        size_t used = strlen(text);
        if (count++ < 8 && used + 20 < room)
            snprintf(text + used, room - used, " %04X:%02X/%02X", (unsigned)address, expected[i], got[i]);
    }
    return count;
}

/* Écarts entre les mémoires de l'original et celles du code reconstruit, hors pile et temporaires déclarés. */
static int compare_memories(const hd_console *o, const hd_console *c, const hd_routine *r, const uint16_t low[2],
                            const uint16_t high[2], bool all, char *text, size_t room)
{
    int n = differences(o->m.wram, c->m.wram, 0, LOW_WRAM, r, low[0], high[0], text, room);
    n += differences(o->m.iram, c->m.iram, 0x3000, HD_IRAM_SIZE, r, (uint16_t)(0x3000 + low[1]), (uint16_t)(0x3000 + high[1]),
                     text, room);
    n += differences(o->m.bwram, c->m.bwram, 0x6000, HD_BWRAM_SIZE, r, 0, 0, text, room);
    if (all)
        n += differences(o->m.wram + LOW_WRAM, c->m.wram + LOW_WRAM, 0x7E2000, HD_WRAM_SIZE - LOW_WRAM, NULL, 0, 0, text, room);
    return n;
}

/* Changement de mode, par le S-CPU seul : la pile est vidée, les routines en cours ne reviendront pas. */
static bool leaving(const hd_regs *r) { return !r->pb && r->pc == 0x92B7; }

static int compare_registers(int id, const hd_regs *o, const hd_regs *c, const char *outputs, char *text, size_t room)
{
    int count = 0;
    uint8_t flags = F_M | F_X;
    uint16_t a_mask = 0;
    bool x = true, y = true;
    for (const char *p = outputs; *p; p++) {
        switch (*p) {
        case 'a': a_mask = 0xFF; break;
        case 'A': a_mask = 0xFFFF; break;
        case 'X': x = false; break;
        case 'Y': y = false; break;
        case 'c': flags |= F_C; break;
        case 'z': flags |= F_Z; break;
        case 'n': flags |= F_N; break;
        case 'm': flags &= (uint8_t)~F_M; break;
        default: break;
        }
    }
    count += ((o->a ^ c->a) & a_mask) != 0;
    count += x && o->x != c->x;
    count += y && o->y != c->y;
    count += ((o->p ^ c->p) & flags) != 0;
    count += o->db != c->db || o->d != c->d;
    if (id == CPU_MAIN && (leaving(o) || leaving(c)))
        count = leaving(o) != leaving(c) || (uint8_t)o->a != (uint8_t)c->a;
    if (count) {
        size_t used = strlen(text);
        snprintf(text + used, room - used, " registres A=%04X/%04X X=%04X/%04X Y=%04X/%04X P=%02X/%02X", o->a, c->a, o->x, c->x, o->y,
                 c->y, o->p, c->p);
    }
    return count;
}

/* Exécute la fonction C sur l'état d'entrée et la confronte à l'état laissé par l'original. */
static bool judge(const hd_console *original, hd_console *entry, int number, int id, const uint16_t low[2], bool all, char *text,
                  size_t room)
{
    const hd_routine *r = &HD_ROUTINES[number];
    uint16_t high[2] = { r->exit == EXIT_LOOP ? 0x1FFF : entry->cpu[0].s, entry->cpu[1].s };
    entry->hook = NULL;
    entry->on_read = NULL;
    entry->executed[0] = entry->executed[1] = NULL;
    entry->video = NULL;
    entry->steps = 0;
    entry->limit = 2000000;
    entry->lowest[0] = high[0];
    entry->lowest[1] = high[1];
    current = r->name;
    r->run(&entry->m, &entry->cpu[id]);
    if (r->exit == EXIT_PLP)
        entry->cpu[id].p = hd_r8(&entry->m, entry->cpu[id].s + 1u);
    uint16_t lowest[2];
    for (int i = 0; i < 2; i++)
        lowest[i] = low[i] < entry->lowest[i] ? low[i] : entry->lowest[i];
    text[0] = 0;
    int n = compare_memories(original, entry, r, lowest, high, all, text, room);
    if (r->exit == EXIT_LOOP)
        n += !console_idle(entry);
    else
        n += compare_registers(id, &original->cpu[id], &entry->cpu[id], r->outputs, text, room);
    if (original->written != entry->written) {
        size_t used = strlen(text);
        snprintf(text + used, room - used, " écritures matérielles différentes");
        n++;
    }
    if (entry->error) {
        size_t used = strlen(text);
        snprintf(text + used, room - used, " %s", entry->error);
        n++;
    }
    return n == 0;
}

static void copy_console(hd_console *to, const hd_console *from, bool wide)
{
    if (wide) {
        *to = *from;
        return;
    }
    to->m.rom = from->m.rom;
    to->m.rom_size = from->m.rom_size;
    to->m.hardware = from->m.hardware;
    memcpy(to->m.wram, from->m.wram, LOW_WRAM);
    memcpy(to->m.iram, from->m.iram, sizeof *to - offsetof(hd_console, m.iram));
}

static bool finished(const hd_console *c, int id, uint16_t entry_stack, const hd_routine *r, int return_op)
{
    if (r->exit == EXIT_LOOP)
        return console_idle(c);
    if (!id && !return_op && leaving(&c->cpu[id]))
        return true;
    if (r->exit > EXIT_PLP)
        return c->cpu[id].pc == r->exit && c->cpu[id].s == entry_stack;
    return return_op && c->cpu[id].s > entry_stack;
}

static void check_hook(hd_console *c, int id, int return_op)
{
    while (depth[id]) {
        pending *p = &stack[id][depth[id] - 1];
        const hd_routine *r = &HD_ROUTINES[p->routine];
        if (!finished(c, id, p->stack[id], r, return_op))
            break;
        depth[id]--;
        result *out = &results[p->routine];
        char text[400];
        out->calls++;
        bool all = r->wide || out->calls % FULL_COMPARE == 1;
        if (c->high_wram && !r->wide) {
            snprintf(text, sizeof text, "écrit au-delà de $2000 : à déclarer « wide »");
            if (!out->mismatches++)
                memcpy(out->first, text, sizeof text);
        } else if (!judge(c, p->entry, p->routine, id, c->lowest, all, text, sizeof text)) {
            if (!out->mismatches++)
                memcpy(out->first, text, sizeof text);
        }
        for (int i = 0; i < 2; i++) {
            if (p->saved_lowest[i] < c->lowest[i])
                c->lowest[i] = p->saved_lowest[i];
        }
        c->high_wram |= p->saved_high;
    }
    if (return_op)
        return;
    int number = routine_at[id][console_rom_offset(c, id)] - 1;
    if (number < 0 || depth[id] == MAX_DEPTH)
        return;
    const hd_routine *r = &HD_ROUTINES[number];
    result *out = &results[number];
    pending *p = &stack[id][depth[id]++];
    p->routine = number;
    p->saved_high = c->high_wram;
    for (int i = 0; i < 2; i++) {
        p->stack[i] = c->cpu[i].s;
        p->saved_lowest[i] = c->lowest[i];
        c->lowest[i] = c->cpu[i].s;
    }
    c->high_wram = false;
    if (!p->entry)
        p->entry = allocate(1, sizeof *p->entry);
    copy_console(p->entry, c, r->wide || out->calls % FULL_COMPARE == 0);
    /* Échantillon uniforme des états d'entrée. */
    uint64_t rank = out->seen++;
    int slot = rank < KEPT ? out->kept_count++ : (int)(next_random() % (uint32_t)(rank + 1 > UINT32_MAX ? UINT32_MAX : rank + 1));
    if (slot < KEPT) {
        if (!out->kept[slot])
            out->kept[slot] = allocate(1, sizeof *c);
        *out->kept[slot] = *c;
    }
}

/* --- Variantes : mêmes appels, avec quelques octets modifiés parmi ceux que l'original a lus */

enum { MAX_READS = 4096 };
static struct { uint8_t kind; uint32_t offset; } reads[MAX_READS];
static int read_count;

static void record_read(hd_console *c, hd_mem_kind kind, uint32_t offset)
{
    (void)c;
    if (read_count == MAX_READS)
        return;
    if (kind != HD_MEM_WRAM && kind != HD_MEM_IRAM && kind != HD_MEM_BWRAM)
        return;
    if (kind == HD_MEM_WRAM && offset > 0x1E00 && offset < 0x2000)
        return;                                    /* pile */
    for (int i = read_count - 1; i >= 0 && i > read_count - 256; i--) {
        if (reads[i].offset == offset && reads[i].kind == kind)
            return;
    }
    reads[read_count].kind = (uint8_t)kind;
    reads[read_count++].offset = offset;
}

static bool run_original(hd_console *c, int id, const hd_routine *r, uint64_t limit)
{
    uint16_t entry = c->cpu[id].s;
    c->steps = 0;
    c->limit = limit;
    for (;;) {
        uint32_t at = console_rom_offset(c, id);
        if (at >= c->m.rom_size)
            return false;
        int op = c->m.rom[at];
        if (!console_step(c, id))
            return false;
        bool ret = op == 0x60 || op == 0x6B || op == 0x40;
        bool jump = op == 0x4C || op == 0x5C || op == 0x6C || op == 0xDC || op == 0x7C || op == 0x82;
        if ((ret || jump) && finished(c, id, entry, r, ret ? op : 0))
            return true;
    }
}

static uint8_t *memory_of(hd_console *c, int kind)
{
    return kind == HD_MEM_WRAM ? c->m.wram : kind == HD_MEM_IRAM ? c->m.iram : c->m.bwram;
}

static void change_bytes(hd_console *c)
{
    for (uint32_t change = 1 + next_random() % 6; read_count && change; change--) {
        uint32_t which = next_random() % (uint32_t)read_count, value = next_random();
        uint8_t *byte = &memory_of(c, reads[which].kind)[reads[which].offset];
        switch (next_random() % 6) {
        case 0: *byte = (uint8_t)value; break;
        case 1: *byte = (uint8_t)(value & 15); break;
        case 2: *byte = (uint8_t)(*byte ^ 1 << (value & 7)); break;
        case 3: *byte = (uint8_t)(*byte + (value & 2) - 1); break;
        case 4: *byte = 0; break;
        default: *byte = value & 1 ? 0x80 : 0xFF; break;
        }
    }
}

/* Une variante doit rester dans les tables du jeu : personnage, décor, puis conditions propres à la routine. */
static bool possible(const hd_console *c, const hd_routine *r)
{
    if (r->menu == 2)
        return !r->domain || r->domain(&c->m, &c->cpu[r->cpu]);
    if (r->menu && hd_r8(&c->m, G_FRAME_MODE) != 1)
        return routine_menu_possible(&c->m) && (!r->domain || r->domain(&c->m, &c->cpu[r->cpu]));
    for (uint32_t at = PLAYER_1; at <= PLAYER_2; at += 0x100) {
        uint32_t boxes = hd_r16(&c->m, 0x2A9AA5 + hd_r8(&c->m, at) * 3u) + hd_r16(&c->m, at + FT_IMAGE) * 32u;
        if (!(boxes & 0x8000) || (boxes & 0xFFFF) > 0xFFE0)
            return false;
        if ((hd_r8(&c->m, at + FT_FLAGS_25) & 0x80) && !routine_move_exists(&c->m, hd_r8(&c->m, at), hd_r8(&c->m, at + FT_STATE)))
            return false;
    }
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
        uint32_t type = hd_r8(&c->m, at), bank = 0x2A0000;
        if ((type & 0xC0) != 0xC0)
            continue;                              /* libre, ou simple effet : les collisions l'ignorent */
        uint32_t numbers = bank | hd_r16(&c->m, 0x2A9AE3 + (type & 15) * 2);
        uint32_t images = bank | hd_r16(&c->m, numbers + hd_r8(&c->m, at + OB_NUMBER) * 2u);
        uint32_t box = hd_r16(&c->m, images + hd_r8(&c->m, at + OB_IMAGE) * 2u);
        if (!routine_object_exists(&c->m, at) || !(numbers & 0x8000) || !(images & 0x8000) || !(box & 0x8000) || box > 0xFFF0 || (images & 0xFFFF) > 0xF000)
            return false;
    }
    return hd_r8(&c->m, PLAYER_1) < 10 && hd_r8(&c->m, PLAYER_2) < 10 && hd_r8(&c->m, G_STAGE) < 18 &&
           (!r->domain || r->domain(&c->m, &c->cpu[r->cpu]));
}

/* Au-delà de ce nombre d'instructions, les variantes d'un état s'arrêtent, mais pas avant le quart du compte demandé : un chargement
 * de décor en exécute plus de cent mille. */
enum { VARY_STEPS = 1000000 };

static void vary(int number, int count, const hd_console *start)
{
    static hd_console original, copy;
    const hd_routine *r = &HD_ROUTINES[number];
    result *out = &results[number];
    bool forged = !out->kept_count && r->arguments;
    if (forged && !r->menu == (hd_r8(&start->m, G_FRAME_MODE) != 1))
        return;                                    /* chaque routine est essayée depuis les parties de son genre : combats ou menus */
    if (forged) {
        hd_console *state = out->kept[out->kept_count++] = allocate(1, sizeof *state);
        *state = *start;
        hd_regs *regs = &state->cpu[r->cpu];
        regs->pc = (uint16_t)r->address;
        regs->pb = (uint8_t)(r->address >> 16);
        hd_w16(&state->m, regs->s - 2u + (r->cpu ? 0x3000 : 0), 0x7FFF);
        regs->s = (uint16_t)(regs->s - 3);
        if (r->exit == EXIT_PLP)
            hd_w8(&state->m, regs->s-- + 0u, regs->p);
        hd_console *fresh = allocate(1, sizeof *fresh);
        *fresh = *state;
        for (int tries = 0; tries < 200; tries++) {
            *state = *fresh;
            r->arguments(&state->m, regs, next_random());
            if (possible(state, r))
                break;
        }
        free(fresh);
        count *= 4;
    }
    for (int k = 0; k < out->kept_count; k++) {
        hd_console *state = out->kept[k];
        uint64_t limit = 20000000, spent = 0;
        state->hook = NULL;
        state->video = NULL;
        state->executed[0] = state->executed[1] = NULL;
        original = *state;
        copy = *state;
        for (int n = 0; n < count && (spent < VARY_STEPS || (n < (count + 3) / 4 && spent < 8 * VARY_STEPS)); n++) {
            bool full = r->wide || n % FULL_COMPARE == 0;
            if (n % 16 == 0) {                     /* octets lus ou écrits depuis l'état d'origine, puis depuis une variante */
                copy_console(&original, state, full);
                read_count = 0;
                original.on_read = record_read;
                original.on_write = record_read;   /* un octet écrit sans être lu : l'oubli de cette écriture doit se voir */
                bool ended = run_original(&original, r->cpu, r, limit);
                if (!n)
                    limit = ended ? original.steps * 4 + 2000 : r->arguments ? 400000 : 100000;
            }
            copy_console(&original, state, full);
            change_bytes(&original);
            if (r->arguments && (forged || next_random() & 1))
                r->arguments(&original.m, &original.cpu[r->cpu], next_random());
            if (!possible(&original, r))
                continue;
            original.on_read = original.on_write = n % 16 == 7 ? record_read : NULL;
            original.written = 0;
            original.high_wram = false;
            original.lowest[0] = original.cpu[0].s;
            original.lowest[1] = original.cpu[1].s;
            copy_console(&copy, &original, full);
            original.executed[0] = executed[0];
            original.executed[1] = executed[1];
            bool ended = run_original(&original, r->cpu, r, limit);
            spent += original.steps;
            if (!ended || (original.high_wram && !r->wide) || (original.written && r->quiet)) {
                out->discarded++;                  /* l'original lui-même se perd : état impossible */
                original = *state;
                copy = *state;
                continue;
            }
            out->variants++;
            char text[400];
            if (!judge(&original, &copy, number, r->cpu, original.lowest, full, text, sizeof text) && !out->mismatches++)
                snprintf(out->first, sizeof out->first, "(variante)%.380s", text);
        }
    }
}

/* --- Remplacement */

/* Temporaires qu'une fonction C n'a pas reproduits. Du code d'origine qui en lit un avant de l'avoir écrit dépend de ce que
 * la routine précédente y a laissé : il est signalé une fois, avec le nom de cette routine. */
static uint16_t stale[2][LOW_WRAM];
static uint8_t reported[0x800000 / 8];

static uint16_t *stale_at(hd_mem_kind kind, uint32_t offset)
{
    return kind == HD_MEM_WRAM && offset < LOW_WRAM ? &stale[0][offset] : kind == HD_MEM_IRAM ? &stale[1][offset] : NULL;
}

static void stale_read(hd_console *c, hd_mem_kind kind, uint32_t offset)
{
    uint16_t *who = stale_at(kind, offset);
    if (!who || !*who)
        return;
    const hd_regs *r = &c->cpu[kind == HD_MEM_IRAM];
    uint32_t at = ((uint32_t)r->pb << 16 | r->pc) & 0x7FFFFF;
    if (reported[at / 8] >> (at % 8) & 1)
        return;
    reported[at / 8] |= (uint8_t)(1 << (at % 8));
    printf("temporaire\t%06X\t%04X\t%s\n", (unsigned)at, (unsigned)offset, HD_ROUTINES[*who - 1].name);
}

static void stale_written(hd_console *c, hd_mem_kind kind, uint32_t offset)
{
    (void)c;
    uint16_t *who = stale_at(kind, offset);
    if (who)
        *who = 0;
}

static void swap_hook(hd_console *c, int id, int return_op)
{
    if (return_op)
        return;
    int number;
    while ((number = routine_at[id][console_rom_offset(c, id)] - 1) >= 0) {
        const hd_routine *r = &HD_ROUTINES[number];
        hd_regs *regs = &c->cpu[id], before = *regs;
        current = r->name;
        r->run(&c->m, regs);
        results[number].calls++;
        if (r->exit == EXIT_LOOP)
            return;
        if (regs->pc != before.pc)
            continue;                              /* la fonction a demandé un autre mode : elle ne revient pas */
        for (int i = 0; i < 6 && r->scratch[i].last; i++) {
            for (uint32_t a = r->scratch[i].first; a <= r->scratch[i].last; a++)
                *(a >= 0x3000 ? &stale[1][a - 0x3000] : &stale[0][a]) = (uint16_t)(number + 1);
        }
        /* Tout ce que la fonction ne déclare pas comme résultat est brouillé : un appelant qui s'en sert se trahit. */
        if (!strpbrk(r->outputs, "aA"))
            regs->a = (uint16_t)(before.a ^ 0xA5A5);
        else if (!strchr(r->outputs, 'A'))
            regs->a = (uint16_t)((regs->a & 0xFF) | 0xA500);
        if (strchr(r->outputs, 'X'))
            regs->x ^= 0x5A5A;
        if (strchr(r->outputs, 'Y'))
            regs->y ^= 0x5A5A;
        for (int i = 0; i < 3; i++) {
            if (!strchr(r->outputs, "czn"[i]))
                regs->p ^= (uint8_t[]){ F_C, F_Z, F_N }[i];
        }
        if (r->exit > EXIT_PLP) {
            regs->pc = r->exit;
        } else {
            uint8_t bytes[3];
            uint32_t at = id == CPU_SA1 ? 0x3000 : 0;
            for (int i = 0; i < 3; i++)
                bytes[i] = hd_r8(&c->m, at + regs->s + 1u + (uint32_t)i);
            if (r->exit == EXIT_PLP) {
                regs->p = bytes[0];
                regs->s++;
                bytes[0] = bytes[1];
                bytes[1] = bytes[2];
                bytes[2] = hd_r8(&c->m, at + regs->s + 3u);
            }
            bool far = r->exit != EXIT_RTS;
            regs->pc = (uint16_t)(le16(bytes) + 1);
            if (far)
                regs->pb = bytes[2];
            regs->s = (uint16_t)(regs->s + (far ? 3 : 2));
            return;
        }
    }
}

static int swap(hd_console *c, const uint8_t *frames, size_t count)
{
    hd_console *other = allocate(1, sizeof *other);
    *other = *c;
    other->hook = swap_hook;
    other->on_read = stale_read;
    other->on_write = stale_written;
    other->video = NULL;
    c->video = NULL;
    hd_routine all = { 0 };                        /* réunion des temporaires de toutes les routines */
    static uint8_t ignored[0x8000];
    for (int i = 0; i < HD_ROUTINE_COUNT; i++) {
        for (int k = 0; k < 6 && HD_ROUTINES[i].scratch[k].last; k++) {
            for (uint32_t a = HD_ROUTINES[i].scratch[k].first; a <= HD_ROUTINES[i].scratch[k].last; a++)
                ignored[a] = 1;
        }
    }
    static uint32_t frames_in[16][256];            /* trames passées dans chaque état, par personnage */
    static uint32_t steps_seen[64], stages_seen[32]; /* trames à chaque étape du combat, et dans chaque décor */
    static uint32_t objects_seen[16][16][64];      /* trames où un objet existe, par personnage du propriétaire, famille et numéro */
    uint64_t total[2] = { 0, 0 };                  /* instructions d'origine interprétées, sans puis avec le code C */
    if (!console_prepare(c) || !console_prepare(other))
        return 1;
    for (size_t i = 0; i < count; i++) {
        hd_console *both[2] = { c, other };
        for (int k = 0; k < 2; k++) {
            hd_w16(&both[k]->m, 0x62, le16(frames + 6 * i));
            both[k]->pads[0] = le16(frames + 6 * i + 2);
            both[k]->pads[1] = le16(frames + 6 * i + 4);
            both[k]->lowest[0] = both[k]->cpu[0].s;
            both[k]->lowest[1] = both[k]->cpu[1].s;
            both[k]->written = 0;
            uint64_t before = both[k]->steps;
            if (!console_nmi(both[k])) {
                printf("trame %zu : %s, %s en $%06X\n", i, k ? "reconstruit" : "original", both[k]->error, (unsigned)both[k]->error_pc);
                return 1;
            }
            total[k] += both[k]->steps - before;
        }
        static uint8_t masked[2][LOW_WRAM];
        static uint8_t masked_iram[2][HD_IRAM_SIZE];
        for (int k = 0; k < 2; k++) {
            for (uint32_t a = 0; a < LOW_WRAM; a++)
                masked[k][a] = ignored[a] || a >= 0x1F00 ? 0 : both[k]->m.wram[a];
            for (uint32_t a = 0; a < HD_IRAM_SIZE; a++)
                masked_iram[k][a] = ignored[0x3000 + a] || a >= 0x7A0 ? 0 : both[k]->m.iram[a];
        }
        char text[400] = "";
        int n = differences(masked[0], masked[1], 0, LOW_WRAM, NULL, 0, 0, text, sizeof text);
        n += differences(masked_iram[0], masked_iram[1], 0x3000, HD_IRAM_SIZE, NULL, 0, 0, text, sizeof text);
        n += differences(c->m.bwram, other->m.bwram, 0x6000, HD_BWRAM_SIZE, &all, 0, 0, text, sizeof text);
        n += differences(c->m.wram + LOW_WRAM, other->m.wram + LOW_WRAM, 0x7E2000, HD_WRAM_SIZE - LOW_WRAM, NULL, 0, 0, text, sizeof text);
        n += c->written != other->written;
        for (uint16_t f = PLAYER_1; f <= PLAYER_2; f += 0x100)
            frames_in[hd_r8(&other->m, f) & 15][hd_r8(&other->m, f + FT_STATE)]++;
        steps_seen[hd_r8(&other->m, G_FIGHT_STEP) & 63]++;
        stages_seen[hd_r8(&other->m, G_STAGE) & 31]++;
        for (uint16_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE) {
            int type = hd_r8(&other->m, at);
            if (type & 0x80)
                objects_seen[hd_r8(&other->m, object_owner(at)) & 15][type & 15][hd_r8(&other->m, at + OB_NUMBER) & 63]++;
        }
        if (n) {
            printf("trame %zu : %d écart(s)%s%s\n", i, n, text, c->written != other->written ? " écritures matérielles" : "");
            return 1;
        }
    }
    for (int i = 0; i < 16 * 256; i++) {
        if (frames_in[i >> 8][i & 255])
            printf("état\t%d\t%02X\t%u\n", i >> 8, i & 255, (unsigned)frames_in[i >> 8][i & 255]);
    }
    for (int i = 0; i < 16 * 16 * 64; i++) {
        uint32_t n = objects_seen[i >> 10][i >> 6 & 15][i & 63];
        if (n)
            printf("objet\t%d\t%X\t%02X\t%u\n", i >> 10, i >> 6 & 15, i & 63, (unsigned)n);
    }
    for (int i = 0; i < 64; i++) {
        if (steps_seen[i])
            printf("étape\t%d\t%u\n", i, (unsigned)steps_seen[i]);
    }
    for (int i = 0; i < 32; i++) {
        if (stages_seen[i])
            printf("décor\t%d\t%u\n", i, (unsigned)stages_seen[i]);
    }
    printf("trames %zu %llu %llu\n", count, (unsigned long long)total[0], (unsigned long long)total[1]);
    return 0;
}

/* --- Commandes */

static void load_state(hd_console *c, const char *path)
{
    size_t size;
    uint8_t *state = read_file(path, &size);
    if (!size) {
        free(state);
        console_reset(c);
        return;
    }
    if (size < HD_WRAM_SIZE + HD_IRAM_SIZE + HD_BWRAM_SIZE)
        exit(2);
    memcpy(c->m.wram, state, HD_WRAM_SIZE);
    memcpy(c->m.iram, state + HD_WRAM_SIZE, HD_IRAM_SIZE);
    memcpy(c->m.bwram, state + HD_WRAM_SIZE + HD_IRAM_SIZE, HD_BWRAM_SIZE);
    free(state);
    console_enter_mode(c);
}

static int run_frames(hd_console *c, const uint8_t *frames, size_t count, FILE *out)
{
    if (!console_prepare(c)) {
        fprintf(stderr, "préparation : %s en $%06X\n", c->error, (unsigned)c->error_pc);
        return 1;
    }
    for (size_t i = 0; i < count; i++) {
        hd_w16(&c->m, 0x62, le16(frames + 6 * i));
        c->pads[0] = le16(frames + 6 * i + 2);
        c->pads[1] = le16(frames + 6 * i + 4);
        depth[0] = depth[1] = 0;
        if (!console_nmi(c)) {
            fprintf(stderr, "trame %zu : %s en $%06X\n", i, c->error, (unsigned)c->error_pc);
            return 1;
        }
        if (out) {
            fwrite(c->m.wram, 1, LOW_WRAM, out);
            fwrite(c->m.iram, 1, HD_IRAM_SIZE, out);
            fwrite(c->m.bwram, 1, HD_BWRAM_SIZE, out);
        }
    }
    return 0;
}

/* Manettes au hasard : une direction et des boutons tenus quelques trames. */
static uint16_t random_pad(uint16_t previous)
{
    uint32_t r = next_random();
    if (r % 6)
        return previous;
    uint16_t direction = (uint16_t)((r >> 8 & 15) << 8), buttons = (uint16_t)(r >> 12 & 0xC0F0);
    return (uint16_t)((direction & 0x300) == 0x300 || (direction & 0xC00) == 0xC00 ? buttons : r & 0x40 ? direction : direction | buttons);
}

/* Joueur qui connaît les manipulations de son personnage : il en saisit une au hasard dans la liste du jeu, puis laisse passer
 * quelques trames. Une fois sur deux, il rejoint d'abord l'adversaire, pour les prises. Il a une manipulation
 * préférée, différente toutes les 600 trames : cinq graines qui se suivent les passent toutes en revue. Les gestes sont ceux que
 * vérifie command_sequence_done, dans l'ordre. Quand elle doit suivre une autre attaque, celle-ci est lancée d'abord. */
typedef struct { uint16_t pads[160]; int count, next, rest, approach; uint16_t last; uint32_t favorite; } player;

static void hold(player *p, uint16_t pad, int frames)
{
    while (frames-- > 0 && p->count < 160)
        p->pads[p->count++] = pad;
}

static void choose_command(const hd_machine *m, uint16_t fighter, player *p)
{
    uint32_t entries = 18;
    uint32_t list = 0x3D0000u + hd_r16(m, 0x0DF5CFu + (hd_r8(m, fighter) & 15) * 2u) + 0x9EEFu;
    if (hd_r8(m, G_FLIGHT)) {
        list += 0xC8;
        entries = 16;
    } else if (hd_r16(m, fighter + FT_Y_INT) < 0xC8) {
        list += 0x88;
        entries = 8;
    }
    int command = 0x80, needed = 0;
    for (int tries = 0; tries < 24; tries++) {
        uint32_t entry = list + (tries || next_random() % 2 ? next_random() : p->favorite) % entries * 8;
        int situation = (int)hd_r24(m, fighter + FT_SITUATION) | 0x6000;
        needed = (int)hd_r24(m, entry);
        command = hd_r8(m, entry + 4);
        if (!(command & 0x80) && ((needed & situation) == needed || tries >= 20))
            break;
    }
    p->count = p->next = 0;
    if (command & 0x80)
        return;
    uint32_t sequence = 0x0D0000u | hd_r16(m, 0x0DF2E6u + (uint32_t)command * 2);
    int first = hd_r16(m, sequence), steps = 0;
    while (hd_r16(m, sequence + 2u * (uint32_t)(steps + 1)))
        steps++;
    hold(p, 0, 2);
    if (needed & 0x6000) {
        hold(p, next_random() % 2 ? 0x4000 : 0x8000, 1);
        hold(p, 0, (int)(next_random() % 16));
    }
    for (; steps; steps--) {
        int step = hd_r16(m, sequence + 2u * (uint32_t)steps);
        if (step & 0x0001)
            hold(p, (uint16_t)(step & 0x0F00), hd_r16(m, G_CHARGE_TIME) + 3);
        else if (step & 0x0004)
            hold(p, (uint16_t)(step & 0xC0C0), 1);
        else
            hold(p, (uint16_t)(step & 0x0F00), 2);
    }
    int side = first & 0x0008 ? first & 0x0F30 : 0;
    if (first & 0x1000)
        side = first & 0x0F30 & -(first & 0x0F30);      /* une seule des directions admises */
    hold(p, (uint16_t)((first & 0xC0C0) | side), next_random() % 3 ? 1 + (int)(next_random() % 12) : 40);
}

static uint16_t player_pad(const hd_machine *m, uint16_t fighter, player *p)
{
    if (p->next >= p->count && !p->rest--) {
        choose_command(m, fighter, p);
        p->approach = next_random() % 2 ? 60 : 0;
        p->rest = next_random() % 4 ? (int)(next_random() % 70) : 0;
    }
    if (p->next >= p->count)
        return p->last = random_pad(p->last);
    int ahead = (int16_t)(hd_r16(m, (fighter ^ 0x0300u) + FT_X_INT) - hd_r16(m, fighter + FT_X_INT));
    if (p->approach && p->approach-- && (ahead > 0x1C || ahead < -0x1C))
        return p->last = ahead > 0 ? 0x0100 : 0x0200;
    p->approach = 0;
    uint16_t pad = p->pads[p->next++];
    if (hd_r8(m, fighter + FT_FACING) & 0x40)            /* « avant » est à gauche ; L et R changent aussi */
        pad = (uint16_t)((pad & 0xFCCF) | (pad & 0x0110) << 1 | (pad & 0x0220) >> 1);
    return p->last = pad;
}

/* Joueur des menus : un bouton au hasard, le plus souvent bref, parfois tenu pour que son effet se répète. Il ne choisit
 * l'histoire qu'avec une graine paire, et n'abrège l'introduction qu'avec une graine impaire. */
static uint16_t menu_pad(const hd_machine *m, player *p, bool hurry)
{
    enum { A = 0x0080, X = 0x0040, B = 0x8000, Y = 0x4000, SELECT = 0x2000, START = 0x1000, HISTORY = 0, TITLE = 4, ENTRY = 7, TABLE = 8 };
    static const uint16_t OFTEN[16] = { A, A, A, 0x0800, 0x0800, 0x0400, 0x0400, 0x0400, 0x0200, 0x0200, 0x0200, 0x0100, 0x0100, 0x0100, X, B };
    int mode = hd_r8(m, 0x36);
    if (p->rest-- > 0)
        return p->last;
    if (p->last) {
        p->rest = (int)(next_random() % 24);
        return p->last = 0;
    }
    p->rest = next_random() % 8 ? 1 + (int)(next_random() % 4) : 60;
    uint16_t button = OFTEN[next_random() % 16];
    if ((mode == ENTRY || mode == TABLE) && next_random() % 2)
        button = (uint16_t[]){ Y, Y, X, A, SELECT, A, X, mode == ENTRY && !(next_random() % 4) ? START : A }[next_random() % 8];
    if (mode >= ENTRY && button == B && next_random() % 4)
        button = A;
    if (mode == 0) {                               /* menu d'essai : ne pas en partir trop vite, et jamais vers les modes 2 et 3 */
        int action = hd_r16(m, 0x0687), step = hd_r8(m, 0x0689);
        bool missing = action == 0xD10F || action == 0xD11E || action == 0xD12F || (action == 0xCDD6 && hd_r8(m, 0x068D) > 14);
        bool leaves = action == 0xCCDD || action == 0xD0C5 || action == 0xCDD6;
        button = (uint16_t[]){ A, A, A, 0x0800, 0x0400, 0x0400, 0x0200, 0x0100, 0x0100, 0x1100, Y, 0x0010 }[next_random() % 12];
        if (button == A && (missing || (leaves && next_random() % 32)))
            button = 0x0400;
        if (step >= 2)
            button = (uint16_t[]){ 0x0800, 0x0400, 0x0200, 0x0100, Y, Y, 0x0010, B }[next_random() % 8];
        p->rest = next_random() % 4 ? (int)(next_random() % 3) : 40;
    }
    if (mode == 5)
        button = hurry && !(next_random() % 8) ? (next_random() % 2 ? START : A) : 0;
    if (mode == TITLE && hd_r8(m, 0x1A04) >= 3 && hd_r8(m, 0x1A04) < 6 && hd_r8(m, G_GAME_TYPE) == HISTORY && button == A && hurry)
        button = 0x0400;
    if (mode == 4 && hd_r8(m, 0x1A04) == 5 && !hd_r8(m, 0x1B88) && hurry && next_random() % 4)
        button = hd_r8(m, G_GAME_TYPE) == 4 ? A : 0x0400; /* passer d'abord par les options, jusqu'à interdire les changements de décor */
    return p->last = button;
}

/* `skilled` : manipulations du personnage, au lieu de boutons au hasard. Alors la graine choisit aussi qui joue : 0 à 4, les deux ;
 * 5 à 9, le joueur 1 seul, contre un adversaire qui ne bouge pas ; 10 à 14, le joueur 2 seul. */
static int play(hd_console *c, int count, uint32_t seed, const char *manner, FILE *out)
{
    enum { FIGHT_FRAMES = 120 };                   /* après les menus : assez pour vérifier que le combat a reçu leurs choix */
    static player players[2];
    uint16_t pads[2] = { 0, 0 };
    bool skilled = !strcmp(manner, "techniques"), menus = !strcmp(manner, "menus");
    int fighting = 0;
    random_state ^= (uint64_t)seed * 0x9E3779B97F4A7C15u;
    if (!console_prepare(c))
        return 1;
    for (int i = 0; i < count && (!menus || fighting < FIGHT_FRAMES); i++) {
        fighting += hd_r8(&c->m, 0x36) == 1;
        uint16_t frame[3] = { (uint16_t)next_random() };
        for (int k = 0; k < 2; k++) {
            players[k].favorite = seed % 5 * 4 + (uint32_t)i / 600 + (uint32_t)k * 9;
            if (menus ? !fighting : hd_r8(&c->m, 0x36) != 1)
                pads[k] = menu_pad(&c->m, &players[k], seed & 1);
            else if (!skilled)
                pads[k] = random_pad(pads[k]);
            else if (seed / 5 % 3 != 2u - (uint32_t)k)
                pads[k] = player_pad(&c->m, k ? PLAYER_2 : PLAYER_1, &players[k]);
            frame[1 + k] = pads[k];
        }
        hd_w16(&c->m, 0x62, frame[0]);
        c->pads[0] = frame[1];
        c->pads[1] = frame[2];
        c->steps = 0;
        c->limit = 50000000;                       /* la préparation du combat et les chargements sont longs */
        if (!console_nmi(c)) {
            fprintf(stderr, "partie arrêtée à la trame %d : %s en $%06X\n", i, c->error, (unsigned)c->error_pc);
            break;
        }
        for (int k = 0; k < 3; k++) {
            fputc(frame[k] & 0xFF, out);
            fputc(frame[k] >> 8, out);
        }
    }
    return 0;
}

static void print_results(void)
{
    for (int i = 0; i < HD_ROUTINE_COUNT; i++) {
        const hd_routine *r = &HD_ROUTINES[i];
        printf("%d\t%06X\t%s\t%llu\t%llu\t%llu\t%llu\t%s\n", r->cpu, (unsigned)r->address, r->name, (unsigned long long)results[i].calls,
               (unsigned long long)results[i].variants, (unsigned long long)results[i].discarded,
               (unsigned long long)results[i].mismatches, results[i].first);
    }
}

/* `list` : noms séparés par des virgules ; précédée de « - », toutes les autres routines. */
static bool named(const char *list, const char *name)
{
    bool except = *list == '-';
    size_t length = strlen(name);
    for (const char *p = list + except; *p; p += strcspn(p, ","), p += *p == ',') {
        if (strcspn(p, ",") == length && !strncmp(p, name, length))
            return !except;
    }
    return except;
}

static void on_alarm(int number)
{
    (void)number;
    fprintf(stderr, "délai dépassé dans %s\n", current);
    _exit(3);
}

int main(int argc, char **argv)
{
    static hd_console console;
    static hd_video video;
    if (argc == 2 && !strcmp(argv[1], "list")) {
        for (int i = 0; i < HD_ROUTINE_COUNT; i++)
            printf("%d\t%06X\t%s\n", HD_ROUTINES[i].cpu, (unsigned)HD_ROUTINES[i].address, HD_ROUTINES[i].name);
        return 0;
    }
    if (argc < 5) {
        fprintf(stderr, "usage : voir l'en-tête de tools/verification/hd_check.c\n");
        return 2;
    }
    size_t rom_size, size;
    uint8_t *rom = read_file(argv[2], &rom_size);
    console_init(&console, rom, (uint32_t)rom_size, &video);
    load_state(&console, argv[3]);
    if (!strcmp(argv[1], "play") && argc == 8) {
        FILE *f = fopen(argv[6], "wb");
        if (!f)
            return 2;
        play(&console, atoi(argv[4]), (uint32_t)atoi(argv[5]), argv[7], f);
        return fclose(f);
    }
    uint8_t *frames = read_file(argv[4], &size);
    size_t count = size / 6;
    results = allocate((size_t)HD_ROUTINE_COUNT + 1, sizeof *results);
    for (int id = 0; id < 2; id++)
        routine_at[id] = allocate(rom_size, sizeof **routine_at);
    const char *chosen = !strcmp(argv[1], "swap") && argc == 6 ? argv[5] : !strcmp(argv[1], "calls") && argc == 8 ? argv[7] : NULL;
    for (int i = 0; i < HD_ROUTINE_COUNT; i++) {
        if (chosen && !named(chosen, HD_ROUTINES[i].name))
            continue;
        console.cpu[HD_ROUTINES[i].cpu].pc = (uint16_t)HD_ROUTINES[i].address;
        console.cpu[HD_ROUTINES[i].cpu].pb = (uint8_t)(HD_ROUTINES[i].address >> 16);
        routine_at[HD_ROUTINES[i].cpu][console_rom_offset(&console, HD_ROUTINES[i].cpu)] = (uint16_t)(i + 1);
    }
    load_state(&console, argv[3]);
    signal(SIGALRM, on_alarm);
    alarm(100);

    int status = 2;
    if (!strcmp(argv[1], "replay") && argc == 6) {
        FILE *out = fopen(argv[5], "wb");
        if (!out)
            return 2;
        status = run_frames(&console, frames, count, out);
        fclose(out);
    } else if (!strcmp(argv[1], "calls") && (argc == 7 || argc == 8)) {
        hd_console *start = allocate(1, sizeof *start);
        *start = console;
        executed_size = rom_size / 8;
        for (int id = 0; id < 2; id++)
            console.executed[id] = executed[id] = allocate(executed_size, 1);
        console.hook = check_hook;
        status = run_frames(&console, frames, count, NULL);
        for (int i = 0; i < HD_ROUTINE_COUNT; i++) {
            if (!chosen || named(chosen, HD_ROUTINES[i].name))
                vary(i, atoi(argv[6]), start);
        }
        print_results();
        FILE *out = fopen(argv[5], "wb");
        if (!out)
            return 2;
        fwrite(executed[0], 1, executed_size, out);
        fwrite(executed[1], 1, executed_size, out);
        fclose(out);
    } else if (!strcmp(argv[1], "swap")) {
        status = swap(&console, frames, count);
        print_results();
    }
    return status;
}
