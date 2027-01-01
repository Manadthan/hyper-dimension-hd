/* Contrôle du pilote sonore reconstruit (decomp/audio) contre le programme d'origine, interprété.
 *
 *   spc_check swap  ROM MORCEAU GRAINE TOURS             les deux pilotes, côte à côte : mémoire et registres comparés à chaque tour
 *   spc_check calls ROM MORCEAU GRAINE TOURS VARIANTES [NOM]   chaque routine seule, sur des états relevés puis modifiés
 *   spc_check follow IMAGE RELEVÉ MILLISECONDES                  l'interpréteur passe-t-il par l'état relevé par Mesen, parti de la même image ?
 *   spc_check list                                      adresses et noms des routines comparées
 *
 * Un tour : ce que le pilote fait entre deux lectures du minuteur. Le S-CPU est simulé : ordres et effets tirés au hasard, envois des vrais
 * morceaux de la ROM et de morceaux de voix, selon le même protocole que $00:D914 et $00:DA1D. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver.h"
#include "spc700.h"

enum { LOOP = 0x0893, POLL = 0x0898, TICK = 0x089D, BOOT = 0x0800, RESTART = 0xFFC0, CODE_END = 0x19BC, SENTINEL = 0xFFF0 };
enum { TIMER_STAGE = 128, TIMER_CYCLES = TIMER_STAGE * 16 }; /* durée d'une période, en cycles du SPC700 */
enum { STACK_FIRST = 0x0100, STACK_LAST = 0x017F };

/* --- S-CPU et générateur de son simulés */

typedef struct { const uint8_t *data; uint32_t left; } block_list;      /* suite « longueur, destination, données » */

typedef enum { HOST_IDLE, HOST_READY, HOST_ADDRESS, HOST_BYTES, HOST_SPEECH, HOST_SPEECH_END } host_step;

typedef struct {
    hd_apu apu;                                    /* en premier : le matériel reçoit un hd_apu * */
    uint8_t in[4], out[4], dsp[128], dsp_register, ticks;
    uint64_t written;
    host_step step;
    const uint8_t *data;
    uint32_t left;
    uint16_t to;
    uint8_t number;
    const spc700 *clock;                           /* si non nul, le minuteur suit les cycles, sinon `ticks` est donné */
    uint64_t timer_start, periods;
    bool strange;                                  /* la routine s'est perdue : code écrit, registre atteint par un pointeur */
} machine;

static void host_block(machine *m)
{
    uint32_t size = (uint32_t)(m->data[0] | m->data[1] << 8);
    m->in[2] = m->data[2];
    m->in[3] = m->data[3];
    m->in[1] = size != 0;
    m->left = size;
    m->data += size ? 4 : 0;
}

/* Réponse du S-CPU à ce que le pilote écrit dans le port 0. */
static void host_answer(machine *m, uint8_t value)
{
    switch (m->step) {
    case HOST_READY:
        if (value != 0xAA)
            break;
        host_block(m);
        m->in[0] = m->number = 0xCC;
        m->step = HOST_ADDRESS;
        break;
    case HOST_ADDRESS:
        if (value != m->number)
            break;
        m->step = m->left ? HOST_BYTES : HOST_IDLE;
        m->number = 0;
        m->in[0] = 0;
        m->in[1] = m->left ? *m->data++ : 0;
        break;
    case HOST_BYTES:
        if (value != m->number)
            break;
        if (--m->left) {
            m->in[1] = *m->data++;
            m->in[0] = ++m->number;
        } else {                                   /* le numéro suivant, en avance de trois, annonce un bloc */
            host_block(m);
            m->number = (uint8_t)(m->number + 4);
            if (!m->number)
                m->number = 1;
            m->in[0] = m->number;
            m->step = HOST_ADDRESS;
        }
        break;
    case HOST_SPEECH:
        if (value != m->number)
            break;
        m->in[0] = ++m->number;
        m->in[1] = m->left ? m->data[0] : 0;
        m->in[2] = (uint8_t)m->to;
        m->in[3] = m->left ? (uint8_t)(m->to >> 8) : 0;
        m->data++;
        m->to++;
        if (!m->left--)
            m->step = HOST_SPEECH_END;
        break;
    case HOST_SPEECH_END:
        if (value == m->number) {
            memset(m->in, 0, sizeof m->in);
            m->step = HOST_IDLE;
        }
        break;
    default: break;
    }
}

static uint8_t apu_read(hd_apu *a, uint8_t reg)
{
    machine *m = (machine *)a;
    if (reg >= APU_PORT_0 && reg <= APU_PORT_3)
        return m->in[reg - APU_PORT_0];
    if (reg == APU_DSP_VALUE)
        return m->dsp[m->dsp_register & 0x7F];
    if (reg == APU_TICKS && m->clock) {
        uint64_t periods = (m->clock->cycles - m->timer_start) / TIMER_CYCLES, ticks = periods - m->periods;
        m->periods = periods;
        return ticks & 15;
    }
    if (reg == APU_TICKS) {
        uint8_t ticks = m->ticks;
        m->ticks = 0;
        return ticks;
    }
    return reg == APU_DSP_REGISTER ? m->dsp_register : 0;
}

static void apu_write(hd_apu *a, uint8_t reg, uint8_t value)
{
    machine *m = (machine *)a;
    m->written = (m->written ^ ((uint64_t)reg << 8 | value)) * 0x100000001B3u;
    if (reg == APU_DSP_REGISTER)
        m->dsp_register = value;
    else if (reg == APU_DSP_VALUE)
        m->dsp[m->dsp_register & 0x7F] = value;
    else if (reg == APU_CONTROL && m->clock && (value & 1) && !m->timer_start)
        m->timer_start = m->clock->cycles - m->clock->cycles % TIMER_STAGE; /* le premier étage tourne sans arrêt */
    else if (reg == APU_CONTROL && (value & 0x10) && m->step == HOST_IDLE)
        m->in[0] = m->in[1] = 0;
    else if (reg >= APU_PORT_0 && reg <= APU_PORT_3)
        m->out[reg - APU_PORT_0] = value;
    if (reg == APU_PORT_0)
        host_answer(m, value);
}

static const hd_apu_hardware HARDWARE = { apu_read, apu_write };

/* --- ROM */

static uint8_t *rom;
static size_t rom_size;

static void *allocate(size_t size)
{
    void *p = calloc(1, size);
    if (!p) {
        fputs("mémoire insuffisante\n", stderr);
        exit(2);
    }
    return p;
}

static uint8_t *load(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    rewind(f);
    uint8_t *data = allocate(*size + 4);           /* un envoi fini par une longueur nulle */
    if (fread(data, 1, *size, f) != *size)
        exit(2);
    fclose(f);
    return data;
}

static const uint8_t *rom_at(uint32_t address) { return rom + ((address >> 16 & 0x7F) * 0x8000 + (address & 0x7FFF)) % rom_size; }

/* Bloc d'envoi : table $00:DC30. */
static const uint8_t *block(int number)
{
    const uint8_t *entry = rom_at(0x00DC30 + 3u * (uint32_t)number);
    uint32_t address = (uint32_t)(entry[0] | entry[1] << 8 | entry[2] << 16);
    return !address || address == 0xFFFFFF ? NULL : rom_at(address);
}

static void place(hd_apu *a, const uint8_t *data)
{
    for (int size; data && (size = data[0] | data[1] << 8) != 0; data += 4 + size)
        memcpy(a->ram + (data[2] | data[3] << 8), data + 4, (size_t)size);
}

static const uint8_t *song_block(int song) { return block(*rom_at(0x00DCA8 + (uint32_t)song)); }
static const uint8_t *song_bank(int song) { return block(*rom_at(0x0098D6 + (uint32_t)song)); }

/* --- Hasard */

static uint64_t random_state;

static uint32_t next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 7;
    random_state ^= random_state << 17;
    return (uint32_t)(random_state >> 16);
}

/* --- Original */

static uint8_t executed[0x10000];
static spc700 cpu;

static void on_access(spc700 *c, uint16_t address, bool write, spc_address kind)
{
    machine *m = (machine *)c->apu;
    if ((write && address >= BOOT && address < CODE_END) || (kind == SPC_INDEXED && address >= 0xF0 && address <= STACK_LAST) ||
        (kind == SPC_POINTED && address < BOOT))
        m->strange = true;
}

/* Jusqu'à l'une des adresses de fin ; faux si l'original se perd. */
static bool run_until(machine *m, uint16_t stop, uint64_t limit)
{
    cpu.apu = &m->apu;
    for (uint64_t last = cpu.steps + limit; cpu.steps < last;) {
        if (!spc_step(&cpu))
            return false;
        if (cpu.pc == stop || cpu.pc == RESTART)
            return true;
        if (cpu.pc < BOOT || cpu.pc >= CODE_END || m->strange)
            return false;
    }
    return false;
}

/* --- Comparaison. Les temporaires que le C ne reproduit pas sont toujours écrits avant d'être relus. */

static bool scratch(unsigned at)
{
    return at < 0x08 || at == 0x0E || at == 0x0F || at == 0x1C || at == 0x1D || (at >= 0xF0 && at < 0x100) ||
           (at >= STACK_FIRST && at <= STACK_LAST);
}

static int differences(const machine *left, const machine *right, char *text, size_t room)
{
    int n = 0;
    size_t used = 0;
    text[0] = 0;
    for (unsigned at = 0; at < 0x10000; at += 0x100) {
        if (!memcmp(left->apu.ram + at, right->apu.ram + at, 0x100))
            continue;
        for (unsigned i = at; i < at + 0x100; i++) {
            if (left->apu.ram[i] == right->apu.ram[i] || scratch(i))
                continue;
            if (n++ < 8 && used < room)
                used += (size_t)snprintf(text + used, room - used, " %04X:%02X/%02X", i, left->apu.ram[i], right->apu.ram[i]);
        }
    }
    if (left->written != right->written && used < room)
        snprintf(text + used, room - used, " registres différents");
    return n + (left->written != right->written);
}

/* --- Routines */

typedef struct { uint8_t a, x, y; } registers;

typedef struct {
    uint16_t address;
    const char *name;
    void (*run)(hd_apu *a, registers *r);
    const char *outputs;                           /* registres rendus à l'appelant, comparés */
} routine;

#define RUN(name) static void run_##name(hd_apu *a, registers *r)
#define PLAIN(name) RUN(name) { (void)r; name(a); }
#define ON_X(name) RUN(name) { name(a, r->x); }
#define ON_A(name) RUN(name) { name(a, r->a); }
#define MOVES(name) RUN(name) { r->x = name(a, r->x); }

PLAIN(driver_turn) PLAIN(answers_write) PLAIN(orders_read) PLAIN(blocks_receive) PLAIN(speech_check) PLAIN(song_stop) PLAIN(effects_stop) PLAIN(effect_stop)
PLAIN(general_step) PLAIN(general_glides) PLAIN(fade_step) PLAIN(voices_send) PLAIN(echo_voices_send) PLAIN(echo_off)
ON_A(song_start) ON_A(effect_start) ON_A(echo_prepare) ON_A(order_run)
ON_X(music_defaults) ON_X(track_defaults) ON_X(track_glides) ON_X(track_waves) ON_X(track_glide_between) ON_X(track_noise) ON_X(track_marks)
ON_X(pitch_compute) ON_X(volume_send)
MOVES(track_play) MOVES(track_steps) MOVES(track_read)
RUN(track_byte) { r->a = track_byte(a); r->y = 0; }
RUN(pattern_next) { r->x = pattern_next(a); }
RUN(track_start) { track_start(a, r->x, apu_r16(a, 0x02)); }
RUN(instrument_set) { instrument_set(a, r->x, r->a); }
RUN(track_command) { r->x = track_command(a, r->x, r->a); }
RUN(glide_to) { r->x = glide_to(a, r->x, r->a, a->ram[0x00]); }
/* L'original y remet le dernier ordre, que ses deux appelants ont gardé en $00 : le C s'en charge dans orders_read. */
RUN(speech_receive) { (void)r; speech_receive(a, false); a->ram[D_ORDER] = a->ram[0]; }
RUN(speech_receive_stop) { (void)r; speech_receive(a, true); a->ram[D_ORDER] = a->ram[0]; }
static void answer_word(registers *r, uint16_t value) { r->a = (uint8_t)value; r->y = (uint8_t)(value >> 8); }
RUN(step_to) { answer_word(r, step_to(r->a, r->y, a->ram[0x00])); r->x = a->ram[D_TRACK]; }
RUN(part_of) { answer_word(r, part_of((uint16_t)(r->y << 8 | r->a), a->ram[T_PHASE + r->x])); }

#define ROUTINE(address, name, outputs) { address, #name, run_##name, outputs }
static const routine ROUTINES[] = {
    ROUTINE(LOOP, driver_turn, ""),                /* un tour entier, jusqu'au retour en tête de boucle */
    ROUTINE(0x09B7, track_play, "x"), ROUTINE(0x09F2, track_steps, "x"), ROUTINE(0x0A31, track_read, "x"), ROUTINE(0x0C12, track_glides, ""),
    ROUTINE(0x0CA1, track_waves, ""), ROUTINE(0x0D42, track_glide_between, ""), ROUTINE(0x0D66, general_step, ""),
    ROUTINE(0x0D85, general_glides, ""), ROUTINE(0x0DBB, fade_step, ""), ROUTINE(0x0DF2, track_noise, ""), ROUTINE(0x0E05, voices_send, ""),
    ROUTINE(0x0ED1, track_marks, ""), ROUTINE(0x0FB7, track_byte, "ay"), ROUTINE(0x0FBE, step_to, "axy"), ROUTINE(0x0FE5, part_of, "ay"),
    ROUTINE(0x1019, pitch_compute, "x"), ROUTINE(0x1086, volume_send, "x"), ROUTINE(0x1117, echo_prepare, ""),
    ROUTINE(0x116A, echo_voices_send, ""), ROUTINE(0x117A, track_command, "x"), ROUTINE(0x11D9, instrument_set, "x"),
    ROUTINE(0x13FA, echo_off, ""), ROUTINE(0x1492, glide_to, "x"), ROUTINE(0x14DF, song_start, ""), ROUTINE(0x14FB, pattern_next, "x"),
    ROUTINE(0x1558, song_stop, ""), ROUTINE(0x1578, effect_start, ""), ROUTINE(0x15BD, track_start, "x"), ROUTINE(0x15DC, music_defaults, "x"),
    ROUTINE(0x1601, track_defaults, "x"), ROUTINE(0x1675, speech_check, ""), ROUTINE(0x16A6, orders_read, ""),
    ROUTINE(0x172D, answers_write, ""), ROUTINE(0x17DF, effects_stop, ""), ROUTINE(0x17F1, effect_stop, ""), ROUTINE(0x181F, order_run, ""),
    ROUTINE(0x18C7, blocks_receive, ""), ROUTINE(0x1963, speech_receive, ""), ROUTINE(0x1996, speech_receive_stop, "")
};
enum { ROUTINE_COUNT = sizeof ROUTINES / sizeof *ROUTINES, KEPT = 24, MAX_READS = 2048 };

typedef struct { machine m; registers r; } state;
typedef struct { state *kept[KEPT]; int kept_count; uint64_t calls, compared, variants, discarded, mismatches; char first[300]; } result;
static result results[ROUTINE_COUNT];

static uint16_t reads[MAX_READS];
static int read_count;

static void record(spc700 *c, uint16_t address, bool write, spc_address kind)
{
    on_access(c, address, write, kind);
    if ((address >= 0xF0 && address < 0x200 && address != D_HALF) || (address >= BOOT && address < CODE_END))
        return;                                    /* registres, pile, et tables du pilote, qui sont constantes */
    if (read_count < MAX_READS && !scratch(address))
        reads[read_count++] = address;
}

/* Une routine seule : l'original jusqu'à son retour, le C sur une copie. Rend 1 si elles s'accordent, 0 sinon, -1 si l'original se perd. */
static int compare(const routine *r, const state *from, uint64_t limit, bool recording, char *text, size_t room)
{
    static machine original, copy;
    original = from->m;
    original.strange = false;
    original.written = 0;
    cpu.a = from->r.a;
    cpu.x = from->r.x;
    cpu.y = from->r.y;
    cpu.p = 0;
    cpu.sp = 0x70;
    cpu.apu = &original.apu;
    spc_push(&cpu, SENTINEL >> 8);
    spc_push(&cpu, SENTINEL & 0xFF);
    cpu.pc = r->address;
    cpu.on_access = recording ? record : on_access;
    bool ended = run_until(&original, r->address == LOOP ? LOOP : SENTINEL, limit);
    cpu.on_access = on_access;
    if (!ended || original.strange)
        return -1;
    copy = from->m;
    copy.written = 0;
    registers out = from->r;
    r->run(&copy.apu, &out);
    int n = differences(&original, &copy, text, room);
    bool left = cpu.pc == RESTART;                 /* rend la main à la console : plus de registres à comparer */
    for (const char *o = r->outputs; *o && !left; o++) {
        uint8_t want = *o == 'a' ? cpu.a : *o == 'x' ? cpu.x : cpu.y, got = *o == 'a' ? out.a : *o == 'x' ? out.x : out.y;
        if (want != got) {
            size_t used = strlen(text);
            if (used < room)
                snprintf(text + used, room - used, " %c=%02X/%02X", *o, want, got);
            n++;
        }
    }
    return !n;
}

static void judge(int number, const state *from, uint64_t limit, bool recording, bool variant)
{
    result *out = &results[number];
    char text[300];
    int same = compare(&ROUTINES[number], from, limit, recording, text, sizeof text);
    if (same < 0) {
        out->discarded++;
        return;
    }
    *(variant ? &out->variants : &out->compared) += 1;
    if (!same && !out->mismatches++)
        snprintf(out->first, sizeof out->first, "%s%.280s", variant ? "(variante)" : "", text);
}

/* Un état modifié doit rester possible : seize pistes, huit voix, des commandes et des ordres qui existent. */
static bool possible(const routine *r, const state *s)
{
    static const uint16_t RELOADS[] = { 0x09B7, 0x09F2, 0x0A31, 0x0FBE, 0x117A, 0x1492 }; /* reprennent X dans D_TRACK */
    if ((s->m.apu.ram[D_VOICE] & 0x8F) || (strchr(r->outputs, 'x') && s->r.x >= TRACKS && r->address != 0x0FBE))
        return false;
    for (unsigned i = 0; i < sizeof RELOADS / sizeof *RELOADS; i++) {
        if (r->address == RELOADS[i] && s->m.apu.ram[D_TRACK] >= TRACKS)
            return false;
    }
    if (r->address == 0x117A && s->r.a < 0xE0)
        return false;
    return r->address != 0x181F || (s->r.a >= 0x80 && (s->r.a & 0x7F) < 0x18);
}

/* Les effets du jeu n'emploient que quelques pistes : en voici un sur une autre. */
static void track_copy(hd_apu *a, uint8_t from, uint8_t to)
{
    for (unsigned at = T_BUSY; at <= T_WAVE; at += TRACKS)
        a->ram[at + to] = a->ram[at + from];
    for (unsigned at = T_STATE; at <= T_DIRECT; at += TRACKS)
        a->ram[at + to] = a->ram[at + from];
}

static void vary_arguments(uint16_t address, state *now)
{
    uint8_t byte = (uint8_t)next_random(), *in = now->m.in;
    switch (address) {
    case LOOP:
        now->m.ticks = 1 + byte % 12;
        now->m.dsp[0x6C] = (uint8_t)next_random();
        now->m.apu.ram[D_ECHO_WAIT] = (uint8_t)(next_random() % 12);
        now->m.apu.ram[D_ECHO_START] = (uint8_t)(next_random() % 12);
        track_copy(&now->m.apu, (uint8_t)(next_random() % TRACKS), (uint8_t)(next_random() % TRACKS));
        break;
    case 0x117A: now->r.a = byte | 0xE0; break;
    case 0x181F:
        now->r.a = 0x80 | (byte & 31);
        now->m.apu.ram[D_PORTS + 2] = (uint8_t)(next_random() % 20);
        break;
    case 0x0FBE:
    case 0x0FE5:
    case 0x1492:
        now->r.a = byte;
        now->r.y = (uint8_t)next_random();
        now->m.apu.ram[0] = (uint8_t)(next_random() % 4 ? next_random() : next_random() % 4);
        break;
    case 0x14FB: {                                 /* répétition comptée, que les morceaux du jeu n'emploient pas */
        uint16_t at = apu_r16(&now->m.apu, D_PATTERN), entry = apu_r16(&now->m.apu, at);
        if (at < 0x2000 || entry < 0x100)
            break;
        apu_w16(&now->m.apu, at, 1 + byte % 4);
        apu_w16(&now->m.apu, (uint16_t)(at + 2), at + 4);
        apu_w16(&now->m.apu, (uint16_t)(at + 4), entry);
        now->m.apu.ram[D_REPEATS] = (uint8_t)(next_random() % 3);
        break;
    }
    case 0x16A6:                                   /* sans les envois, dont les données manqueraient, ni les ordres qui n'existent pas */
        for (int i = 0; i < 4; i++)
            in[i] = (uint8_t)next_random();
        if (in[0] >= 0x98 && !(in[0] == 0xF0 || in[0] == 0xF1 || in[0] == 0xFD || in[0] == 0xFE))
            in[0] = (uint8_t[]){ 0xF0, 0xF1, 0xFD, 0xFE }[in[0] & 3];
        break;
    default: break;
    }
}

static void vary(int number, int count)
{
    result *out = &results[number];
    static state now;
    for (int k = 0; k < out->kept_count; k++) {
        for (int n = 0; n < count / out->kept_count + 1; n++) {
            now = *out->kept[k];
            if (n % 16 == 0) {
                read_count = 0;
                judge(number, &now, 200000, true, false);
            }
            for (uint32_t change = 1 + next_random() % 6; change && read_count; change--) {
                uint8_t *byte = &now.m.apu.ram[reads[next_random() % (uint32_t)read_count]];
                uint32_t value = next_random();
                switch (value >> 8 & 7) {
                case 0: *byte = (uint8_t)value; break;
                case 1: *byte = value & 15; break;
                case 2: *byte ^= (uint8_t)(1 << (value & 7)); break;
                case 3: *byte = (uint8_t)(*byte + (value & 2) - 1); break;
                case 4: *byte = 0; break;
                case 5: *byte = value & 1 ? 0xE0 | (value >> 1 & 31) : 1; break;
                default: *byte = (uint8_t[]){ 0x80, 0xFF, 2, 3, 0xC8, 0xC9, 0xEF, 0xF9 }[value & 7]; break;
                }
            }
            if (next_random() % 4 == 0 && now.m.step == HOST_IDLE)
                vary_arguments(ROUTINES[number].address, &now);
            if (!possible(&ROUTINES[number], &now))
                continue;
            judge(number, &now, 200000, false, true);
        }
    }
}

/* --- Partie : ordres du S-CPU tirés au hasard */

static const uint8_t *song_data, *bank_data;
static int song;

static void send_blocks(machine *m, const uint8_t *data)
{
    m->data = data;
    m->step = HOST_READY;
    m->in[0] = 0xFF;
}

static void send_speech(machine *m, bool stop)
{
    m->in[0] = stop ? 0x99 : 0x98;
    m->in[1] = next_random() & 1 ? 0x36 : 0;
    m->number = m->in[0];
    m->data = rom + 0x8000 + next_random() % 0x10000;
    m->left = 80;
    m->to = (uint16_t)(0x3700 + next_random() % 3 * 80);
    m->step = HOST_SPEECH;
}

static void play_turn(machine *m, int turn)
{
    m->ticks = (uint8_t)(next_random() % 32 ? 2 + next_random() % 5 : next_random() % 12); /* 2 à 7 sur la console */
    if (m->step != HOST_IDLE || m->in[0] || m->in[1])
        return;
    if (turn == 2)
        send_blocks(m, bank_data);
    else if (turn == 4)
        send_blocks(m, song_data);
    else if (turn == 6)
        m->in[0] = (uint8_t)(1 + (next_random() % 4 == 0) * 0x20);
    else if (turn > 200 && next_random() % 300 == 0) {
        uint32_t kind = next_random() % 16;
        if (kind < 9) {
            m->in[1] = (uint8_t)(1 + next_random() % 111);
        } else if (kind < 11) {
            send_speech(m, kind == 10);
            if (next_random() & 1)
                m->ticks = 0;                      /* arrivée entre deux tours : reçue avec les ordres */
            return;
        } else if (kind == 11)
            m->in[1] = (uint8_t[]){ 0x80, 0x81 + 0x22, 0xFF, 0x85 }[next_random() % 4];
        else if (kind == 12)
            m->in[0] = (uint8_t)(0x40 + next_random() % 0x40);
        else if (kind == 13)
            m->in[0] = (uint8_t[]){ 0xF0, 0xF1, 0x86, 0x87, 0x81, 0x82 }[next_random() % 6];
        else if (next_random() % 8 == 0)
            m->in[0] = (uint8_t[]){ 0x80, 0x83, 0x84, 0x85, 0x01, 0x21, 0x92, 0x94, 0x95, 0x93, 0x96, 0x97, 0x88, 0x8F }[next_random() % 14];
        m->in[2] = (uint8_t)(next_random() % 20);
        m->in[3] = (uint8_t)next_random();
        if (m->in[0] >= 0x93 && m->in[0] <= 0x95)
            m->in[2] &= 3;
        if (m->in[0] == 0x97)
            m->in[3] &= 15;
    } else if (turn > 3000 && next_random() % 6000 == 0) {
        m->in[0] = 1;                              /* recommence, au cas où le morceau aurait été arrêté */
    }
}

/* --- Modes */

static void start(machine *m)
{
    static const int SHARED[] = { 0, 3, 1 };
    memset(m, 0, sizeof *m);
    m->apu.hardware = &HARDWARE;
    for (unsigned i = 0; i < 0x0800; i++)
        m->apu.ram[i] = (uint8_t)next_random();
    for (int i = 0; i < 3; i++)
        place(&m->apu, block(SHARED[i]));
}

static int swap(int turns)
{
    static machine original, copy;
    char text[400];
    start(&original);
    copy = original;
    cpu = (spc700){ .pc = BOOT, .apu = &original.apu, .executed = executed };
    if (!run_until(&original, LOOP, 200000)) {
        printf("l'original s'arrête au départ : %s en $%04X\n", cpu.error ? cpu.error : "", cpu.pc);
        return 1;
    }
    driver_start(&copy.apu);
    cpu.on_access = on_access;
    for (int turn = 0; turn < turns; turn++) {
        if (differences(&original, &copy, text, sizeof text)) {
            printf("tour %d :%s\n", turn, text);
            return 1;
        }
        play_turn(&original, turn);
        memcpy(copy.in, original.in, sizeof copy.in);
        copy.ticks = original.ticks;
        copy.step = original.step;
        copy.data = original.data;
        copy.left = original.left;
        copy.to = original.to;
        copy.number = original.number;
        if (!run_until(&original, LOOP, 20000000)) {
            printf("l'original se perd au tour %d, en $%04X\n", turn, cpu.pc);
            return 1;
        }
        driver_turn(&copy.apu);
    }
    printf("tours\t%d\t%llu\n", turns, (unsigned long long)cpu.steps);
    return 0;
}

/* Joue l'original et garde des états d'entrée de chaque routine, comparés au passage. */
static void calls(int turns, int variants, const char *only)
{
    static machine m;
    static state now;
    static int16_t index_of[0x10000];
    for (int i = 0; i < ROUTINE_COUNT; i++)
        index_of[ROUTINES[i].address] = (int16_t)(i + 1);
    start(&m);
    cpu = (spc700){ .pc = BOOT, .apu = &m.apu, .executed = executed };
    run_until(&m, LOOP, 200000);
    for (int turn = 0; turn < turns; turn++) {
        play_turn(&m, turn);
        do {
            cpu.apu = &m.apu;
            if (!spc_step(&cpu))
                exit(2);
            int i = index_of[cpu.pc] - 1;
            if (i < 0 || (only && strcmp(only, ROUTINES[i].name)))
                continue;
            result *out = &results[i];
            uint64_t rank = out->calls++;
            if (rank >= 400 && next_random() % (uint32_t)(rank / 400 + 1))
                continue;
            now.m = m;
            now.r = (registers){ cpu.a, cpu.x, cpu.y };
            if (cpu.pc == LOOP)
                now.m.ticks = (uint8_t)(1 + next_random() % 7);
            int slot = out->kept_count < KEPT ? out->kept_count++ : (int)(next_random() % (uint32_t)(rank + 1));
            if (slot < KEPT) {
                if (!out->kept[slot])
                    out->kept[slot] = allocate(sizeof now);
                *out->kept[slot] = now;
            }
            spc700 saved = cpu;
            judge(i, &now, 20000000, false, false);
            cpu = saved;
        } while (cpu.pc != LOOP);
    }
    for (int i = 0; i < ROUTINE_COUNT; i++) {
        if (only && strcmp(only, ROUTINES[i].name))
            continue;
        vary(i, variants);
        const result *out = &results[i];
        printf("%04X\t%s\t%llu\t%llu\t%llu\t%llu\t%s\n", ROUTINES[i].address, ROUTINES[i].name, (unsigned long long)out->compared,
               (unsigned long long)out->variants, (unsigned long long)out->discarded, (unsigned long long)out->mismatches, out->first);
    }
}

/* Mémoire du son et registres du générateur, tels que Mesen les relève, n'importe quand au cours d'un tour. Le générateur y écrit lui-même
 * le tampon d'écho et l'état de ses voix dans quelques registres ; la pile et les registres $F0-$FF ne sont pas comparés non plus. */
typedef struct { uint8_t ram[0x10000], dsp[128]; } capture;

static uint16_t written[8];
static int written_count;

static void note_write(spc700 *c, uint16_t address, bool write, spc_address kind)
{
    (void)c;
    (void)kind;
    if (write && written_count < 8)
        written[written_count++] = address;
}

static bool captured(const capture *want, unsigned at)
{
    unsigned echo = want->dsp[0x6D] << 8, size = want->dsp[0x7D] & 15 ? (want->dsp[0x7D] & 15u) * 0x800 : 4;
    return !(at >= 0xF0 && at <= STACK_LAST) && !(at >= echo && at < echo + size) && at < 0xFF00;
}

static bool same_registers(const capture *want, const machine *m)
{
    for (unsigned reg = 0; reg < 128; reg++) {
        bool own = (reg & 15) == 8 || (reg & 15) == 9 || reg == 0x7C || reg == 0x4C; /* niveaux, fins d'échantillon, attaques */
        if (!own && want->dsp[reg] != m->dsp[reg])
            return false;
    }
    return true;
}

/* Instructions jouées avant de passer par l'état relevé, ou 0 ; `best` : plus petit nombre d'écarts en mémoire. */
static uint64_t meets(machine *m, const capture *from, const capture *want, uint64_t cycles, int *best)
{
    static uint8_t wrong[0x10000];
    int count = 0;
    memset(m, 0, sizeof *m);
    m->apu.hardware = &HARDWARE;
    m->clock = &cpu;
    memcpy(m->apu.ram, from->ram, sizeof from->ram);
    memcpy(m->dsp, from->dsp, sizeof from->dsp);
    cpu = (spc700){ .pc = BOOT, .apu = &m->apu, .on_access = note_write };
    for (unsigned at = 0; at < 0x10000; at++)
        count += wrong[at] = captured(want, at) && want->ram[at] != from->ram[at];
    while (cpu.cycles < cycles) {
        written_count = 0;
        if (!spc_step(&cpu))
            return 0;
        for (int i = 0; i < written_count; i++) {
            uint16_t at = written[i];
            uint8_t now = captured(want, at) && want->ram[at] != m->apu.ram[at];
            count += now - wrong[at];
            wrong[at] = now;
        }
        if (count < *best)
            *best = count;
        if (!count && same_registers(want, m))
            return cpu.steps;
    }
    return 0;
}

/* Parti de la même image que Mesen, l'interpréteur passe-t-il exactement par l'état que Mesen relève plus tard ? */
static int follow(const char *image, const char *later, int milliseconds)
{
    static machine m;
    size_t size, later_size;
    const capture *from = (const capture *)(const void *)load(image, &size);
    const capture *want = (const capture *)(const void *)load(later, &later_size);
    int best = 1 << 30;
    if (size != sizeof *from || later_size != sizeof *want) {
        fputs("relevé de taille inattendue\n", stderr);
        return 2;
    }
    uint64_t steps = meets(&m, from, want, (uint64_t)milliseconds * 1024, &best);
    printf("suite\t%llu\t%d\n", (unsigned long long)steps, steps ? 0 : best);
    return !steps;
}

static int number_of(const char *text) { return (int)strtol(text, NULL, 10); }

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "list")) {
        for (int i = 0; i < ROUTINE_COUNT; i++)
            printf("%04X\t%s\n", ROUTINES[i].address, ROUTINES[i].name);
        return 0;
    }
    if (argc == 5 && !strcmp(argv[1], "follow"))
        return follow(argv[2], argv[3], number_of(argv[4]));
    bool swapping = argc == 6 && !strcmp(argv[1], "swap"), calling = argc >= 7 && !strcmp(argv[1], "calls");
    if (!swapping && !calling) {
        fputs("usage : spc_check swap|calls ROM MORCEAU GRAINE TOURS [VARIANTES [NOM]], ou follow IMAGE RELEVÉ MILLISECONDES\n", stderr);
        return 2;
    }
    rom = load(argv[2], &rom_size);
    song = number_of(argv[3]);
    song_data = song_block(song);
    bank_data = song_bank(song);
    random_state = 0x9E3779B97F4A7C15u * (uint64_t)(number_of(argv[4]) * 64 + song + 1);
    int failed = 0;
    if (swapping)
        failed = swap(number_of(argv[5]));
    else
        calls(number_of(argv[5]), number_of(argv[6]), argc > 7 ? argv[7] : NULL);
    fputs("code", stdout);
    for (unsigned at = BOOT; at < CODE_END; at++)
        if (executed[at])
            printf(" %X", at);
    putchar('\n');
    return failed;
}
