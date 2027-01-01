#include "processor.h"
#include "driver.h"

#include <string.h>

enum { TIMER_STAGE = 128, TIMER_PERIOD = 16 * TIMER_STAGE };   /* cycles ; le pilote règle toujours le minuteur à 16 */
enum { CONTROL_TIMER = 0x01, CONTROL_CLEAR_LOW = 0x10, CONTROL_CLEAR_HIGH = 0x20, CONTROL_START = 0x80 };
enum { START_CYCLES = 2390 };                      /* mesurés avant l'annonce du programme de démarrage, qui efface d'abord 240 octets */

static void dsp_run(hd_processor *s, uint64_t until)
{
    while (s->dsp_time < until) {
        int16_t sample[2];
        s->dsp_time++;
        if (!dsp_step(&s->dsp, sample))
            continue;
        memcpy(s->queue[s->made++ % SOUND_QUEUE], sample, sizeof sample);
        if (s->made - s->taken > SOUND_QUEUE)      /* personne ne les prend : les plus anciens sont perdus */
            s->taken++;
    }
}

static uint64_t work_time(const hd_processor *s) { return s->time + s->apu.cycles; }

static uint8_t register_read(hd_apu *a, uint8_t reg)
{
    hd_processor *s = (hd_processor *)a;
    if (reg >= APU_PORT_0 && reg <= APU_PORT_3)
        return s->in[reg - APU_PORT_0];
    if (reg == APU_DSP_VALUE) {
        dsp_run(s, work_time(s));
        return dsp_get(&s->dsp, s->dsp_register);
    }
    if (reg == APU_TICKS && s->timer_on) {
        uint64_t periods = (work_time(s) - s->timer_start) / TIMER_PERIOD, ticks = periods - s->periods;
        s->periods = periods;
        return ticks & 15;
    }
    return 0;
}

static void register_write(hd_apu *a, uint8_t reg, uint8_t value)
{
    hd_processor *s = (hd_processor *)a;
    switch (reg) {
    case APU_DSP_REGISTER: s->dsp_register = value; break;
    case APU_DSP_VALUE:
        dsp_run(s, work_time(s));
        dsp_set(&s->dsp, s->dsp_register, value);
        break;
    case APU_CONTROL:
        if (value & CONTROL_CLEAR_LOW)
            s->in[0] = s->in[1] = 0;
        if (value & CONTROL_CLEAR_HIGH)
            s->in[2] = s->in[3] = 0;
        if (value & CONTROL_TIMER && !s->timer_on) {
            s->timer_start = work_time(s) / TIMER_STAGE * TIMER_STAGE;  /* le premier étage tourne sans arrêt */
            s->periods = 0;
        }
        s->timer_on = value & CONTROL_TIMER;
        s->starting |= (value & CONTROL_START) != 0;
        break;
    case APU_PORT_0: case APU_PORT_1: case APU_PORT_2: case APU_PORT_3:
        if (s->change_count < sizeof s->changes / sizeof *s->changes)
            s->changes[s->change_count++] = (port_change){ work_time(s), (uint8_t)(reg - APU_PORT_0), value };
        break;
    default: break;
    }
}

static const hd_apu_hardware HARDWARE = { register_read, register_write };

static void changes_arrive(hd_processor *s, uint64_t now)
{
    uint8_t kept = 0;
    for (uint8_t i = 0; i < s->change_count; i++) {
        if (s->changes[i].at <= now)
            s->out[s->changes[i].port] = s->changes[i].value;
        else
            s->changes[kept++] = s->changes[i];
    }
    s->change_count = kept;
}

static void start_wait(hd_processor *s)
{
    s->starting = true;
    s->apu.cycles = START_CYCLES;
    s->apu.stage = 0;
    blocks_wait(&s->apu);
    s->time += s->apu.cycles;
}

void processor_init(hd_processor *s)
{
    memset(s, 0, sizeof *s);
    s->apu.hardware = &HARDWARE;
    dsp_init(&s->dsp, s->apu.ram);
    start_wait(s);
}

/* Le programme de démarrage reçoit des blocs comme le pilote, puis saute à l'adresse du dernier. Le jeu n'en envoie qu'un : le pilote. */
static void work(hd_processor *s)
{
    s->apu.cycles = 0;
    if (s->starting) {
        if (!blocks_step(&s->apu, 0)) {
            s->starting = false;
            driver_start(&s->apu);
        }
        s->time += s->apu.cycles;
        return;
    }
    driver_step(&s->apu);
    s->time += s->apu.cycles;
    if (s->starting)
        start_wait(s);
}

void processor_run(hd_processor *s, uint64_t until)
{
    while (s->time <= until) {
        changes_arrive(s, s->time);
        work(s);
    }
    changes_arrive(s, until);
}

void processor_write(hd_processor *s, uint64_t now, unsigned port, uint8_t value)
{
    processor_run(s, now);
    s->in[port & 3] = value;
}

uint8_t processor_read(hd_processor *s, uint64_t now, unsigned port)
{
    processor_run(s, now);
    return s->out[port & 3];
}

bool processor_receives(const hd_processor *s) { return blocks_expected(&s->apu); }
bool processor_listens(const hd_processor *s) { return speech_expected(&s->apu); }

uint32_t processor_samples(hd_processor *s, uint64_t until, int16_t (*out)[2], uint32_t room)
{
    processor_run(s, until);
    dsp_run(s, until);
    uint32_t count = 0;
    /* Au cycle `until`, until / 32 échantillons environ sont prêts ; les suivants, calculés d'avance, attendent. */
    for (uint64_t due = until / DSP_STEPS; count < room && s->taken != s->made && s->taken < due; count++)
        memcpy(out[count], s->queue[s->taken++ % SOUND_QUEUE], sizeof out[count]);
    return count;
}
