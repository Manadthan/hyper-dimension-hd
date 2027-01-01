#include "dsp.h"

#include <math.h>
#include <string.h>

/* Registres communs ; ceux d'une voix sont en 16 × voix + 0 à 9. */
enum { MVOL = 0x0C, EVOL = 0x2C, KON = 0x4C, FLG = 0x6C, ENDX = 0x7C, EFB = 0x0D, PMON = 0x2D, NON = 0x3D, EON = 0x4D, DIR = 0x5D, ESA = 0x6D,
       EDL = 0x7D, KOFF = 0x5C, FIR = 0x0F };
enum { V_VOLUME = 0, V_PITCH = 2, V_SOURCE = 4, V_ADSR_1, V_ADSR_2, V_GAIN, V_ENVX, V_OUTX };
enum { FLAG_RESET = 0x80, FLAG_MUTE = 0x40, FLAG_NO_ECHO_WRITE = 0x20 };
enum { RELEASE, ATTACK, DECAY, SUSTAIN };
enum { START_DELAY = 5, COUNTER_RANGE = 30720 };

static int32_t clamp16(int32_t v) { return v < INT16_MIN ? INT16_MIN : v > INT16_MAX ? INT16_MAX : v; }
static int32_t scaled(int32_t v, uint8_t by) { return (v * (int8_t)by) >> 7; }
static uint16_t ram_word(const hd_dsp *d, uint16_t at) { return (uint16_t)(d->ram[at] | d->ram[(uint16_t)(at + 1)] << 8); }

/* La table de la puce suit cette formule au point près, comparée à celle de Mesen ; la calculer évite de la recopier. Chaque groupe de
 * quatre poids a pour somme 2 048. */
static void gauss_fill(int16_t table[512])
{
    const double pi = 3.14159265358979323846;
    double raw[512];
    for (int i = 0; i < 512; i++) {
        double k = i + 0.5, bell = (cos(pi * k * 2 / 1023) - 1) * 0.5 + (cos(pi * k * 4 / 1023) - 1) * 0.08 + 1;
        raw[511 - i] = sin(pi * k * 1.28 / 1024) * bell / k;
    }
    for (int i = 0; i < 128; i++) {
        const int group[4] = { i, 255 - i, 256 + i, 511 - i };
        double scale = 2048 / (raw[group[0]] + raw[group[1]] + raw[group[2]] + raw[group[3]]);
        for (int k = 0; k < 4; k++)
            table[group[k]] = (int16_t)(raw[group[k]] * scale + 0.5);
    }
}

void dsp_init(hd_dsp *d, uint8_t *ram)
{
    memset(d, 0, sizeof *d);
    d->ram = ram;
    d->registers[FLG] = FLAG_RESET | FLAG_MUTE | FLAG_NO_ECHO_WRITE;
    d->noise = 0x4000;
    d->second = true;
    gauss_fill(d->gauss);
}

uint8_t dsp_get(const hd_dsp *d, uint8_t reg) { return d->registers[reg & 0x7F]; }

void dsp_set(hd_dsp *d, uint8_t reg, uint8_t value)
{
    if (reg >= 0x80)
        return;
    d->registers[reg] = value;
    if ((reg & 15) == V_ENVX) {
        d->envelope_out = value;
    } else if ((reg & 15) == V_OUTX) {
        d->sample_out = value;
    } else if (reg == KON) {
        d->keys_asked = value;
    } else if (reg == ENDX) {                      /* toute écriture efface */
        d->ended = 0;
        d->registers[ENDX] = 0;
    }
}

/* Cadences communes aux enveloppes et au bruit : un compteur unique, comparé à 31 périodes. */
static bool counter_due(const hd_dsp *d, unsigned rate)
{
    static const uint16_t PERIODS[32] = { 0, 2048, 1536, 1280, 1024, 768, 640, 512, 384, 320, 256, 192, 160, 128, 96, 80,
                                          64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1 };
    static const uint16_t OFFSETS[3] = { 536, 0, 1040 };
    if (!rate)
        return false;
    return (d->counter + (rate < 30 ? OFFSETS[rate % 3] : 0)) % PERIODS[rate] == 0;
}

/* --- Une voix */

/* Quatre valeurs de plus, tirées de deux octets. Chacune corrige une prédiction faite des deux précédentes. */
static void block_decode(hd_dsp *d, dsp_voice *v)
{
    unsigned bits = (unsigned)d->data << 8 | d->ram[(uint16_t)(v->block + v->offset + 1)];
    int shift = d->header >> 4, filter = d->header >> 2 & 3;
    for (int i = 0; i < 4; i++, bits <<= 4) {
        int32_t value = (int32_t)((bits >> 12 & 15) ^ 8) - 8;
        value = shift < 13 ? (value * (1 << shift)) >> 1 : value < 0 ? -2048 : 0;
        int32_t last = v->samples[(v->first + i + 11) % 12], before = v->samples[(v->first + i + 10) % 12] >> 1;
        switch (filter) {
        case 1: value += (last >> 1) + (-last >> 5); break;
        case 2: value += last - before + (before >> 4) + ((last * -3) >> 6); break;
        case 3: value += last - before + ((last * -13) >> 7) + ((before * 3) >> 4); break;
        default: break;
        }
        v->samples[v->first + i] = (int16_t)(clamp16(value) * 2);
    }
    v->first = (uint8_t)((v->first + 4) % 12);
}

static int32_t interpolate(const hd_dsp *d, const dsp_voice *v)
{
    unsigned fine = (unsigned)v->position >> 4 & 0xFF, at = ((unsigned)v->position >> 12) + v->first;
    int32_t out = (d->gauss[255 - fine] * v->samples[at % 12]) >> 11;
    out += (d->gauss[511 - fine] * v->samples[(at + 1) % 12]) >> 11;
    out += (d->gauss[256 + fine] * v->samples[(at + 2) % 12]) >> 11;
    out = (int16_t)out;                            /* seules les trois premières peuvent déborder */
    out += (d->gauss[fine] * v->samples[(at + 3) % 12]) >> 11;
    return clamp16(out) & ~1;
}

static void envelope_step(const hd_dsp *d, dsp_voice *v, const uint8_t *r)
{
    int32_t level = v->envelope;
    if (v->phase == RELEASE) {
        v->envelope = level < 8 ? 0 : level - 8;
        return;
    }
    unsigned rate, setting;
    if (d->adsr_1 & 0x80) {
        setting = r[V_ADSR_2];
        if (v->phase == ATTACK) {
            rate = (d->adsr_1 & 15u) * 2 + 1;
            level += rate < 31 ? 32 : 1024;
        } else {
            level--;
            level -= level >> 8;
            rate = v->phase == DECAY ? (d->adsr_1 >> 3 & 14u) + 16 : setting & 31;
        }
    } else {
        setting = r[V_GAIN];
        rate = setting & 31;
        switch (setting >> 5) {
        case 4: level -= 32; break;
        case 5: level--; level -= level >> 8; break;
        case 6: level += 32; break;
        case 7: level += (uint32_t)v->envelope_before >= 0x600 ? 8 : 32; break;
        default: level = (int32_t)setting * 16; rate = 31; break;
        }
    }
    if (v->phase == DECAY && level >> 8 == (int32_t)(setting >> 5))
        v->phase = SUSTAIN;
    v->envelope_before = level;
    if (level < 0 || level > 0x7FF) {
        level = level < 0 ? 0 : 0x7FF;
        if (v->phase == ATTACK)
            v->phase = DECAY;
    }
    if (counter_due(d, rate))
        v->envelope = level;
}

static void voice_sound(hd_dsp *d, dsp_voice *v, const uint8_t *r, uint8_t bit)
{
    if (d->modulated & bit)                        /* d->output : la voix précédente */
        d->pitch += ((d->output >> 5) * d->pitch) >> 10;
    if (v->delay) {
        if (v->delay == START_DELAY) {
            v->block = d->block_next;
            v->offset = 1;
            v->first = 0;
            d->header = 0;
        }
        v->envelope = v->envelope_before = 0;
        v->position = --v->delay & 3 ? 0x4000 : 0; /* décode un bloc de quatre à chacun des trois échantillons suivants */
        d->pitch = 0;
    }
    int32_t value = d->noisy & bit ? (int16_t)(d->noise * 2) : interpolate(d, v);
    d->output = ((value * v->envelope) >> 11) & ~1;
    v->envelope_read = (uint8_t)(v->envelope >> 4);
    if (d->registers[FLG] & FLAG_RESET || (d->header & 3) == 1) { /* dernier bloc d'un échantillon qui ne boucle pas */
        v->phase = RELEASE;
        v->envelope = 0;
    }
    if (d->second) {
        if (d->keys_off & bit)
            v->phase = RELEASE;
        if (d->keys_on & bit) {
            v->delay = START_DELAY;
            v->phase = ATTACK;
        }
    }
    if (!v->delay)
        envelope_step(d, v, r);
}

static void voice_mix(hd_dsp *d, const uint8_t *r, uint8_t bit, int side)
{
    int32_t value = scaled(d->output, r[V_VOLUME + side]);
    d->main[side] = clamp16(d->main[side] + value);
    if (d->echoed & bit)
        d->echo[side] = clamp16(d->echo[side] + value);
}

static void voice_advance(hd_dsp *d, dsp_voice *v, uint8_t bit)
{
    d->looped = 0;
    if (v->position >= 0x4000) {
        block_decode(d, v);
        v->offset = (uint8_t)(v->offset + 2);
        if (v->offset >= 9) {
            v->block = (uint16_t)(v->block + 9);
            if (d->header & 1) {
                v->block = d->block_next;
                d->looped = bit;
            }
            v->offset = 1;
        }
    }
    v->position = (v->position & 0x3FFF) + d->pitch;
    if (v->position > 0x7FFF)
        v->position = 0x7FFF;
}

/* Étapes d'une voix. La troisième se fait en trois temps pour la première voix. */
enum { PITCH_HIGH = 10, BLOCK_READ, SOUND };

static void voice_step(hd_dsp *d, unsigned index, unsigned stage)
{
    dsp_voice *v = &d->voices[index];
    uint8_t *r = &d->registers[16 * index], bit = (uint8_t)(1 << index);
    switch (stage) {
    case 1:
        d->entry = (uint16_t)(d->directory * 0x100 + d->source * 4);
        d->source = r[V_SOURCE];
        break;
    case 2:
        d->block_next = ram_word(d, (uint16_t)(d->entry + (v->delay ? 0 : 2)));
        d->adsr_1 = r[V_ADSR_1];
        d->pitch = r[V_PITCH];
        break;
    case 3:
        voice_step(d, index, PITCH_HIGH);
        voice_step(d, index, BLOCK_READ);
        voice_step(d, index, SOUND);
        break;
    case PITCH_HIGH: d->pitch += (r[V_PITCH + 1] & 0x3F) << 8; break;
    case BLOCK_READ:
        d->data = d->ram[(uint16_t)(v->block + v->offset)];
        d->header = d->ram[v->block];
        break;
    case SOUND: voice_sound(d, v, r, bit); break;
    case 4:
        voice_advance(d, v, bit);
        voice_mix(d, r, bit, 0);
        break;
    case 5:
        voice_mix(d, r, bit, 1);
        d->ended = d->registers[ENDX] | d->looped;
        if (v->delay == START_DELAY)
            d->ended &= (uint8_t)~bit;
        break;
    case 6: d->sample_out = (uint8_t)(d->output >> 8); break;
    case 7:
        d->registers[ENDX] = d->ended;
        d->envelope_out = v->envelope_read;
        break;
    case 8: r[V_OUTX] = d->sample_out; break;
    case 9: r[V_ENVX] = d->envelope_out; break;
    default: break;
    }
}

/* Étape de la voix au pas donné, 0 : aucune. Chaque voix suit la précédente à trois pas ; la première étape, et le début de la première
 * voix, s'écartent de cette règle. */
static unsigned stage_at(unsigned index, unsigned step)
{
    static const uint8_t FIRST_STAGE[DSP_VOICES] = { 17, 20, 31, 2, 5, 8, 11, 14 };
    if (step == FIRST_STAGE[index])
        return 1;
    if (index == 0) {
        switch (step) {
        case 21: return 2;
        case 22: return PITCH_HIGH;
        case 25: return BLOCK_READ;
        case 30: return SOUND;
        case 31: return 4;
        default: return step < 5 ? step + 5 : 0;
        }
    }
    unsigned stage = step + 5 - 3 * index;         /* négatif : très grand */
    return stage >= 2 && stage <= 9 ? stage : 0;
}

/* --- Écho, sortie et horloge commune, du pas 22 au pas 30 */

static void echo_read(hd_dsp *d, int side)
{
    d->history[d->history_at][side] = (int16_t)((int16_t)ram_word(d, (uint16_t)(d->echo_at + 2 * side)) >> 1);
}

static int32_t filter_tap(const hd_dsp *d, unsigned tap, int side)
{
    return (d->history[(d->history_at + 1 + tap) & 7][side] * (int8_t)d->registers[FIR + 16 * tap]) >> 6;
}

static void filter_add(hd_dsp *d, unsigned from, unsigned to)
{
    for (int side = 0; side < 2; side++)
        for (unsigned tap = from; tap <= to; tap++)
            d->echo_in[side] += filter_tap(d, tap, side);
}

static int32_t side_output(const hd_dsp *d, int side)
{
    return clamp16((int16_t)scaled(d->main[side], d->registers[MVOL + 16 * side])
                   + (int16_t)scaled(d->echo_in[side], d->registers[EVOL + 16 * side]));
}

static void echo_write(hd_dsp *d, int side)
{
    if (!(d->echo_flags & FLAG_NO_ECHO_WRITE)) {
        uint16_t at = (uint16_t)(d->echo_at + 2 * side);
        d->ram[at] = (uint8_t)d->echo[side];
        d->ram[(uint16_t)(at + 1)] = (uint8_t)(d->echo[side] >> 8);
    }
    d->echo[side] = 0;
}

static void common_step(hd_dsp *d, unsigned step, int16_t out[2])
{
    const uint8_t *r = d->registers;
    switch (step) {
    case 22:
        d->history_at = (d->history_at + 1) & 7;
        d->echo_at = (uint16_t)(d->echo_page * 0x100 + d->echo_offset);
        echo_read(d, 0);
        d->echo_in[0] = d->echo_in[1] = 0;
        filter_add(d, 0, 0);
        break;
    case 23:
        filter_add(d, 1, 2);
        echo_read(d, 1);
        break;
    case 24: filter_add(d, 3, 5); break;
    case 25:
        filter_add(d, 6, 6);
        for (int side = 0; side < 2; side++)       /* les sept premiers débordent, le dernier sature */
            d->echo_in[side] = clamp16((int16_t)d->echo_in[side] + (int16_t)filter_tap(d, 7, side)) & ~1;
        break;
    case 26:
        d->sound_left = side_output(d, 0);
        for (int side = 0; side < 2; side++)
            d->echo[side] = clamp16(d->echo[side] + (int16_t)scaled(d->echo_in[side], r[EFB])) & ~1;
        break;
    case 27:
        out[0] = r[FLG] & FLAG_MUTE ? 0 : (int16_t)d->sound_left;
        out[1] = r[FLG] & FLAG_MUTE ? 0 : (int16_t)side_output(d, 1);
        d->main[0] = d->main[1] = 0;
        d->modulated = r[PMON] & 0xFE;
        break;
    case 28:
        d->noisy = r[NON];
        d->echoed = r[EON];
        d->directory = r[DIR];
        d->echo_flags = r[FLG];
        break;
    case 29:
        d->second = !d->second;
        if (d->second)
            d->keys_asked &= (uint8_t)~d->keys_on;
        d->echo_page = r[ESA];
        if (!d->echo_offset)
            d->echo_length = (uint16_t)((r[EDL] & 15) * 0x800);
        d->echo_offset = (uint16_t)(d->echo_offset + 4);
        if (d->echo_offset >= d->echo_length)
            d->echo_offset = 0;
        echo_write(d, 0);
        d->echo_flags = r[FLG];
        break;
    case 30:
        if (d->second) {
            d->keys_on = d->keys_asked;
            d->keys_off = r[KOFF];
        }
        d->counter = d->counter ? d->counter - 1 : COUNTER_RANGE - 1;
        if (counter_due(d, r[FLG] & 31))
            d->noise = ((d->noise << 13 ^ d->noise << 14) & 0x4000) ^ d->noise >> 1;
        break;
    default: break;
    }
}

bool dsp_step(hd_dsp *d, int16_t out[2])
{
    unsigned step = d->step;
    if (step >= 22 && step <= 30)
        common_step(d, step, out);
    for (unsigned i = 0; i < DSP_VOICES; i++) {
        unsigned stage = stage_at(i, step);
        if (stage)
            voice_step(d, i, stage);
    }
    if (step == 30)
        echo_write(d, 1);
    d->step = (step + 1) % DSP_STEPS;
    return step == 27;
}
