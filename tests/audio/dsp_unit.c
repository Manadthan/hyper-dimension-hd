/* Générateur de son sur des échantillons fabriqués. Les nombres attendus se calculent à la main. */
#include "dsp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)

static uint8_t ram[0x10000];
static hd_dsp d;
static int16_t out[2];

enum { SAMPLE = 0x1000, ECHO = 0x8000 };

static void play(int samples)
{
    while (samples > 0)
        samples -= dsp_step(&d, out);
}

static bool about(int value, int wanted) { return abs(value - wanted) <= 1 + abs(wanted) / 200; }

/* Un échantillon constant, en deux blocs : 32 fois la valeur 4, décalée de 12 : 16 384. `flags`, pour le
 * second : 1 dernier bloc, 2 il recommence. Un dernier bloc sans reprise n'est pas joué : la voix se tait dès qu'elle le lit. */
static void begin(uint8_t flags)
{
    memset(ram, 0, sizeof ram);
    ram[0x0200] = 0;                               /* répertoire, échantillon 0 : début et reprise */
    ram[0x0201] = ram[0x0203] = SAMPLE >> 8;
    memset(ram + SAMPLE, 0x44, 18);
    ram[SAMPLE] = 0xC0;
    ram[SAMPLE + 9] = (uint8_t)(0xC0 | flags);
    dsp_init(&d, ram);
    const uint8_t SETTINGS[][2] = { { 0x6C, 0x20 }, { 0x5D, 0x02 }, { 0x0C, 127 }, { 0x1C, 127 }, { 0x00, 127 }, { 0x01, 0x81 }, { 0x03, 0x10 },
                                    { 0x07, 127 }, { 0x6D, ECHO >> 8 }, { 0x4C, 1 } };
    for (unsigned i = 0; i < sizeof SETTINGS / sizeof *SETTINGS; i++)
        dsp_set(&d, SETTINGS[i][0], SETTINGS[i][1]);
}

static void test_steady_note(void)
{
    begin(3);
    play(3);
    CHECK(!out[0] && !out[1]);                     /* une note n'attaque qu'après quelques échantillons */
    play(40);
    int level = 16384 * 2032 / 2048;               /* enveloppe fixe : 127 × 16 */
    CHECK(about(out[0], level * 127 / 128 * 127 / 128));
    CHECK(about(out[1], -level * 127 / 128 * 127 / 128));
    CHECK(dsp_get(&d, 0x08) == 127 && dsp_get(&d, 0x09) == level >> 8);
    CHECK(dsp_get(&d, 0x7C) == 1);                 /* le bloc, marqué dernier, a été joué */
    dsp_set(&d, 0x6C, 0x60);
    play(2);
    CHECK(!out[0]);                                /* silence général */
}

static void test_ends(void)
{
    begin(1);                                      /* dernier bloc, sans reprise */
    play(60);
    CHECK(!out[0] && !dsp_get(&d, 0x08));
    begin(3);
    play(60);
    dsp_set(&d, 0x5C, 1);
    play(130);                                     /* 8 de moins par échantillon, à partir de 2 032 */
    CHECK(dsp_get(&d, 0x08) > 50 && dsp_get(&d, 0x08) < 70);
    play(140);
    CHECK(!dsp_get(&d, 0x08) && !out[0]);
}

static void test_envelope_rates(void)
{
    begin(3);
    dsp_set(&d, 0x05, 0x8A);                       /* attaque 10 : 32 de plus tous les 20 échantillons, table de la puce */
    play(10);
    int before = d.voices[0].envelope;
    play(200);
    CHECK(d.voices[0].envelope - before == 320);
    dsp_set(&d, 0x05, 0);
    dsp_set(&d, 0x07, 0x80 | 31);                  /* descente droite, 32 par échantillon */
    play(1);
    before = d.voices[0].envelope;
    play(5);
    CHECK(before - d.voices[0].envelope == 160);
}

static void test_echo(void)
{
    begin(1);
    dsp_set(&d, 0x0C, 0);
    dsp_set(&d, 0x1C, 0);
    dsp_set(&d, 0x2C, 127);
    dsp_set(&d, 0x7F, 127);                        /* filtre : la valeur la plus récente seule */
    dsp_set(&d, 0x4D, 1);
    dsp_set(&d, 0x7D, 1);                          /* 512 échantillons */
    dsp_set(&d, 0x6C, 0);
    int first = -1, loudest = 0;
    for (int i = 0; i < 700; i++) {
        play(1);
        if (out[0] && first < 0)
            first = i;
        loudest = out[0] > loudest ? out[0] : loudest;
    }
    CHECK(first > 512 && first < 530);
    CHECK(loudest > 15000 && loudest < 16384);
}

static void test_noise(void)
{
    begin(3);
    dsp_set(&d, 0x3D, 1);
    dsp_set(&d, 0x6C, 0x20 | 31);
    play(20);
    int changes = 0, last = out[0];
    for (int i = 0; i < 100; i++, last = out[0]) {
        play(1);
        changes += out[0] != last;
    }
    CHECK(changes > 90);
}

/* La suite du bruit ne se répète qu'après 32 767 valeurs, toutes les valeurs de 15 bits sauf zéro. */
static void test_noise_period(void)
{
    begin(3);
    dsp_set(&d, 0x6C, 0x20 | 31);
    play(1);
    int32_t first = d.noise;
    int length = 0;
    do {
        play(1);
        length++;
    } while (d.noise != first && length < 40000);
    CHECK(length == 32767);
}

/* Montée coudée : 32 par échantillon, puis 8 au-dessus des trois quarts. */
static void test_bent_line(void)
{
    begin(3);
    dsp_set(&d, 0x07, 0xE0 | 31);
    play(20);
    int before = d.voices[0].envelope;
    CHECK(before > 0 && before < 0x400);
    play(10);
    CHECK(d.voices[0].envelope - before == 320);
    play(40);
    before = d.voices[0].envelope;
    CHECK(before > 0x600 && before < 0x700);
    play(5);
    CHECK(d.voices[0].envelope - before == 40);
}

/* La voix 0, constante, accélère la voix 1 : hauteur × (1 + niveau / 32 768). */
static void test_pitch_modulation(void)
{
    begin(3);
    const uint8_t SECOND[][2] = { { 0x13, 0x10 }, { 0x17, 127 }, { 0x2D, 2 }, { 0x4C, 3 } };
    for (unsigned i = 0; i < sizeof SECOND / sizeof *SECOND; i++)
        dsp_set(&d, SECOND[i][0], SECOND[i][1]);
    play(40);
    int before = d.voices[1].position;
    play(1);
    int step = (d.voices[1].position - before) & 0x3FFF;
    CHECK(abs(step - (0x1000 + 0x1000 * 16256 / 32768)) <= 4);
}

/* Troisième filtre, sur un bloc de zéros après deux valeurs de 16 384 : 2 × (16 384 - 8 192 - 1 664 + 1 536). */
static void test_third_filter(void)
{
    begin(3);
    ram[SAMPLE + 9] = 0xCF;
    memset(ram + SAMPLE + 10, 0, 8);
    bool seen = false;
    for (int i = 0; i < 60; i++) {
        play(1);
        for (int k = 0; k < 12; k++)
            seen |= d.voices[0].samples[k] == 16128;
    }
    CHECK(seen);
}

/* À la hauteur la plus grande, encore doublée, la lecture n'avance jamais de plus de deux blocs de quatre. */
static void test_fastest_note(void)
{
    begin(3);
    const uint8_t SECOND[][2] = { { 0x12, 0xFF }, { 0x13, 0x3F }, { 0x17, 127 }, { 0x2D, 2 }, { 0x4C, 3 } };
    for (unsigned i = 0; i < sizeof SECOND / sizeof *SECOND; i++)
        dsp_set(&d, SECOND[i][0], SECOND[i][1]);
    int furthest = 0;
    for (int i = 0; i < 100; i++) {
        play(1);
        furthest = d.voices[1].position > furthest ? d.voices[1].position : furthest;
    }
    CHECK(furthest == 0x7FFF);
}

int main(void)
{
    test_steady_note();
    test_ends();
    test_envelope_rates();
    test_echo();
    test_noise();
    test_noise_period();
    test_bent_line();
    test_pitch_modulation();
    test_third_filter();
    test_fastest_note();
    printf(failures ? "%d échecs\n" : "générateur de son : tout est juste\n", failures);
    return failures != 0;
}
