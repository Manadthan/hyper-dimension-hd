#include "stage.h"
#include "camera.h"
#include "compression.h"
#include "display.h"
#include "entries.h"
#include "game.h"

/* Compteurs de l'animation du décor. */
enum { CYCLES = 0x0576 };

/* $00:B667 — S-CPU. Choisit le décor. La table $00:BA4E dit s'il se joue en vol. */
void stage_set(hd_machine *m, uint8_t stage)
{
    int flight = hd_r16(m, 0x00BA4E + stage * 2u);
    hd_w16(m, G_STAGE, stage);
    hd_w16(m, 0x30A6, stage);
    hd_w16(m, G_FLIGHT, flight);
    hd_w16(m, 0x30A8, flight);
}

/* $00:BBC4 — S-CPU. Entrée du décor courant, 9 octets : ressource des tuiles, palette, adresse sur 24 bits de la carte,
 * réglages d'affichage, famille. Son adresse reste en $0000. */
uint32_t stage_entry(hd_machine *m)
{
    uint32_t entry = 0x00BBE0 + hd_r8(m, G_STAGE) * 9u;
    hd_w16(m, 0x00, (int)entry);
    hd_w16(m, 0x02, 0);
    return entry;
}

/* --- Mode 7 */

/* $00:9EEE — S-CPU. Tuiles de 4 plans de bits en $B7, taille en G_DECODED_SIZE : un octet par point en $7E:8000, couleurs
 * $20 à $2F. La taille double. */
void floor_tiles_unpack(hd_machine *m)
{
    uint32_t bank = (uint32_t)hd_r8(m, 0xB9) << 16, to = G_DECODED;
    int start = hd_r16(m, 0xB7), size = hd_r16(m, G_DECODED_SIZE);
    for (int tile = 0; tile < size; tile += 32) {
        for (int line = 0; line < 16; line += 2) {
            uint32_t from = bank | (uint16_t)(start + tile + line);
            int planes[4] = { hd_r8(m, from), hd_r8(m, from + 1), hd_r8(m, from + 16), hd_r8(m, from + 17) };
            for (int bit = 7; bit >= 0; bit--) {
                int color = 0x20;
                for (int plane = 0; plane < 4; plane++)
                    color |= (planes[plane] >> bit & 1) << plane;
                hd_w8(m, to++, color);
            }
        }
    }
    hd_w16(m, G_DECODED_SIZE, size * 2);
    hd_toil(m, (uint32_t)size * 384);              /* quatre plans par point, 48 impulsions chacun */
}

/* $00:9F7B — S-CPU. Carte de 64 × 64 cases, rangée par quarts de 32 : une case par octet en $7E, répétée pour faire 128
 * colonnes. */
void floor_map_unpack(hd_machine *m, uint16_t from, uint16_t to)
{
    for (int line = 0; line < 64; line++) {
        for (int column = 0; column < 32; column++, from = (uint16_t)(from + 2), to++) {
            uint8_t left = hd_r8(m, 0x7F0000 | from), right = hd_r8(m, 0x7F0000 + (uint32_t)from + 0x800);
            hd_w8(m, 0x7E0000 | to, left);
            hd_w8(m, 0x7E0040 + (uint32_t)to, left);
            hd_w8(m, 0x7E0020 + (uint32_t)to, right);
            hd_w8(m, 0x7E0060 + (uint32_t)to, right);
        }
        to = (uint16_t)(to + 0x60);
    }
}

/* $00:9F46 — S-CPU. En mode 7, la carte occupe les octets pairs de la mémoire vidéo et les tuiles les octets impairs. */
void floor_interleave(hd_machine *m)
{
    for (uint32_t i = 0; i < 0x2000; i++) {
        hd_w8(m, 0x7F0001 + 2 * i, hd_r8(m, G_DECODED + i));
        hd_w8(m, 0x7F0000 + 2 * i, hd_r8(m, G_DECODED + 0x4000 + i));
    }
}

/* --- Chargement */

static void set_words(hd_machine *m, const uint16_t *addresses, int count, int value)
{
    for (int i = 0; i < count; i++)
        hd_w16(m, addresses[i], value);
}

static void place_stage(hd_machine *m)
{
    background_scroll(m, 0, 0);
    camera_publish(m);
}

/* Plus bas à l'écran : ces décors ont un sol, les combattants y sont mis à la hauteur de vol. */
static void fighters_lower(hd_machine *m)
{
    hd_w8(m, PLAYER_1 + FT_SCREEN_Y + 1, 0xA8);
    hd_w8(m, PLAYER_2 + FT_SCREEN_Y + 1, 0xA8);
}

static void layered_table(hd_machine *m)
{
    hd_copy(m, 0x7E281D, 0x00BA8A, 9);
    hdma_set(m, 4, 0x1242, 0x7E281D);
    hd_set8(m, P_HDMA, 0x10);
    hd_w16(m, 0x0558, 0xFFF4);
}

/* $00:B889 — S-CPU. Famille 1 : décors 3 à 5. */
static void load_layers(hd_machine *m)
{
    layered_table(m);
    hd_w16(m, 0x0560, 0);
    place_stage(m);
    hd_w8(m, G_CAMERA_Y_INT, 8);
    fighters_lower(m);
}

/* $00:B8D7 — S-CPU. Famille 6 : décor 16. */
static void load_layers_centered(hd_machine *m)
{
    static const uint16_t PLANES[] = { 0x055C, 0x0560, 0x0566, 0x056A };
    layered_table(m);
    set_words(m, PLANES, 4, 0x80);
    place_stage(m);
    fighters_lower(m);
}

/* $00:B92C — S-CPU. Famille 2 : décors 6 à 8, un sol en perspective. */
static void load_floor(hd_machine *m)
{
    static const uint32_t MATRIX[4] = { 0x7E2000, 0x7E2202, 0x7E2404, 0x7E2606 }; /* deux tables, et leurs copies */
    static const uint16_t PLANES[] = { 0x055E, 0x0562, 0x0568, 0x055C };
    hd_copy(m, 0x7F4000, 0x7F0000, 0x2000);
    hd_w16(m, G_DECODED_SIZE, 0x1000);
    hd_w16(m, 0xB7, 0);
    hd_w8(m, 0xB9, 0x7F);
    floor_tiles_unpack(m);
    floor_map_unpack(m, 0x9000, 0xC000);
    floor_map_unpack(m, 0xA000, 0xD000);
    floor_interleave(m);
    m->hardware->write(m, 0x211A, 0);
    hd_w16(m, 0x35F4, 0x40);
    hd_w8(m, P_BG12NBA, 0x22);
    hd_copy(m, 0x7E29B0, 0x00BA9D, 0xA9);
    hd_out16(m, 0x4320, 0x0D43);
    hd_out16(m, 0x4322, 0x29B0);
    m->hardware->write(m, 0x4324, 0x7E);
    for (uint32_t i = 0; i < 0x188; i += 2) {
        for (int table = 0; table < 4; table++)
            hd_w16(m, MATRIX[table] + i, i < 6 ? hd_r16(m, 0x00BBBE + i) : 0);
    }
    for (unsigned channel = 3; channel < 5; channel++) {
        uint16_t base = (uint16_t)(0x4300 + channel * 16);
        hd_out16(m, base, channel == 3 ? 0x1B03 : 0x1D03);
        hd_out16(m, (uint16_t)(base + 2), channel == 3 ? 0x2000 : 0x2202);
        m->hardware->write(m, (uint16_t)(base + 4), 0x7E);
    }
    m->hardware->write(m, 0x4337, 0x7E);
    m->hardware->write(m, 0x4347, 0x7E);
    hd_w8(m, 0x7E2808, 0x7F);
    hd_w16(m, 0x7C, 0x80);
    set_words(m, PLANES, 4, 0x80);
    hd_w16(m, 0x0562, 0x7F);
    for (uint32_t i = 0; hd_r16(m, 0x00BB46 + 2 * i); i++)
        hd_w16(m, 0x05B1 + 4 * i, hd_r16(m, 0x00BB46 + 2 * i));
    hd_w16(m, 0x0566, 0);
    place_stage(m);
    hd_set8(m, P_HDMA, 0x18);
}

/* Valeurs de départ des animations de palettes ; rend la place de la palette du décor. */
static uint16_t cycles_start(hd_machine *m)
{
    static const uint8_t THREE[] = { 0x00, 0x08, 0x0C }, FIVE[] = { 0, 0, 4, 0, 10, 0, 0, 5, 0, 0 };
    int stage = hd_r8(m, G_STAGE);
    if (stage == 12) {
        for (uint32_t i = 0; i < sizeof THREE; i++)
            hd_w8(m, CYCLES + i, THREE[i]);
        return 0x60;
    }
    if (stage == 16 || stage == 17) {
        for (uint32_t i = 0; i < sizeof FIVE; i++)
            hd_w8(m, CYCLES + i, FIVE[i]);
    }
    return 0x40;
}

/* Tables lues par l'affichage à chaque ligne : fenêtres, défilement des trois plans, mode, choix des plans. */
static void line_tables_start(hd_machine *m)
{
    for (uint32_t i = 0; i < 4; i++)
        hd_w8(m, 0x7E2828 + i, hd_r8(m, 0x00BBBA + i));
    hd_w8(m, 0x7E28EC, hd_r8(m, 0x00BBBD));
    hd_w8(m, 0x7E29AD, 0);
    for (uint32_t i = 0; i < WINDOW_HALF; i += 2) {
        hd_w16(m, WINDOW_TOP + i, 0xFF);
        hd_w16(m, WINDOW_BOTTOM + i, 0xFF);
    }
    hdma_set(m, 0, 0x2601, 0x7E2828);
    hd_w8(m, P_TMW, 3);
    hd_copy(m, 0x7E29B0, 0x00BA93, 10);
    hd_copy(m, 0x7E2811, 0x00BBB0, 10);
    hd_out16(m, 0x4320, 0x0D42);
    hd_out16(m, 0x4322, 0x29B0);
    m->hardware->write(m, 0x4324, 0x7E);
    hd_out16(m, 0x4330, 0x0F42);
    hd_out16(m, 0x4332, 0x2811);
    m->hardware->write(m, 0x4334, 0x7E);
    m->hardware->write(m, 0x4327, 0x7E);
    m->hardware->write(m, 0x4337, 0x7E);
    hd_copy(m, 0x7E2808, 0x00BA83, 7);
    hdma_set(m, 5, 0x0540, 0x7E2808);
    hdma_set(m, 6, 0x2C40, 0x00BA72);
    hd_set8(m, P_HDMA, 0x6C);
}

/* $00:B683 — S-CPU. Charge le décor courant : tuiles, carte, palette, puis ce qui est propre à sa famille (table $00:B867).
 * Familles 0, 3, 4, 5 et 7 : rien d'autre que la position. */
void stage_load(hd_machine *m)
{
    resource_load(m, hd_r16(m, stage_entry(m)));
    vram_upload_7e8000(m, 0);
    hd_w8(m, P_BG12NBA, 0);
    lzss_decode(m, hd_r24(m, stage_entry(m) + 4));
    vram_upload_7e8000(m, 0x4000);
    uint16_t palette = hd_r16(m, stage_entry(m) + 2);
    palette_load(m, palette, cycles_start(m));
    hd_set8(m, G_TRANSFERS, 0x80);

    int display = hd_r8(m, stage_entry(m) + 7);
    hd_w8(m, P_BGMODE, display & 7);
    hd_w8(m, P_BG1SC, display >> 4 | 0x40);
    hd_w8(m, P_BG1SC + 1, (display >> 4 & 3) | 0x48);
    line_tables_start(m);
    hd_w8(m, P_TS, 0);
    hd_w16(m, 0x055A, 0);
    hd_w16(m, 0x0558, 0xFFE0);
    hd_clear8(m, 0x0528, 0x18);
    wait_vblank(m);
    m->hardware->write(m, 0x2112, 0);
    m->hardware->write(m, 0x2112, 0);
    hd_w16(m, 0x7C, 0);
    hd_w16(m, 0x80, 0);
    switch (hd_r8(m, stage_entry(m) + 8)) {
    case 1: load_layers(m); break;
    case 2: load_floor(m); break;
    case 6: load_layers_centered(m); break;
    default:                                       /* $00:B877 */
        hd_w16(m, 0x0560, 0x80);
        place_stage(m);
        break;
    }
}

/* --- Animation des palettes. Chaque image d'un cycle fait 16 couleurs. */

static void cycle_show(hd_machine *m, uint32_t images, int image, uint16_t to)
{
    uint32_t from = images + (uint32_t)image * 32;
    hd_w16(m, 0x00, (int)(from & 0xFFFF));
    hd_w16(m, 0x02, (int)(from >> 16));
    hd_w16(m, 0x03, 32);
    palette_load_entry(m, to);
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $00:C1A8 — S-CPU. Décor 12 : le même cycle de 16 images, à trois places et trois moments. */
static void animate_three(hd_machine *m)
{
    if (hd_r8(m, G_FRAME) & 3)
        return;
    for (uint32_t i = 0; i < 3; i++) {
        hd_add8(m, CYCLES + i, 1);
        cycle_show(m, 0x0AC5C7, hd_r8(m, CYCLES + i) & 15, (uint16_t)(0x80 + 0x20 * i));
    }
}

/* $00:C23C, $00:C248, $00:C254 — S-CPU. Décors 13 à 15 : 32 images, une toutes les 16 trames. */
static void animate_slow(hd_machine *m, uint32_t images)
{
    hd_add8(m, CYCLES + 1, 1);
    if (hd_r8(m, CYCLES + 1) & 15)
        return;
    hd_add8(m, CYCLES, 1);
    cycle_show(m, images, hd_r8(m, CYCLES) & 31, 0x80);
}

/* $00:C296 — S-CPU. Décors 16 et 17 : trois cycles à durées variables (table $00:C41F), deux de 14 images pour le seul
 * décor 16, un de 8 images. */
static void animate_many(hd_machine *m)
{
    for (uint32_t i = 0; i < 3; i++)
        hd_add8(m, CYCLES + 1 + 2 * i, 1);
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t image = CYCLES + 2 * i, time = image + 1;
        if (hd_r8(m, 0x00C41F + (hd_r8(m, image) & 15u)) >= hd_r8(m, time))
            continue;
        hd_add8(m, image, 1);
        hd_w8(m, time, 0);
        cycle_show(m, 0x9D8E40, hd_r8(m, image) & 15, (uint16_t)(0x40 + 0x20 * i));
    }
    if (hd_r8(m, G_STAGE) != 17 && !(hd_r8(m, CYCLES + 1) & 3)) {
        for (uint32_t i = 0; i < 2; i++) {
            int next = (uint8_t)(hd_r8(m, CYCLES + 6 + i) + 1);
            hd_w8(m, CYCLES + 6 + i, next < 14 ? next : 0);
        }
        for (uint32_t i = 0; i < 2; i++)
            cycle_show(m, 0x9D9040, hd_r8(m, CYCLES + 6 + i), (uint16_t)(0xA0 + 0x20 * i));
    }
    hd_add8(m, CYCLES + 8, 1);
    if (hd_r8(m, CYCLES + 8) >= 6) {
        hd_w8(m, CYCLES + 8, 0);
        hd_add8(m, CYCLES + 9, 1);
        cycle_show(m, 0x9D9200, hd_r8(m, CYCLES + 9) & 7, 0xE0);
    }
}

/* $00:C15F — S-CPU. Table $00:C182 : les décors 0 à 11 ne sont pas animés. */
void stage_animate(hd_machine *m)
{
    if (hd_r8(m, I_FLAGS) & 0x80)
        return;
    switch (hd_r8(m, G_STAGE)) {
    case 12: animate_three(m); break;
    case 13: animate_slow(m, 0x9D8080); break;
    case 14: animate_slow(m, 0x9D8500); break;
    case 15: animate_slow(m, 0x9D8980); break;
    case 16:
    case 17: animate_many(m); break;
    default: break;
    }
}
