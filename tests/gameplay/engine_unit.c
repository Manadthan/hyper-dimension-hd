/* Cœur du moteur, sans la ROM : refus d'une autre ROM, durées estimées, processeur sonore muet. */
#include "engine.h"
#include "mute.h"

#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)

static void test_unknown_rom_is_refused(void)
{
    enum { SIZE = 0x300000 };
    uint8_t *rom = calloc(1, SIZE);
    hd_engine *e = malloc(sizeof *e);
    mute_sound mute;
    engine_sound sound = mute_init(&mute);
    CHECK(rom && e);
    if (rom && e) {
        CHECK(engine_init(e, rom, SIZE, &sound) == ENGINE_BAD_ROM);
        CHECK(engine_init(e, rom, 1, &sound) == ENGINE_BAD_ROM);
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

static void test_mute_sound_answers(void)
{
    mute_sound mute;
    engine_sound s = mute_init(&mute);
    CHECK(s.read(s.context, 0) == 0xAA && s.read(s.context, 1) == 0xBB);
    s.write(s.context, 1, 1);                      /* un bloc d'un octet, puis la fin */
    s.write(s.context, 0, 0xCC);
    CHECK(s.read(s.context, 0) == 0xCC);
    s.write(s.context, 1, 0x12);
    s.write(s.context, 0, 0);
    CHECK(s.read(s.context, 0) == 0);
    s.write(s.context, 1, 0);
    s.write(s.context, 0, 2);
    s.write(s.context, 0, 0x83);                   /* un ordre : il est aussitôt reçu */
    CHECK(s.read(s.context, 2) == 0x83 && s.read(s.context, 3) == 0);
    s.write(s.context, 0, 0xFF);
    CHECK(s.read(s.context, 0) == 0xAA);
}

int main(void)
{
    test_unknown_rom_is_refused();
    test_durations();
    test_mute_sound_answers();
    printf(failures ? "%d échecs\n" : "moteur : tout est juste\n", failures);
    return failures != 0;
}
