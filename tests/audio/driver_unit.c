/* Essais du pilote sonore reconstruit qui ne demandent pas la ROM : partitions, tables et instruments sont inventés ici. */
#include "driver.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition) \
    do { if (!(condition)) { failures++; printf("%s:%d : %s\n", __FILE__, __LINE__, #condition); } } while (0)

static hd_apu apu;
static uint8_t in[4], out[4], dsp[128], selected, ticks;
static const uint8_t *speech;                      /* suite (page, octet bas, valeur), finie par une page nulle */

static uint8_t hardware_read(hd_apu *a, uint8_t reg)
{
    (void)a;
    if (reg == APU_TICKS)
        return ticks;
    return reg == APU_DSP_VALUE ? dsp[selected] : reg >= APU_PORT_0 && reg <= APU_PORT_3 ? in[reg - APU_PORT_0] : 0;
}

static void hardware_write(hd_apu *a, uint8_t reg, uint8_t value)
{
    (void)a;
    if (reg == APU_DSP_REGISTER)
        selected = value & 127;
    else if (reg == APU_DSP_VALUE)
        dsp[selected] = value;
    else if (reg == APU_CONTROL && (value & 0x10))
        in[0] = in[1] = 0;
    else if (reg >= APU_PORT_0 && reg <= APU_PORT_3)
        out[reg - APU_PORT_0] = value;
    if (reg != APU_PORT_0 || !speech || value != in[0])
        return;
    if (!*speech && !in[3]) {                      /* dernier accusé : le S-CPU efface le port */
        in[0] = 0;
        speech = NULL;
        return;
    }
    in[0]++;
    in[3] = speech[0];
    if (speech[0]) {
        in[2] = speech[1];
        in[1] = speech[2];
        speech += 3;
    }
}

static const hd_apu_hardware HARDWARE = { hardware_read, hardware_write };

enum { SONGS = 0x2000, EFFECTS = 0x2010, INSTRUMENTS = 0x2100, LIST = 0x2200, PATTERN = 0x2210, MUSIC = 0x2300, EFFECT = 0x2400, EFFECT_TRACK = 0x2420 };

static void put(uint16_t at, const uint8_t *data, size_t size) { memcpy(apu.ram + at, data, size); }
#define PUT(at, ...) put(at, (const uint8_t[]){ __VA_ARGS__ }, sizeof (const uint8_t[]){ __VA_ARGS__ })

static void reset(void)
{
    memset(&apu, 0, sizeof apu);
    memset(in, 0, sizeof in);
    memset(dsp, 0, sizeof dsp);
    apu.hardware = &HARDWARE;
    speech = NULL;
    ticks = 8;                                     /* tempo $20 : un pas par tour */
    for (int i = 0; i < 13; i++)
        apu_w16(&apu, (uint16_t)(0x0F3F + 2 * i), 0x1000 + 0x100 * i); /* hauteurs */
    for (int i = 0; i < 12; i++)
        apu_w16(&apu, (uint16_t)(0x0F59 + 2 * i), 0x100); /* écarts */
    static const uint8_t SIZES[32] = { 2, 2, 3, 4, 1, 2, 3, 2, 3, 2, 2, 4, 1, 2, 3, 4, 2, 4, 4, 1, 2, 3, 1, 4, 4, 4, 2, 1, 2, 3, 4, 1 };
    put(0x0F71, SIZES, sizeof SIZES);
    memset(apu.ram + 0x0F91, 0xFF, 16);            /* forces */
    memset(apu.ram + 0x0FA1, 0x80, 8);             /* tenues : la moitié */
    for (int i = 0; i < 22; i++)
        apu.ram[0x1101 + i] = (uint8_t)(6 * i);    /* panoramique */
    driver_start(&apu);
    apu_w16(&apu, D_INSTRUMENTS, INSTRUMENTS);
    apu_w16(&apu, D_SONGS, SONGS);
    apu_w16(&apu, D_EFFECTS, EFFECTS);
    apu_w16(&apu, SONGS, LIST);
    PUT(LIST, PATTERN & 0xFF, PATTERN >> 8, 0, 0);
    PUT(PATTERN, MUSIC & 0xFF, MUSIC >> 8);
    PUT(INSTRUMENTS + 6, 3, 0x8F, 0xE0, 0x7F, 1, 0);
}

static void turns(int count)
{
    while (count--)
        driver_turn(&apu);
}

static void order(uint8_t music, uint8_t effect, uint8_t first, uint8_t second)
{
    in[0] = music;
    in[1] = effect;
    in[2] = first;
    in[3] = second;
    turns(1);
}

static void test_start(void)
{
    reset();
    CHECK(dsp[0x0C] == 0x7F && dsp[0x1C] == 0x7F && dsp[0x5D] == 0x1A && dsp[0x6C] == 0x20);
    CHECK(apu.ram[D_ECHO_BUFFER] == 0xFF && !apu.ram[D_ECHO_WAIT]);
}

static void test_song(void)
{
    reset();
    PUT(MUSIC, 0xE0, 1, 8, 0x80 + 60, 8, 0xC9, 0);
    order(1, 0, 0, 0);
    CHECK(out[2] == 1 && apu.ram[T_STATE] == TRACK_STARTS);
    turns(1);
    CHECK(dsp[0x5C] & 1);                          /* une piste commence par éteindre sa voix */
    turns(1);
    CHECK(out[0] == 1 && dsp[0x4C] == 1);
    CHECK(dsp[4] == 3 && dsp[5] == 0x8F && dsp[6] == 0xE0 && dsp[7] == 0x7F);
    CHECK(dsp[2] == 0 && dsp[3] == 0x10);          /* note 60 : octave 5, sans décalage, à la hauteur de l'instrument */
    CHECK(dsp[0] && dsp[0] == dsp[1]);             /* panoramique au milieu */
    turns(4);
    CHECK((dsp[0x5C] & 1) && !dsp[0x4C]);          /* relâchée à la moitié de sa durée */
    turns(20);
    CHECK(apu.ram[T_STATE] == TRACK_FREE && !out[0]); /* fin de la liste des motifs */
}

static void test_repeats(void)
{
    reset();
    PUT(LIST, PATTERN & 0xFF, PATTERN >> 8, 2, 0, LIST & 0xFF, LIST >> 8, 0, 0);
    PUT(MUSIC, 2, 0x80 + 60, 0);
    order(1, 0, 0, 0);
    int attacks = 0;
    for (int i = 0; i < 40; i++) {
        turns(1);
        attacks += dsp[0x4C] == 1;
    }
    CHECK(attacks == 3);                           /* une fois, puis deux retours */
    reset();
    PUT(MUSIC, 0xEF, 0x00, 0x25, 3, 0);
    PUT(0x2500, 2, 0x80 + 60, 0);
    order(1, 0, 0, 0);
    for (attacks = 0; apu.ram[T_STATE]; attacks += dsp[0x4C] == 1)
        turns(1);
    CHECK(attacks == 3);
}

static void test_effect_takes_a_voice(void)
{
    reset();
    PUT(MUSIC, 0xE0, 1, 4, 0x80 + 60, 0x80 + 61, 0x80 + 62, 0x80 + 63, 0x80 + 64, 0x80 + 65, 0);
    PUT(EFFECTS + 8, EFFECT & 0xFF, EFFECT >> 8);  /* effet 5 */
    PUT(EFFECT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, EFFECT_TRACK & 0xFF, EFFECT_TRACK >> 8);
    PUT(EFFECT_TRACK, 0xE0, 1, 6, 0x80 + 71, 0);
    order(1, 0, 0, 0);
    turns(2);
    order(0, 5, 0, 0);
    CHECK(out[1] == 5 && apu.ram[D_EFFECT_VOICES] == 1 && apu.ram[T_STATE + 8] == TRACK_STARTS);
    turns(2);
    CHECK(apu.ram[T_BUSY] && apu.ram[T_STATE] == TRACK_PLAYS);
    CHECK(dsp[3] == 0x1B && apu.ram[T_PITCH + 8] == 0x80 + 71);
    turns(20);
    CHECK(!apu.ram[D_EFFECT_VOICES] && !apu.ram[T_NUMBER + 8]);
}

static void test_orders(void)
{
    reset();
    PUT(MUSIC, 0xE0, 1, 0x7F, 0xC8, 0x80 + 60, 0xC8, 0xC8, 0xC8, 0);
    PUT(LIST + 2, 0xFF, 0, LIST & 0xFF, LIST >> 8);
    order(1, 0, 0, 0);
    turns(3);
    order(0x81, 0, 0, 0);
    turns(1);
    CHECK(apu.ram[D_PAUSED] && (dsp[0x5C] & 1));
    order(0xF0, 0, 0, 0);
    CHECK(!apu.ram[D_PAUSED]);
    order(0x92, 0, 3, 0);
    CHECK(apu.ram[T_MUTED + 3] == 1);
    order(0x92, 0, 16, 0);
    CHECK(!apu.ram[T_MUTED + 3]);
    order(0x50, 0, 0, 0);
    CHECK(apu.ram[D_TEMPO_SHIFT] == 0xF0);
    order(0x83, 0, 0, 0);
    CHECK(apu.ram[D_FADE] == 0xFF && apu.ram[D_FADE_KIND] == 2);
    for (int i = 0; i < 300 && !apu.ram[D_PAUSED]; i++)
        turns(1);
    CHECK(apu.ram[D_PAUSED] && apu.ram[T_NUMBER] == 0x80);
    order(0x94, 0, 2, 0x40);
    CHECK(dsp[0x7D] == 2 && dsp[0x6D] == 0xEF && (dsp[0x6C] & 0x20));
    turns(3);
    CHECK(!(dsp[0x6C] & 0x20) && dsp[0x0D] == 0x40);
}

static void test_speech(void)
{
    static const uint8_t VOICE[] = { 0x37, 0x10, 0xAB, 0x37, 0x11, 0xCD, 0 };
    reset();
    speech = VOICE;
    in[0] = 0x98;
    in[1] = 0x36;
    apu.ram[D_ORDER] = 7;
    speech_check(&apu);
    CHECK(apu.ram[0x3710] == 0xAB && apu.ram[0x3711] == 0xCD && !speech);
    CHECK(apu.ram[D_EFFECT_LATER] == 0x36 && apu.ram[D_ORDER] == 7 && out[2] == 7);
}

static void test_arithmetic(void)
{
    CHECK(step_to(10, 20, 4) == 0x0280 && step_to(20, 10, 4) == (uint16_t)-0x0280);
    CHECK(part_of(0x0200, 0x80) == 0x0100 && part_of((uint16_t)-0x0200, 0x80) == (uint16_t)-0x0100);
}

int main(void)
{
    test_start();
    test_song();
    test_repeats();
    test_effect_takes_a_voice();
    test_orders();
    test_speech();
    test_arithmetic();
    printf("%s\n", failures ? "ÉCHEC" : "pilote sonore : essais réussis");
    return failures != 0;
}
