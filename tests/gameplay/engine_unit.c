/* Cœur du moteur, sans la ROM : refus d'une autre ROM, durées estimées, dialogue avec le processeur sonore. */
#include "engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)

static void test_unknown_rom_is_refused(void)
{
    enum { SIZE = 0x300000 };
    uint8_t *rom = calloc(1, SIZE);
    hd_engine *e = malloc(sizeof *e);
    CHECK(rom && e);
    if (rom && e) {
        CHECK(engine_init(e, rom, SIZE) == ENGINE_BAD_ROM);
        CHECK(engine_init(e, rom, 1) == ENGINE_BAD_ROM);
    }
    free(rom);
    free(e);
}

static void test_durations(void)
{
    engine_work work = { .dma = { 1000, 0 } };
    CHECK(work_clocks(&work, false) == 8000);
    work.main[0] = 300;                            /* 100 octets copiés, 200 lus en plus */
    work.main[1] = 100;
    int32_t once = work_clocks(&work, false);
    CHECK(once > 8000);
    work.main[1] = 400;                            /* plus d'écritures que de lectures : jamais de durée négative */
    CHECK(work_clocks(&work, false) > 8000);
    CHECK(work_clocks(&(engine_work){ .main = { 0xFFFFFFFF, 0 } }, true) == INT32_MAX);
    CHECK(mode_draws_random(1) && !mode_draws_random(4));
}

/* Attend une valeur dans un port, comme le jeu ; rend l'instant, ou 0 si elle ne vient pas en un dixième de seconde. */
static uint64_t wait_for(hd_processor *s, uint64_t now, unsigned port, uint8_t value)
{
    for (uint64_t end = now + 102400; now < end; now += 2) {
        if (processor_read(s, now, port) == value)
            return now;
    }
    return 0;
}

static uint64_t byte_send(hd_processor *s, uint64_t now, uint8_t data, uint8_t number)
{
    processor_write(s, now, 1, data);
    processor_write(s, now, 0, number);
    return wait_for(s, now, 0, number);
}

/* Démarrage, envoi d'un bloc, ordre, puis envoi d'un second bloc par le pilote : le protocole de $00:D914. */
static void test_sound_dialogue(void)
{
    hd_processor *s = malloc(sizeof *s);
    CHECK(s);
    if (!s)
        return;
    processor_init(s);
    uint64_t now = wait_for(s, 0, 0, 0xAA);
    CHECK(now && processor_read(s, now + 8, 1) == 0xBB);
    for (int round = 0; round < 2; round++) {
        processor_write(s, now, 2, 0x00);
        processor_write(s, now, 3, 0x30);          /* deux octets en $3000 */
        now = byte_send(s, now, 1, 0xCC);
        uint64_t first = now = byte_send(s, now, 0x12, 0);
        now = byte_send(s, now, (uint8_t)(0x34 + round), 1);
        CHECK(now > first && now - first < 40);    /* 25 cycles par octet sur la console */
        now = byte_send(s, now, 0, 4);             /* un numéro en avance, et plus rien à envoyer */
        CHECK(now && s->apu.ram[0x3000] == 0x12 && s->apu.ram[0x3001] == 0x34 + round);
        now += 40000;                              /* le pilote démarre, ou reprend */
        CHECK(processor_read(s, now, 3) == 0);
        if (round)
            break;
        processor_write(s, now, 0, 0x87);          /* ordre : mono */
        now = wait_for(s, now, 2, 0x87);
        CHECK(now && s->apu.ram[0x49] == 1);
        processor_write(s, now + 20000, 0, 0xFF);
        now = wait_for(s, now + 20000, 0, 0xAA);
        CHECK(now);
    }
    int16_t out[600][2];
    uint32_t before = processor_samples(s, now, out, 600);
    CHECK(before == 600);                          /* le reste attend */
    while (processor_samples(s, now, out, 600)) {
    }
    CHECK(processor_samples(s, now + 3200, out, 600) == 100);
    free(s);
}

/* Minuteur : périodes de 2 048 cycles, comptées sur quatre bits et remises à zéro par la lecture. Ports effacés par moitié. */
static void test_sound_registers(void)
{
    hd_processor *s = malloc(sizeof *s);
    CHECK(s);
    if (!s)
        return;
    processor_init(s);
    const hd_apu_hardware *h = s->apu.hardware;
    h->write(&s->apu, APU_CONTROL, 1);
    h->read(&s->apu, APU_TICKS);
    s->time += 5 * 2048;
    CHECK(h->read(&s->apu, APU_TICKS) == 5);
    CHECK(h->read(&s->apu, APU_TICKS) == 0);
    s->time += 20 * 2048;
    CHECK(h->read(&s->apu, APU_TICKS) == 4);
    CHECK(h->read(&s->apu, APU_TICKS) == 0);
    memset(s->in, 7, sizeof s->in);
    h->write(&s->apu, APU_CONTROL, 0x11);
    CHECK(!s->in[0] && !s->in[1] && s->in[2] == 7 && s->in[3] == 7);
    h->write(&s->apu, APU_CONTROL, 0x21);
    CHECK(!s->in[2] && !s->in[3]);
    free(s);
}

int main(void)
{
    test_unknown_rom_is_refused();
    test_durations();
    test_sound_dialogue();
    test_sound_registers();
    printf(failures ? "%d échecs\n" : "moteur : tout est juste\n", failures);
    return failures != 0;
}
