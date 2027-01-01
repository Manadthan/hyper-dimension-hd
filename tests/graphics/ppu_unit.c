/* Rendu Classic sur des images fabriquées, dont chaque point attendu se calcule à la main. Ne demande pas la ROM. */
#include "ppu.h"

#include <stdio.h>
#include <string.h>

static int failures;
static hd_ppu p;
static uint8_t memory[0x10000];
static uint16_t picture[PPU_WIDTH * PPU_HEIGHT];
static ppu_channel channels[PPU_CHANNELS];

#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)
#define POINT(x, y) picture[(y) * PPU_WIDTH + (x)]

static uint8_t read_memory(const void *context, uint32_t address) { (void)context; return memory[address & 0xFFFF]; }
static void draw(uint8_t enabled) { ppu_draw(&p, channels, enabled, read_memory, NULL, picture); }
static void set(uint16_t reg, int value) { ppu_write(&p, reg, (uint8_t)value); }
static void set2(uint16_t reg, int value) { set(reg, value); set(reg, value >> 8); }

static void vram(unsigned word, unsigned value)
{
    set(0x2115, 0x80);
    set(0x2116, (int)word);
    set(0x2117, (int)(word >> 8));
    set(0x2118, (int)value);
    set(0x2119, (int)(value >> 8));
}

static void color(unsigned index, unsigned value)
{
    set(0x2121, (int)index);
    set2(0x2122, (int)value);
}

/* Tuile unie de la couleur `value`, sur `bits` bits, à l'adresse `word` : tous les points des plans allumés. */
static void solid(unsigned word, unsigned bits, unsigned value)
{
    for (unsigned pair = 0; pair < bits / 2; pair++) {
        unsigned planes = (value >> 2 * pair & 1 ? 0xFFu : 0) | (value >> (2 * pair + 1) & 1 ? 0xFF00u : 0);
        for (unsigned row = 0; row < 8; row++)
            vram(word + 8 * pair + row, planes);
    }
}

/* Écran allumé, mode 1, carte du premier plan en $1000, tuiles en $0000, tout vide ; couleur n : n. */
static void begin(int mode)
{
    ppu_init(&p);
    memset(memory, 0, sizeof memory);
    memset(channels, 0, sizeof channels);
    set(0x2100, 15);
    set(0x2105, mode);
    set(0x2107, 0x10);
    set(0x2108, 0x14);
    set(0x2109, 0x18);
    set(0x210A, 0x1C);
    for (unsigned i = 0; i < 256; i++)
        color(i, i);
    for (unsigned i = 0; i < 128; i++) {           /* sprites sous l'écran */
        p.oam[4 * i + 1] = 0xF0;
    }
}

static void sprite(unsigned i, int x, int y, int tile, int flags, bool big)
{
    unsigned shift = 2 * (i & 3);
    p.oam[4 * i] = (uint8_t)x;
    p.oam[4 * i + 1] = (uint8_t)y;
    p.oam[4 * i + 2] = (uint8_t)tile;
    p.oam[4 * i + 3] = (uint8_t)flags;
    p.oam[0x200 + i / 4] = (uint8_t)((p.oam[0x200 + i / 4] & ~(3 << shift)) | ((x < 0) | big << 1) << shift);
}

static void test_memory_ports(void)
{
    begin(1);
    vram(0x1234, 0xABCD);
    CHECK(p.vram[0x2468] == 0xCD && p.vram[0x2469] == 0xAB && p.vram_address == 0x1235);
    set(0x2115, 0x01);                             /* avance de 32 mots après l'octet bas */
    set(0x2116, 0);
    set(0x2117, 0);
    set(0x2118, 1);
    set(0x2118, 2);
    CHECK(p.vram[0] == 1 && p.vram[0x40] == 2);
    set(0x2115, 0x84);                             /* 2 bits par point : les bits 0 à 4 et 5 à 7 de l'adresse s'échangent */
    set2(0x2116, 0);
    set(0x2117, 0);
    set(0x2116, 0x21);
    set(0x2118, 7);
    CHECK(p.vram[2 * 0x09] == 7);
    set(0x2102, 2);
    set(0x2103, 0);
    set(0x2104, 9);
    CHECK(p.oam[4] == 0);                          /* rien avant le deuxième octet du mot */
    set(0x2104, 8);
    CHECK(p.oam[4] == 9 && p.oam[5] == 8);
    set(0x2102, 0);
    set(0x2103, 1);
    set(0x2104, 0x55);
    CHECK(p.oam[0x200] == 0x55);
    color(3, 0xFFFF);
    CHECK(p.cgram[6] == 0xFF && p.cgram[7] == 0x7F);
}

static void test_background(void)
{
    begin(1);
    set(0x210E, 0xFF);                             /* les huit registres de défilement partagent une mémoire, sauf 3 bits */
    set(0x210D, 1);
    CHECK(p.scroll[0].across == 0x1F8);
    set2(0x210E, 0);
    set2(0x210D, 0);
    solid(16, 4, 5);
    vram(0x1000 + 33, 1 | 2 << 10);                /* deuxième ligne, deuxième colonne, palette 2 */
    set(0x212C, 1);
    draw(0);
    CHECK(POINT(8, 7) == 37 && POINT(15, 14) == 37 && POINT(7, 7) == 0 && POINT(16, 7) == 0 && POINT(8, 6) == 0 && POINT(8, 15) == 0);
    set2(0x210D, 3);
    set2(0x210E, 2);
    draw(0);
    CHECK(POINT(5, 5) == 37 && POINT(12, 12) == 37 && POINT(13, 12) == 0 && POINT(4, 5) == 0 && POINT(5, 4) == 0);
    set2(0x210D, 0x100 - 8);                       /* la carte de 32 colonnes se répète */
    set2(0x210E, 0);
    draw(0);
    CHECK(POINT(16, 7) == 37);
    set(0x2107, 0x11);                             /* 64 colonnes : la seconde carte est vide */
    draw(0);
    CHECK(POINT(16, 7) == 0);
    set2(0x210D, 0x200 - 8);
    draw(0);
    CHECK(POINT(16, 7) == 37 && p.unsupported == 0);
}

static void test_flips(void)
{
    begin(1);
    vram(16, 0x0080);                              /* un seul point, en haut à gauche */
    vram(0x1000, 1);
    vram(0x1001, 1 | 0x4000);
    vram(0x1002, 1 | 0x8000);
    set(0x212C, 1);
    set2(0x210E, -1);                              /* la première ligne montrée est celle du haut de la carte */
    draw(0);
    CHECK(POINT(0, 0) == 1 && POINT(15, 0) == 1 && POINT(16, 7) == 1 && POINT(8, 0) == 0 && POINT(16, 0) == 0);
}

static void test_priorities(void)
{
    static const struct { int flags, map_1, map_2, map_3, setting; unsigned expected; } CASES[] = {
        { 0x30, 0x2000, 0x2000, 0x2000, 1, 129 }, { 0x20, 0x2000, 0x2000, 0x2000, 1, 1 }, { 0x20, 0, 0x2000, 0x2000, 1, 2 },
        { 0x20, 0, 0, 0x2000, 1, 129 }, { 0x10, 0, 0, 0x2000, 1, 1 }, { 0x30, 0x2000, 0x2000, 0x2000, 9, 3 },
        { 0x30, 0x2000, 0x2000, 0, 9, 129 }
    };
    for (unsigned i = 0; i < sizeof CASES / sizeof *CASES; i++) {
        begin(CASES[i].setting);
        for (unsigned v = 1; v <= 2; v++)
            solid(16 * v, 4, v);
        solid(8 * 7, 2, 3);
        solid(0x2000 + 16, 4, 1);
        set(0x2101, 1);
        vram(0x1000, (unsigned)(1 | CASES[i].map_1));
        vram(0x1400, (unsigned)(2 | CASES[i].map_2));
        vram(0x1800, (unsigned)(7 | CASES[i].map_3));
        sprite(0, 0, 0, 1, CASES[i].flags, false);
        set(0x212C, 0x17);
        draw(0);
        if (POINT(0, 0) != CASES[i].expected) {
            failures++;
            printf("priorité %u : %u au lieu de %u\n", i, POINT(0, 0), CASES[i].expected);
        }
    }
}

static void test_sprites(void)
{
    begin(1);
    set(0x2101, 1);
    set(0x212C, 0x10);
    vram(0x2000 + 16, 0x0080);                     /* tuile 1 : un point en haut à gauche ; tuile 18 : pleine */
    solid(0x2000 + 16 * 18, 4, 2);
    sprite(0, -3, 20, 1, 0x40, false);             /* retourné : le point passe à droite */
    sprite(1, 50, 30, 1, 0x02, true);              /* 16 × 16 : tuiles 1, 2, 17, 18 */
    sprite(2, 80, 250, 18, 0, false);              /* dépasse par le haut */
    draw(0);
    CHECK(POINT(4, 20) == 129 && POINT(3, 20) == 0);
    CHECK(POINT(50, 30) == 145 && POINT(58, 38) == 146 && POINT(65, 45) == 146 && POINT(58, 37) == 0 && POINT(66, 45) == 0);
    CHECK(POINT(80, 0) == 130 && POINT(80, 1) == 130 && POINT(80, 2) == 0);
    for (unsigned i = 0; i < 40; i++)              /* 32 sprites par ligne : les derniers manquent */
        sprite(i, (int)(i * 6), 100, 18, 0, false);
    draw(0);
    CHECK(POINT(31 * 6 + 7, 100) == 130 && POINT(31 * 6 + 8, 100) == 0);
    for (unsigned i = 0; i < 39; i++)              /* ceux qui sont tout entiers à gauche de l'écran ne comptent pas */
        sprite(i, -8, 100, 18, 0, false);
    draw(0);
    CHECK(POINT(39 * 6, 100) == 130);
    for (unsigned i = 0; i < 20; i++)              /* 34 tuiles par ligne, comptées depuis le dernier : les premiers manquent */
        sprite(i, (int)(i * 12), 100, 1, 0, true);
    for (unsigned i = 20; i < 40; i++)
        sprite(i, 0, 240, 18, 0, false);
    solid(0x2000 + 16, 4, 1);
    draw(0);
    CHECK(POINT(2 * 12, 100) == 0 && POINT(3 * 12, 100) == 129);
    begin(1);
    set(0x2101, 1 | 1 << 3);                       /* seconde table de tuiles : 8 Kio plus loin, plus un écart réglable */
    set(0x212C, 0x10);
    solid(0x2000 + 0x2000 + 16, 4, 4);
    sprite(0, 0, 0, 1, 1, false);
    draw(0);
    CHECK(POINT(0, 0) == 132);
}

static void test_color_math(void)
{
    begin(1);
    solid(16, 4, 1);
    solid(32, 4, 2);
    vram(0x1000, 1);
    vram(0x1400, 2);
    vram(0x1001, 1);
    color(1, 10 | 20 << 5 | 30 << 10);
    color(2, 4 | 25 << 5 | 6 << 10);
    set(0x212C, 1);
    set(0x212D, 2);
    set(0x2130, 2);
    set(0x2131, 1);
    set(0x2132, 0xE0 | 3);
    draw(0);
    CHECK(POINT(0, 0) == (14 | 31 << 5 | 31 << 10) && POINT(8, 0) == (13 | 23 << 5 | 31 << 10));
    set(0x2131, 0x41);                             /* la moitié, sauf là où le second écran est vide */
    draw(0);
    CHECK(POINT(0, 0) == (7 | 22 << 5 | 18 << 10) && POINT(8, 0) == (13 | 23 << 5 | 31 << 10));
    set(0x2131, 0x81);
    draw(0);
    CHECK(POINT(0, 0) == (6 | 0 << 5 | 24 << 10));
    set(0x2130, 0);                                /* couleur fixe, composante par composante */
    set(0x2132, 0x40 | 9);
    set(0x2131, 0x41);
    draw(0);
    CHECK(POINT(0, 0) == (6 | 14 << 5 | 16 << 10));
    set(0x2131, 0x20);                             /* le fond seul */
    draw(0);
    CHECK(POINT(0, 0) == (10 | 20 << 5 | 30 << 10) && POINT(100, 0) == (3 | 9 << 5 | 3 << 10));
    set(0x2100, 7);
    set(0x2131, 0);
    draw(0);
    CHECK(POINT(0, 0) == (4 | 9 << 5 | 14 << 10));
    set(0x2100, 0x8F);
    draw(0);
    CHECK(POINT(0, 0) == 0);
}

static void test_sprite_palettes_and_math(void)
{
    begin(1);
    set(0x2101, 1);
    set(0x212C, 0x10);
    solid(0x2000 + 16, 4, 1);
    color(129, 1);
    color(193, 1);
    sprite(0, 0, 0, 1, 0, false);
    sprite(1, 8, 0, 1, 4 << 1, false);             /* les calculs ne touchent que les palettes 4 à 7 */
    set(0x2131, 0x10);
    set(0x2132, 0xE0 | 1);
    draw(0);
    CHECK(POINT(0, 0) == 1 && POINT(8, 0) == (2 | 1 << 5 | 1 << 10));
    set(0x2130, 0xC0);                             /* plan principal noirci partout : la moitié ne s'applique plus */
    set(0x2131, 0x50);
    set(0x2132, 0xE0 | 10);
    draw(0);
    CHECK(POINT(0, 0) == 0 && POINT(8, 0) == (10 | 10 << 5 | 10 << 10));
}

static void test_windows(void)
{
    begin(1);
    solid(16, 4, 1);
    for (unsigned i = 0; i < 32; i++)
        vram(0x1000 + i, 1);
    set(0x212C, 1);
    set(0x212E, 1);
    set(0x2123, 0x0A);                             /* deux fenêtres */
    set(0x2126, 10);
    set(0x2127, 30);
    set(0x2128, 20);
    set(0x2129, 40);
    static const uint8_t VISIBLE[4][4] = { { 0, 0, 0, 1 }, { 1, 0, 1, 1 }, { 0, 1, 0, 1 }, { 1, 0, 1, 0 } }; /* x = 15, 25, 35, 45 */
    for (int logic = 0; logic < 4; logic++) {
        set(0x212A, logic);
        draw(0);
        for (unsigned k = 0; k < 4; k++)
            CHECK(POINT(15 + 10 * k, 0) == VISIBLE[logic][k]);
    }
    set(0x2123, 0x03);                             /* la première, retournée */
    draw(0);
    CHECK(POINT(9, 0) == 0 && POINT(10, 0) == 1 && POINT(30, 0) == 1 && POINT(31, 0) == 0);
    set(0x212E, 0);                                /* fenêtre de couleur : noir dehors, calcul dedans */
    set(0x2125, 0x20);
    set(0x2130, 0x50);
    set(0x2131, 0x01);
    set(0x2132, 0xE0 | 2);
    draw(0);
    CHECK(POINT(9, 0) == 0 && POINT(10, 0) == (3 | 2 << 5 | 2 << 10));
}

static void test_mosaic(void)
{
    begin(1);
    vram(16, 0x00AA);                              /* la première ligne de la tuile : un point sur deux */
    vram(17, 0x0055);
    vram(0x1000, 1);
    set(0x212C, 1);
    set2(0x210E, -1);
    set(0x2106, 0x21);                             /* blocs de 3 × 3 */
    draw(0);
    CHECK(POINT(0, 0) == 1 && POINT(1, 0) == 1 && POINT(2, 2) == 1 && POINT(3, 0) == 0 && POINT(5, 1) == 0 && POINT(6, 2) == 1);
    /* Toutes les tailles : chaque carré montre le premier point de sa ligne, compté depuis le bord gauche de l'écran. */
    uint16_t plain[PPU_WIDTH];
    for (unsigned size = 1; size <= 16; size++) {
        bool good = true;
        set(0x2106, 0);
        draw(0);
        memcpy(plain, picture, sizeof plain);
        set(0x2106, (int)((size - 1) << 4 | 1));
        draw(0);
        for (unsigned x = 0; x < PPU_WIDTH; x++)
            good &= picture[x] == plain[x - x % size];
        CHECK(good);
    }
}

static void test_mode_0_and_3(void)
{
    begin(0);
    solid(8, 2, 1);
    for (unsigned plane = 0; plane < 4; plane++)
        vram(0x1000 + 0x400 * plane + plane, 1);
    set(0x212C, 15);
    draw(0);
    CHECK(POINT(0, 0) == 1 && POINT(8, 0) == 33 && POINT(16, 0) == 65 && POINT(24, 0) == 97);
    begin(3);
    solid(32, 8, 0xC9);
    vram(0x1000, 1);
    set(0x212C, 1);
    draw(0);
    CHECK(POINT(0, 0) == 0xC9);
    set(0x2130, 1);                                /* couleur directe : BBGGGRRR */
    draw(0);
    CHECK(POINT(0, 0) == (1 << 2 | 1 << 7 | 3 << 13));
}

static void test_mode_2(void)
{
    begin(2);
    solid(16, 4, 1);
    vram(0x1000 + 32 * 2 + 1, 1);                  /* troisième ligne, deuxième colonne */
    vram(0x1000 + 9, 1);
    vram(0x1800 + 32, 0x2000 | 16);                /* la deuxième colonne affichée descend de 16 points */
    set(0x212C, 1);
    draw(0);
    CHECK(POINT(8, 0) == 1 && POINT(8, 7) == 0 && POINT(72, 0) == 1);
    vram(0x1800 + 32, 0);
    vram(0x1800, 0x2000 | 64);                     /* puis avance de 64 points */
    draw(0);
    CHECK(POINT(8, 0) == 1 && POINT(8, 15) == 0 && POINT(72, 0) == 1);
}

static void test_mode_7(void)
{
    begin(7);
    p.vram[2 * (128 + 1)] = 2;                     /* carte : tuile 2 en (1, 1) ; son point (3, 5) a la couleur 9 */
    p.vram[2 * (64 * 2 + 8 * 5 + 3) + 1] = 9;
    set(0x212C, 1);
    set2(0x211B, 0x100);
    set2(0x211C, 0);
    set2(0x211D, 0);
    set2(0x211E, 0x100);
    draw(0);
    CHECK(POINT(11, 12) == 9 && POINT(12, 12) == 0);
    set2(0x211B, 0x80);                            /* deux fois plus large, autour du point (4, 0) */
    set2(0x211F, 4);
    set2(0x2120, 0);
    draw(0);
    CHECK(POINT(18, 12) == 9 && POINT(19, 12) == 9 && POINT(17, 12) == 0 && POINT(20, 12) == 0);
    set2(0x210D, 2);
    draw(0);
    CHECK(POINT(16, 12) == 9 && POINT(18, 12) == 0 && p.unsupported == 0);
}

static void test_hdma(void)
{
    begin(1);
    channels[1] = (ppu_channel){ 0x00, 0x21, 0, 0, 0x100 };   /* un octet, deux lignes, puis un par ligne */
    channels[2] = (ppu_channel){ 0x42, 0x22, 0, 0, 0x200 };   /* deux octets au même registre, à une autre adresse */
    memcpy(memory + 0x100, (uint8_t[]){ 2, 0, 0x82, 0, 0, 0 }, 6);
    memcpy(memory + 0x200, (uint8_t[]){ 2, 0x00, 0x03, 0x82, 0x10, 0x03, 0 }, 7);
    memcpy(memory + 0x300, (uint8_t[]){ 1, 0 }, 2);
    memcpy(memory + 0x310, (uint8_t[]){ 2, 0, 3, 0 }, 4);
    draw(6);
    CHECK(POINT(0, 0) == 1 && POINT(0, 1) == 1 && POINT(0, 2) == 2 && POINT(0, 3) == 3 && POINT(0, 200) == 3);
    draw(0);
    CHECK(POINT(0, 0) == 3);
}

static void test_missing_features_are_reported(void)
{
    static const struct { uint16_t reg; uint8_t value; int mode; unsigned flag; } CASES[] = {
        { 0x2106, 0, 5, PPU_NO_MODE }, { 0x2105, 0x11, 1, PPU_NO_BIG_TILES }, { 0x2133, 1, 1, PPU_NO_SETINI },
        { 0x211A, 1, 7, PPU_NO_MODE_7_OPTION }, { 0x2103, 0x80, 1, PPU_NO_SPRITE_ROTATION }, { 0x211A, 1, 1, 0 }
    };
    for (unsigned i = 0; i < sizeof CASES / sizeof *CASES; i++) {
        begin(CASES[i].mode);
        set(CASES[i].reg, CASES[i].value);
        draw(0);
        CHECK(p.unsupported == CASES[i].flag);
    }
}

int main(void)
{
    test_memory_ports();
    test_background();
    test_flips();
    test_priorities();
    test_sprites();
    test_color_math();
    test_sprite_palettes_and_math();
    test_windows();
    test_mosaic();
    test_mode_0_and_3();
    test_mode_2();
    test_mode_7();
    test_hdma();
    test_missing_features_are_reported();
    printf(failures ? "%d échecs\n" : "rendu Classic : tout est juste\n", failures);
    return failures != 0;
}
