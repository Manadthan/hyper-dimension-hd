/* Mode HD sur des images et un paquet fabriqués. Ne demande pas la ROM. */
#include "canvas.h"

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
static uint32_t big[CANVAS_WIDTH * CANVAS_HEIGHT];

#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)
#define BIG(x, y) (big[(y) * CANVAS_WIDTH + (x)] & 0xFFFFFF)

enum { RED = 31, GREEN = 31 << 5, BLUE = 31 << 10 };
static const canvas_options PLAIN = { .limited = true }, NICE = { .smooth = true, .fine = true };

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
    memcpy(file, "HDPACK1\n", 8);
    put(8, 1, 4);
    put(12, name, 4);
    file[16] = 4;
    file[17] = 2;
    put(18, 8, 2);
    put(20, 4, 2);
    put(22, 4, 2);
    put(24, 4, 2);
    put(26, 34, 4);
    put(30, 42, 4);
    memcpy(file + 34, (uint8_t[]){ 255, 0, 0, 0, 0, 0, 255, 0 }, 8);
    for (unsigned y = 0; y < 4; y++)
        put(42 + 4 * y, 58, 4);
    memcpy(file + 58, (uint8_t[]){ 0, 8, 1, 1, 1, 1, 2, 2, 2, 2, 0, 0 }, 12);
    file_size = 70;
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

int main(void)
{
    test_plain_equals_classic();
    test_edges_are_smoothed();
    test_windows_are_smoothed();
    test_floor_has_more_detail();
    test_drawing_replaces_its_sprites();
    test_damaged_packs();
    printf(failures ? "%d échec(s)\n" : "mode HD : tout est juste\n", failures);
    return failures != 0;
}
