/* Mode HD sur des images et un paquet fabriqués. Ne demande pas la ROM. */
#include "canvas.h"
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
static hd_ppu p;
static hd_machine machine;
static hd_drawing shown;
static hd_canvas canvas;
static uint8_t memory[0x10000];
static ppu_channel channels[PPU_CHANNELS];
static uint16_t classic[PPU_WIDTH * PPU_HEIGHT];
static uint32_t big[CANVAS_WIDE * CANVAS_HEIGHT];

#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)
#define BIG(x, y) (big[(y) * CANVAS_WIDTH + (x)] & 0xFFFFFF)

enum { RED = 31, GREEN = 31 << 5, BLUE = 31 << 10 };
static const canvas_options PLAIN = { .limited = true }, NICE = { .smooth = true, .fine = true }, LARGE = { .wide = true };
#define LARGE_BIG(x, y) (big[(y) * CANVAS_WIDE + ((x) + PPU_MARGIN) * CANVAS_SCALE] & 0xFFFFFF)       /* x, y : points de la console */

static uint8_t read_memory(const void *context, uint32_t address) { (void)context; return memory[address & 0xFFFF]; }
static void set(uint16_t reg, int value) { ppu_write(&p, reg, (uint8_t)value); }
static void set2(uint16_t reg, int value) { set(reg, value); set(reg, value >> 8); }

static void color(unsigned index, unsigned value)
{
    set(0x2121, (int)index);
    set2(0x2122, (int)value);
}

static void begin(int mode)
{
    ppu_init(&p);
    memset(channels, 0, sizeof channels);
    memset(&shown, 0, sizeof shown);
    set(0x2100, 15);
    set(0x2105, mode);
    set(0x2107, 0x10);                             /* carte du premier plan en $1000, tuiles en $0000 */
    for (unsigned i = 0; i < PPU_SPRITE_COUNT; i++)
        p.oam[4 * i + 1] = 0xF0;
}

static void draw(canvas_options options, const hd_pack *pack)
{
    static hd_ppu before;
    before = p;
    canvas_init(&canvas, &machine, &shown, pack, options);
    ppu_walk(&p, channels, 1, read_memory, NULL, canvas_take, &canvas);
    canvas_paint(&canvas, 0, PPU_HEIGHT, big);
    p = before;
    ppu_draw(&p, channels, 1, read_memory, NULL, classic);
    p = before;
}

static uint32_t wide(uint16_t word)
{
    uint32_t out = 0;
    for (unsigned i = 0; i < 3; i++) {
        uint32_t v = word >> 5 * i & 31;
        out = out << 8 | v << 3 | v >> 2;
    }
    return out;
}

/* Les deux modes montrent la même chose, chaque point devenant un carré. Le mode HD garde trois bits de plus dans les mélanges et les fondus. */
static bool same(void)
{
    for (unsigned y = 0; y < CANVAS_HEIGHT; y++)
        for (unsigned x = 0; x < CANVAS_WIDTH; x++)
            if ((BIG(x, y) ^ wide(classic[y / CANVAS_SCALE * PPU_WIDTH + x / CANVAS_SCALE])) & 0xF8F8F8)
                return false;
    return true;
}

static unsigned noise(void)
{
    static uint32_t state = 12345;
    state = state * 1103515245 + 12345;
    return state >> 16;
}

/* Mémoire vidéo, couleurs et réglages au hasard : tous les mélanges, fenêtres et priorités. */
static void test_plain_equals_classic(void)
{
    static const int MODES[] = { 0, 1, 2, 3, 7, 9 };
    for (unsigned round = 0; round < 60; round++) {
        begin(MODES[round % 6]);
        for (unsigned i = 0; i < sizeof p.vram; i++)
            p.vram[i] = (uint8_t)(noise() & noise());
        for (unsigned i = 0; i < 256; i++)
            color(i, noise() & 0x7FFF);
        for (unsigned i = 0; i < sizeof p.oam; i++)
            p.oam[i] = (uint8_t)noise();
        for (uint16_t reg = 0x2123; reg <= 0x2132; reg++)
            set(reg, (int)noise());
        for (uint16_t reg = 0x210D; reg <= 0x2114; reg++)
            set2(reg, (int)noise());
        for (uint16_t reg = 0x211B; reg <= 0x2120; reg++)
            set2(reg, (int)noise() & 0x3FF);
        /* Moitié puis fondu : la console arrondit deux fois, la toile une seule. L'un ou l'autre, donc. */
        set(0x2100, p.registers[0x31] & 0x40 ? 15 : 15 - (int)(round % 5));
        set(0x2101, (int)noise());
        set(0x2106, round % 4 ? 0 : (int)noise());
        draw(PLAIN, NULL);
        CHECK(same());
    }
}

/* Un escalier à 45 degrés devient une pente ; un carré garde ses bords, et rien ne change de place. */
static void test_edges_are_smoothed(void)
{
    begin(1);
    set(0x212C, 1);
    color(1, GREEN);
    for (unsigned row = 0; row < 8; row++)         /* triangle : row + 1 points par ligne */
        p.vram[32 + 2 * row] = (uint8_t)(0xFF00 >> (row + 1));
    p.vram[0x2000 + 2 * (32 * 2 + 2)] = 2;         /* tuile 2, ses deux premiers plans à l'adresse 64 */
    p.vram[0x2000 + 2 * (32 * 1 + 1)] = 1;
    draw(NICE, NULL);
    unsigned steps = 0, left = 8 * 4;
    for (unsigned y = 8 * 4 + 4; y < 15 * 4; y++) {
        unsigned width = 0;
        while (width < 40 && BIG(left + width, y - 4) == wide(GREEN))
            width++;
        unsigned plain = (y - 8 * 4) / 4 * 4 + 4 - 4;
        steps += width % 4 != 0;
        CHECK(width + 4 >= plain && width <= plain + 8);
    }
    CHECK(steps > 8);
    draw((canvas_options){ .fine = true }, NULL);
    CHECK(same());
}

/* Fenêtre dont le bord gauche avance de quatre points par ligne : à la taille HD, un point par ligne HD. */
static void test_windows_are_smoothed(void)
{
    begin(1);
    color(0, 0);
    set2(0x2132, 0x3F);
    set(0x2132, 0xE0);
    set(0x2132, 0x3F);                             /* couleur fixe rouge */
    set(0x2131, 0x20);                             /* ajoutée au fond */
    set(0x2130, 0x10);                             /* seulement dans la fenêtre de couleur */
    set(0x2125, 0x20);
    channels[0] = (ppu_channel){ .control = 1, .target = 0x26, .table = 0 };
    for (unsigned y = 0; y < 100; y++) {
        uint8_t *line = memory + 3 * y;
        line[0] = 1;
        line[1] = (uint8_t)(4 + y * 2);
        line[2] = 250;
    }
    memory[300] = 0;
    for (unsigned fine = 0; fine < 2; fine++) {
        draw((canvas_options){ .fine = fine }, NULL);
        unsigned different = 0, last = 0;
        for (unsigned y = 40; y < 300; y++) {
            unsigned left = 0;
            while (left < CANVAS_WIDTH && BIG(left, y) != wide(RED))
                left++;
            CHECK(left >= last);
            different += left != last;
            last = left;
        }
        CHECK(fine ? different > 250 : different <= 66);
        CHECK(fine || same());
    }
    memset(memory, 0, sizeof memory);
}

/* Mode 7 réduit de moitié : la console saute un point de la carte sur deux, la toile les montre tous. */
static void test_floor_has_more_detail(void)
{
    begin(7);
    set(0x212C, 1);
    color(1, RED);
    color(2, BLUE);
    for (unsigned i = 0; i < 64; i++)              /* colonnes rouges et bleues, d'un point */
        p.vram[2 * i + 1] = i & 1 ? 1 : 2;
    set2(0x211B, 0x200);
    set2(0x211E, 0x200);
    draw(NICE, NULL);
    unsigned red = 0, other = 0;
    for (unsigned x = 0; x < 400; x++) {
        red += BIG(x, 100) == wide(RED);
        other += classic[25 * PPU_WIDTH + x / 4] == RED;
    }
    CHECK(red > 190 && red < 210);
    CHECK(other == 0 || other == 400);
}

/* --- Dessins */

static uint8_t file[512];
static size_t file_size;

static void put(size_t at, uint32_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; i++)
        file[at + i] = (uint8_t)(value >> 8 * i);
}

/* Une image de 8 × 4 points HD, ancre au milieu en bas : moitié gauche de la couleur 1, moitié droite de la couleur 2. */
static void pack_make(uint32_t name)
{
    memset(file, 0, sizeof file);
    memcpy(file, "HDPACK3\n", 8);
    put(8, 1, 4);
    put(16, name, 4);
    file[20] = 4;
    file[21] = 2;
    put(22, 8, 2);
    put(24, 4, 2);
    put(26, 4, 2);
    put(28, 4, 2);
    put(32, 40, 4);
    put(36, 48, 4);
    memcpy(file + 40, (uint8_t[]){ 255, 0, 0, 0, 0, 0, 255, 0 }, 8);
    for (unsigned y = 0; y < 4; y++)
        put(48 + 4 * y, 64, 4);
    memcpy(file + 64, (uint8_t[]){ 0, 8, 1, 1, 1, 1, 2, 2, 2, 2, 0, 0 }, 12);
    file_size = 76;
}

static void test_drawing_replaces_its_sprites(void)
{
    hd_pack pack;
    uint32_t name = HD_OBJECT(1, 2, 3);
    pack_make(name);
    CHECK(!pack_open(&pack, file, file_size));
    begin(1);
    set(0x212C, 0x11);
    color(0x81, GREEN);
    for (unsigned i = 0; i < 16; i++)
        p.vram[32 + i] = i & 1 ? 0 : 0xFF;         /* tuile 1, pleine */
    for (unsigned i = 0; i < 2; i++)               /* deux sprites au même endroit ; le second est celui de l'image */
        memcpy(p.oam + 4 * i, (uint8_t[]){ (uint8_t)(100 + 40 * i), 50, 1, 0x30 }, 4);
    shown = (hd_drawing){ .count = 1, .items = { { .name = name, .x = 140, .y = 60, .flags = 0x30, .first = 1, .count = 1 } } };
    draw(NICE, &pack);
    CHECK(BIG(401, 204) == wide(GREEN) && BIG(561, 210) == 0);         /* le premier reste, le second a disparu */
    CHECK(BIG(556, 236) == 0xFF0000 && BIG(559, 239) == 0xFF0000 && BIG(560, 236) == 0x0000FF && BIG(563, 239) == 0x0000FF);
    CHECK(!BIG(555, 237) && !BIG(564, 237) && !BIG(560, 235) && !BIG(560, 240));
    shown.items[0].flags = 0xF0;                   /* retournée dans les deux sens : l'ancre ne bouge pas */
    draw(NICE, &pack);
    CHECK(BIG(556, 240) == 0x0000FF && BIG(563, 243) == 0xFF0000 && !BIG(560, 239));
    shown.items[0] = (hd_drawn){ .name = name, .x = 101, .y = 52, .flags = 0x30, .first = 1, .count = 1 };
    draw(NICE, &pack);
    CHECK(BIG(404, 206) == wide(GREEN));           /* derrière le premier sprite */
    shown.items[0].name++;
    draw(PLAIN, &pack);
    CHECK(same());                                 /* image absente du paquet : rien n'est remplacé */
}

/* Combattant transformé. Sans dessin à lui, la couleur partagée est teinte du côté des cheveux, pas du côté de la peau ; sinon, son dessin. */
static void test_formed(void)
{
    enum { HAIR = 3, SKIN = 2, SHARED = 4, NEW = 0xFF0000 };
    static hd_pack pack;
    static const uint8_t ROWS[8] = { HAIR, SHARED, SHARED, SHARED, 1, SHARED, SHARED, SKIN };   /* de gauche à droite ; 1 sépare */
    uint32_t name = HD_FIGHTER(0, 3);
    pack_make(HD_FORMED(name));
    CHECK(!pack_open(&pack, file, file_size));
    pack.form_count = 1;
    pack.forms[0] = (hd_form){ .character = 0, .hold = 30, .low_ki = 80, .hair = HAIR, .skin = SKIN, .tints = { { SHARED, { 255, 0, 0 } } } };
    for (unsigned player = 0; player < 2; player++) {
        unsigned palette = 0xC0 + 16 * player;
        begin(1);
        set(0x212C, 0x10);
        color(palette + 1, 0x7FFF);
        color(palette + SKIN, GREEN);
        color(palette + HAIR, BLUE);
        color(palette + SHARED, 0x1234);
        for (unsigned y = 0; y < 8; y++) {
            for (unsigned x = 0; x < 8; x++) {
                for (unsigned bit = 0; bit < 4; bit++)
                    p.vram[32 + 2 * y + (bit & 1) + 8 * (bit & 2)] |= (uint8_t)((ROWS[x] >> bit & 1) << (7 - x));
            }
        }
        memcpy(p.oam, (uint8_t[]){ 124, 100, 1, (uint8_t)(0x28 | player << 1) }, 4);
        shown = (hd_drawing){ .count = 1, .items = { { .name = HD_FIGHTER(0, 4), .x = 128, .y = 108, .flags = (uint8_t)(0x28 | player << 1), .first = 0, .count = 1 } } };
        draw(PLAIN, &pack);
        CHECK(same());                             /* pas transformé */
        shown.formed[!player] = true;
        draw(PLAIN, &pack);
        CHECK(same());                             /* c'est l'autre qui l'est */
        shown.formed[player] = true;
        for (unsigned large = 0; large < 2; large++) {
            draw((canvas_options){ .limited = true, .wide = large }, &pack);
            const uint32_t *row = big + 4 * 103 * (large ? CANVAS_WIDE : CANVAS_WIDTH) + 4 * (124 + (large ? PPU_MARGIN : 0));
            CHECK((row[4 * 0] & 0xFFFFFF) == wide(BLUE) && (row[4 * 1] & 0xFFFFFF) == NEW && (row[4 * 3] & 0xFFFFFF) == NEW);
            CHECK((row[4 * 5] & 0xFFFFFF) == wide(0x1234) && (row[4 * 6] & 0xFFFFFF) == wide(0x1234) && (row[4 * 7] & 0xFFFFFF) == wide(GREEN));
        }
        pack.forms[0].crown_first = pack.forms[0].crown_last = 4;
        pack.forms[0].crown_height = 4;            /* au-dessus, tout est aux cheveux */
        draw(PLAIN, &pack);
        CHECK(BIG(4 * 129, 4 * 103) == NEW && BIG(4 * 129, 4 * 107) == wide(0x1234));
        pack.forms[0].crown_height = 0;
        shown.items[0].name = name;
        draw(PLAIN, &pack);
        CHECK(BIG(4 * 128 - 2, 4 * 108 - 2) == 0xFF0000);
        shown.formed[player] = false;
        draw(PLAIN, &pack);
        CHECK(same());
    }
}

/* Un objet que contient le dessin du combattant disparaît avec lui, et reste sur une image d'origine, de même quand l'autre joueur a le même personnage. */
static void test_included_object(void)
{
    static hd_pack pack, with;
    static uint8_t kept[sizeof file];
    uint32_t drawn = HD_FIGHTER(0, 3);
    pack_make(drawn);
    memcpy(kept, file, file_size);
    CHECK(!pack_open(&pack, kept, file_size));
    memmove(file + 64, file + 40, file_size - 40); /* le même paquet, avec l'avis : une entrée de plus, sur la même image */
    file_size += 24;
    put(8, 2, 4);
    put(32, 64, 4);
    put(36, 72, 4);
    for (unsigned y = 0; y < 4; y++)
        put(72 + 4 * y, 88, 4);
    memcpy(file + 40, file + 16, 24);
    put(40, HD_INCLUDED(0, 5), 4);
    CHECK(!pack_open(&with, file, file_size));
    begin(1);
    set(0x212C, 0x10);
    color(0xC1, GREEN);
    for (unsigned y = 0; y < 8; y++)
        p.vram[32 + 2 * y] = 0xFF;
    memcpy(p.oam, (uint8_t[]){ 60, 60, 1, 0x28, 124, 100, 1, 0x28, 200, 100, 1, 0x28 }, 12);
    shown = (hd_drawing){ .count = 3, .items = { { .name = HD_OBJECT(0, 5, 0), .x = 130, .y = 108, .flags = 0x28, .first = 0, .count = 1 },
                                                 { .name = drawn, .x = 128, .y = 108, .flags = 0x28, .first = 1, .count = 1 },
                                                 { .name = HD_FIGHTER(0, 4), .x = 204, .y = 108, .flags = 0x2A, .first = 2, .count = 1 } } };
    draw(PLAIN, &pack);
    CHECK(BIG(4 * 62, 4 * 64) == wide(GREEN));     /* sans l'avis, l'objet reste */
    draw(PLAIN, &with);
    CHECK(BIG(4 * 62, 4 * 64) != wide(GREEN) && BIG(4 * 202, 4 * 104) == wide(GREEN));
    shown.items[0].x = 200;                        /* porté par l'autre, qui n'a pas de dessin */
    draw(PLAIN, &with);
    CHECK(BIG(4 * 62, 4 * 64) == wide(GREEN));
    shown.items[0].x = 130;
    shown.items[0].name = HD_OBJECT(0, 6, 0);
    draw(PLAIN, &with);
    CHECK(BIG(4 * 62, 4 * 64) == wide(GREEN));
}

/* Un plan de décor montre son dessin, qui défile comme lui et garde, tuile par tuile, la priorité de l'original ; hors d'un combat, rien ne change. */
static void test_stage_drawing(void)
{
    hd_pack pack;
    pack_make(HD_STAGE(5, 1));
    CHECK(!pack_open(&pack, file, file_size));
    begin(1);
    set(0x212C, 0x11);
    set2(0x210D, 1);
    color(0x81, GREEN);
    for (unsigned i = 0; i < 16; i++)
        p.vram[32 + i] = i & 1 ? 0 : 0xFF;
    for (unsigned row = 0; row < 32; row++)
        p.vram[0x2000 + 64 * row + 3] = 0x20;      /* deuxième colonne : tuile vide, mais devant */
    for (unsigned i = 0; i < 2; i++)
        memcpy(p.oam + 4 * i, (uint8_t[]){ (uint8_t)(8 * i), 50, 1, 0x20 }, 4);
    hd_w8(&machine, G_MODE, 0);
    shown.stage = 5;
    draw(PLAIN, &pack);
    CHECK(same());
    hd_w8(&machine, G_MODE, 1);
    draw((canvas_options){ .fine = true }, &pack);
    unsigned wrong = 0;
    for (unsigned y = 0; y < CANVAS_HEIGHT; y++) {
        for (unsigned x = 0; x < CANVAS_WIDTH; x++) {
            bool sprite = y >= 200 && y < 232 && (x < 28 || (x >= 60 && x < 64));  /* le fond avance d'un point : la deuxième colonne va de 7 à 14 */
            wrong += BIG(x, y) != (sprite ? wide(GREEN) : (x + 4) % 8 < 4 ? 0xFF0000u : 0x0000FFu);
        }
    }
    CHECK(!wrong);
    shown.stage = 6;
    draw(PLAIN, &pack);
    CHECK(same());                                 /* un autre décor n'a pas ce dessin */
    hd_w8(&machine, G_MODE, 0);
}

/* En perspective, chaque point HD prend le point du dessin où il tombe : un pas de moitié montre deux fois plus de détail. */
static void test_floor_drawing(void)
{
    hd_pack pack;
    pack_make(HD_STAGE(7, HD_FLOOR));
    CHECK(!pack_open(&pack, file, file_size));
    begin(7);
    set(0x212C, 0x01);
    set2(0x211B, 0x80);
    set2(0x211E, 0x100);
    hd_w8(&machine, G_MODE, 1);
    shown.stage = 7;
    draw(NICE, &pack);
    unsigned changes = 0, others = 0;
    for (unsigned x = 1; x < CANVAS_WIDTH; x++) {
        changes += BIG(x, 300) != BIG(x - 1, 300);
        others += BIG(x, 300) != 0xFF0000 && BIG(x, 300) != 0x0000FF;
    }
    CHECK(!others && changes >= 126 && changes <= 128);         /* 128 points de carte, un changement par point */
    hd_w8(&machine, G_MODE, 0);
}

/* Octets changés au hasard : refusé, ou lu sans sortir du fichier (à vérifier aussi avec -fsanitize=address). */
static void test_damaged_packs(void)
{
    begin(1);
    set(0x212C, 0x10);
    shown = (hd_drawing){ .count = 1, .items = { { .name = HD_OBJECT(1, 2, 3), .x = 140, .y = 60, .flags = 0x30, .first = 1, .count = 1 } } };
    unsigned refused = 0;
    for (unsigned round = 0; round < 400; round++) {
        pack_make(HD_OBJECT(1, 2, 3));
        file[noise() % file_size] = (uint8_t)noise();
        size_t size = round % 4 ? file_size : noise() % file_size;
        uint8_t *exact = malloc(size + 1);
        memcpy(exact, file, size);
        hd_pack pack;
        if (pack_open(&pack, exact, size))
            refused++;
        else if (round % 8 == 1)
            draw(NICE, &pack);
        free(exact);
    }
    CHECK(refused > 150 && refused < 400);
}

/* En 16/9 : hors du combat, l'image Classic entre deux bandes noires ; en combat, la même au milieu, et de chaque côté ce que la console montrerait si elle
 * était tournée par là. */
static void test_wide_picture(void)
{
    enum { ROWS = 3 };
    static uint16_t middle[PPU_WIDTH * PPU_HEIGHT], left[PPU_WIDTH * PPU_HEIGHT], right[PPU_WIDTH * PPU_HEIGHT];
    for (unsigned round = 0; round < 12; round++) {
        bool seven = round % 3 == 2;
        begin(seven ? 7 : 1);
        for (unsigned i = 0; i < sizeof p.vram; i++)
            p.vram[i] = (uint8_t)(noise() & noise());
        for (unsigned i = 0; i < 256; i++)
            color(i, noise() & 0x7FFF);
        set(0x2107, 0x11);                         /* plan de 512 points */
        set(0x212C, 0x01);
        set2(0x211B, 0x100);
        set2(0x211C, seven ? 0x40 : 0);
        int across = 130 + (int)round;             /* ni l'un ni l'autre des bords */
        uint16_t *pictures[ROWS] = { middle, left, right };
        static const int TURN[ROWS] = { 0, -PPU_MARGIN, PPU_MARGIN };
        for (unsigned i = 0; i < ROWS; i++) {
            set2(0x210D, across + TURN[i]);
            draw(PLAIN, NULL);
            memcpy(pictures[i], classic, sizeof classic);
        }
        set2(0x210D, across);
        hd_w16(&machine, 0x0560, across);
        for (int fight = 0; fight < 2; fight++) {
            hd_w8(&machine, G_MODE, fight);
            draw(LARGE, NULL);
            bool good = true;
            for (int y = 0; y < PPU_HEIGHT; y++) {
                const uint16_t *m = middle + y * PPU_WIDTH, *l = left + y * PPU_WIDTH, *r = right + y * PPU_WIDTH;
                for (int x = 0; x < PPU_WIDTH; x++)
                    good &= LARGE_BIG(x, y * CANVAS_SCALE) == wide(m[x]);
                for (int x = 0; x < PPU_MARGIN; x++) {
                    good &= LARGE_BIG(x - PPU_MARGIN, y * CANVAS_SCALE) == (fight ? wide(l[x]) : 0);
                    good &= LARGE_BIG(PPU_WIDTH + x, y * CANVAS_SCALE) == (fight ? wide(r[PPU_WIDTH - PPU_MARGIN + x]) : 0);
                }
            }
            CHECK(good);
        }
    }
    hd_w8(&machine, G_MODE, 0);
}

/* Près du bord du décor, l'image s'arrête au bout du plan et les sprites glissent avec lui ; un plan lointain suit à son pas. */
static void test_wide_picture_stops_at_the_edge(void)
{
    begin(1);
    set(0x2107, 0x11);
    set(0x212C, 0x11);
    color(1, RED);
    color(0x81, GREEN);
    for (unsigned i = 0; i < 16; i++)
        p.vram[32 + i] = i & 1 ? 0 : 0xFF;         /* tuile 1, pleine */
    for (unsigned i = 0; i < 32; i++)
        p.vram[0x2000 + 64 * i] = 1;               /* la première colonne du décor */
    memcpy(p.oam, (uint8_t[]){ 100, 50, 1, 0x30 }, 4);
    hd_w8(&machine, G_MODE, 1);
    hd_w16(&machine, 0x0560, 10);
    set2(0x210D, 10);
    draw(LARGE, NULL);
    CHECK(canvas.shift == PPU_MARGIN - 10);
    CHECK(LARGE_BIG(-PPU_MARGIN, 400) == wide(RED) && LARGE_BIG(-PPU_MARGIN + 7, 400) == wide(RED) && LARGE_BIG(-PPU_MARGIN + 8, 400) == 0);
    CHECK(LARGE_BIG(100 - canvas.shift, 51 * 4) == wide(GREEN) && LARGE_BIG(99 - canvas.shift, 51 * 4) == 0);
    hd_w8(&machine, G_MODE, 0);
}

/* Un sprite que l'original écarte à droite de son écran est dans l'image large, sauf si son image est remplacée par un dessin. */
static void test_wide_picture_shows_sprites_beyond(void)
{
    hd_pack pack;
    uint32_t name = HD_OBJECT(1, 2, 3);
    pack_make(name);
    CHECK(!pack_open(&pack, file, file_size));
    begin(1);
    set(0x212C, 0x10);
    color(0x81, GREEN);
    for (unsigned i = 0; i < 16; i++)
        p.vram[32 + i] = i & 1 ? 0 : 0xFF;
    shown = (hd_drawing){ .count = 1, .items = { { .name = name, .x = 280, .y = 60, .flags = 0x30 } }, .beyond_count = 1,
                          .beyond = { { .x = 270, .y = 50, .number = 1, .flags = 0x30 } } };
    hd_w8(&machine, G_MODE, 1);
    hd_w16(&machine, 0x0560, 128);
    draw(LARGE, NULL);
    CHECK(LARGE_BIG(270, 204) == wide(GREEN) && LARGE_BIG(277, 204) == wide(GREEN) && !LARGE_BIG(269, 204) && !LARGE_BIG(278, 204));
    draw(LARGE, &pack);
    CHECK(!LARGE_BIG(270, 204) && LARGE_BIG(279, 236) == 0xFF0000 && LARGE_BIG(280, 236) == 0x0000FF);
    draw(PLAIN, NULL);
    CHECK(same());                                 /* en 4/3, rien de tout cela */
    hd_w8(&machine, G_MODE, 0);
}

int main(void)
{
    static const uint8_t ROM[0x8000];              /* vide : les palettes de référence s'y cherchent et n'y sont pas */
    machine.rom = ROM;
    machine.rom_size = sizeof ROM;
    test_plain_equals_classic();
    test_edges_are_smoothed();
    test_windows_are_smoothed();
    test_floor_has_more_detail();
    test_drawing_replaces_its_sprites();
    test_formed();
    test_included_object();
    test_stage_drawing();
    test_floor_drawing();
    test_damaged_packs();
    test_wide_picture();
    test_wide_picture_stops_at_the_edge();
    test_wide_picture_shows_sprites_beyond();
    printf(failures ? "%d échec(s)\n" : "mode HD : tout est juste\n", failures);
    return failures != 0;
}
