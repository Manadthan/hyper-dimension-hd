#include "engine.h"

#include "beams.h"
#include "collisions.h"
#include "compression.h"
#include "frame.h"
#include "game.h"
#include "matrix.h"
#include "modes.h"
#include "object_tools.h"
#include "sprites.h"
#include "startup.h"
#include "zoom.h"

#include <string.h>

/* --- Mémoires vues par les transferts */

static uint8_t memory_read(const void *context, uint32_t address) { return hd_r8(context, address); }

void engine_draw(hd_engine *e)
{
    ppu_channel channels[PPU_CHANNELS];
    for (unsigned i = 0; i < PPU_CHANNELS; i++) {
        const uint8_t *r = &e->dma[16 * i];
        channels[i] = (ppu_channel){ r[0], r[1], r[4], r[7], (uint16_t)(r[2] | r[3] << 8) };
    }
    e->m.accesses = NULL;                          /* l'affichage ne prend pas de temps au jeu */
    if (e->painter)
        ppu_walk(&e->ppu, channels, e->hdma, memory_read, &e->m, e->painter, e->painter_owner);
    else
        ppu_draw(&e->ppu, channels, e->hdma, memory_read, &e->m, e->picture);
    e->m.accesses = e->work.main;
}

/* --- SA-1 : chaque commande finit avant que le S-CPU reprenne. */

static void sprite_command(hd_machine *m, void (*draw)(hd_machine *, const hd_sprite *))
{
    const hd_sprite sprite = { hd_r24(m, 0x3000), hd_r8(m, 0x3003), hd_r16(m, 0x300F), hd_r16(m, 0x3014), hd_r16(m, 0x3012), 0 };
    draw(m, &sprite);
}

/* Une commande est faite d'un coup, parce que le S-CPU en attend d'ordinaire la fin. Il n'attend pas les rayons : il publie aussitôt la caméra
 * ($00:BF6D), et le SA-1, qui commence par vider ses tables, lit déjà la nouvelle. Ils se font donc à l'accès suivant à un registre. */
static void beams_finish(hd_engine *e)
{
    if (!e->beams_wait)
        return;
    e->beams_wait = false;
    uint32_t *accesses = e->m.accesses;
    e->m.accesses = e->work.sa1[14];
    sa1_command_14_beams(&e->m);
    e->m.accesses = accesses;
}

static void hardware_sa1(hd_machine *m, uint8_t command)
{
    beams_finish((hd_engine *)m);
    engine_work *work = &((hd_engine *)m)->work;
    m->accesses = work->sa1[command & 15];
    switch (command) {
    case 2: sa1_command_02_hide_sprites(m); break;
    case 3: sa1_command_03_draw_fight(m); break;
    case 4: sa1_command_04_matrix(m); break;
    case 5: sprite_command(m, sa1_sprite_composite); break;
    case 7: sa1_command_07_lzss(m); break;
    case 9: sa1_command_09_bitmap(m); break;
    case 10: sa1_command_10_collisions(m); break;
    case 11: sa1_command_11_rle(m); break;
    case 12: sa1_command_12_matrix_single(m); break;
    case 13: sa1_command_13_lz16(m); break;
    case 14: ((hd_engine *)m)->beams_wait = true; break;
    case 15: sprite_command(m, sa1_sprite_composite_top); break;
    default: break;
    }
    m->accesses = work->main;
}

/* L'OAM vient d'être envoyée : les images relevées pendant la trame sont à l'écran, sauf celles que d'autres sprites ont remplacées depuis. */
static void drawing_publish(hd_engine *e)
{
    uint8_t places[HD_DRAWN_MAX];
    e->shown.count = e->shown.beyond_count = 0;
    e->shown.stage = e->m.wram[G_STAGE];
    forms_show(&e->forms, &e->shown);
    for (unsigned i = 0; i < e->prepared.count; i++) {
        const hd_drawn *d = &e->prepared.items[i];
        const uint8_t *o = &e->ppu.oam[4 * d->first];
        places[i] = HD_DRAWN_MAX;
        if (d->count && (o[0] | (uint32_t)o[1] << 8 | (uint32_t)o[2] << 16 | (uint32_t)o[3] << 24) != d->mark)
            continue;
        places[i] = (uint8_t)e->shown.count;
        e->shown.items[e->shown.count++] = *d;
    }
    for (unsigned i = 0; i < e->prepared.beyond_count; i++) {
        hd_beyond b = e->prepared.beyond[i];
        b.item = places[b.item];
        if (b.item < HD_DRAWN_MAX)
            e->shown.beyond[e->shown.beyond_count++] = b;
    }
}

/* --- Registres du S-CPU */

static void dma_run(hd_engine *e, uint8_t channels)
{
    static const uint8_t PATTERNS[8][4] = { { 0, 0, 0, 0 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 },
                                            { 0, 1, 2, 3 }, { 0, 1, 0, 1 }, { 0, 0, 0, 0 }, { 0, 0, 1, 1 } };
    e->m.accesses = e->work.dma;
    for (unsigned i = 0; i < 8; i++) {
        if (!(channels >> i & 1))
            continue;
        uint8_t *r = &e->dma[16 * i];
        uint32_t size = (uint32_t)(r[5] | r[6] << 8), bank = (uint32_t)r[4] << 16;
        uint16_t source = (uint16_t)(r[2] | r[3] << 8);
        size = size ? size : 0x10000;
        for (uint32_t k = 0; k < size; k++) {
            ppu_write(&e->ppu, (uint16_t)(0x2100 | (uint8_t)(r[1] + PATTERNS[r[0] & 7][k & 3])), memory_read(&e->m, bank | source));
            if (!(r[0] & 0x08))
                source = (uint16_t)(source + (r[0] & 0x10 ? -1 : 1));
        }
        if (r[1] == 0x04)
            drawing_publish(e);
        r[2] = (uint8_t)source;
        r[3] = (uint8_t)(source >> 8);
        r[5] = r[6] = 0;
    }
    e->m.accesses = e->work.main;
}

/* Instant présent, pour le processeur sonore. */
static uint64_t sound_now(hd_engine *e)
{
    uint64_t now = e->clock + (uint64_t)work_clocks(&e->work, e->loading);
    e->reached = now > e->reached ? now : e->reached;
    return sound_cycles(e->reached);
}

/* Les octets lus et écrits pendant un envoi se comptent à part. */
static void work_follows(hd_engine *e)
{
    e->m.accesses = processor_receives(&e->sound) ? e->work.upload : processor_listens(&e->sound) ? e->work.voice : e->work.main;
}

static void hardware_write(hd_machine *m, uint16_t reg, uint8_t value)
{
    hd_engine *e = (hd_engine *)m;
    beams_finish(e);
    if (reg < 0x2140) {
        ppu_write(&e->ppu, reg, value);
    } else if (reg < 0x2144) {
        e->work.port_writes++;
        processor_write(&e->sound, sound_now(e), reg & 3, value);
        work_follows(e);
    } else if (reg == 0x4200) {
        e->loading |= !(value & 0x80);
    } else if (reg == 0x420B) {
        dma_run(e, value);
    } else if (reg == 0x420C) {
        e->hdma = value;
    } else if (reg >= 0x4300 && reg < 0x4380) {
        e->dma[reg - 0x4300] = value;
    }
    /* Le reste règle la cartouche ou les ports des manettes au démarrage, ou va sans effet dans un registre de calcul. */
}

static uint8_t hardware_read(hd_machine *m, uint16_t reg)
{
    hd_engine *e = (hd_engine *)m;
    beams_finish(e);
    if (reg >= 0x2140 && reg < 0x2144) {
        ++*(processor_receives(&e->sound) ? &e->work.upload_reads : &e->work.port_reads);
        uint8_t value = processor_read(&e->sound, sound_now(e), reg & 3);
        work_follows(e);
        return value;
    }
    switch (reg) {
    case 0x213E: return 0x01;
    case 0x213F: return 0x03;                      /* console à 60 images par seconde */
    case 0x4210: return 0x82;
    case 0x4212: e->vblank = !e->vblank; return e->vblank ? 0x80 : 0;
    case 0x4218: case 0x421A: return (uint8_t)e->pads[(reg - 0x4218) / 2];
    case 0x4219: case 0x421B: return (uint8_t)(e->pads[(reg - 0x4218) / 2] >> 8);
    default: return 0;
    }
}

static const hd_hardware HARDWARE = { hardware_write, hardware_read, hardware_sa1 };

/* --- Marche */

static uint32_t crc32(const uint8_t *data, uint32_t size)
{
    uint32_t crc = 0xFFFFFFFF;
    for (uint32_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++)
            crc = crc >> 1 ^ (0xEDB88320 & (0u - (crc & 1)));
    }
    return ~crc;
}

bool engine_knows(const uint8_t *rom, uint32_t rom_size)
{
    enum { KNOWN_SIZE = 0x300000 };
    return rom_size == KNOWN_SIZE && crc32(rom, rom_size) == 0xF4AB1557;
}

engine_status engine_init(hd_engine *e, const uint8_t *rom, uint32_t rom_size)
{
    if (!engine_knows(rom, rom_size))
        return ENGINE_BAD_ROM;
    memset(e, 0, sizeof *e);
    ppu_init(&e->ppu);
    e->m.rom = rom;
    e->m.rom_size = rom_size;
    e->m.hardware = &HARDWARE;
    e->m.accesses = e->work.main;
    e->m.drawing = &e->prepared;
    processor_init(&e->sound);
    return ENGINE_OK;
}

/* Le travail d'une trame se fait ici d'un coup, à l'instant où l'image commence. Interrompu, le précédent finira plus tard d'autant. */
static void work_end(hd_engine *e)
{
    sound_now(e);
    uint64_t spent = e->reached - e->clock;
    e->busy = (e->busy > e->clock ? e->busy : e->clock) + spent;
}

static void work_begin(hd_engine *e)
{
    e->work = (engine_work){ .transfers = e->hdma != 0 };
    e->m.accesses = e->work.main;
    e->loading = false;
    e->reached = e->clock;
}

void engine_boot(hd_engine *e)
{
    work_begin(e);
    sa1_reset(&e->m);
    game_boot(&e->m);
    e->loading = true;
    work_end(e);
}

void engine_at(hd_engine *e, uint32_t image) { e->clock = (uint64_t)image * PICTURE_CLOCKS; }

void engine_frame(hd_engine *e, uint16_t pad_1, uint16_t pad_2, bool late)
{
    e->pads[0] = late ? pad_1 : forms_pad(&e->forms, &e->m, 0, pad_1);
    e->pads[1] = late ? pad_2 : forms_pad(&e->forms, &e->m, 1, pad_2);
    work_begin(e);
    hd_w8(&e->m, G_FRAME_BUSY, late ? 0xFF : 0);
    /* Le travail interrompu est déjà fait ici, mais pas sur la console : changer de décor lui prend jusqu'à quarante images, et il ne règle les
     * transferts par ligne du nouveau qu'à la fin. D'ici là, l'interruption renvoie ceux de l'ancien. */
    uint8_t sent = hd_r8(&e->m, P_HDMA_SENT);
    if (late)
        hd_w8(&e->m, P_HDMA_SENT, e->hdma);
    else
        forms_before(&e->forms, &e->m);
    frame_interrupt(&e->m);
    if (late)
        hd_w8(&e->m, P_HDMA_SENT, sent);
    else
        forms_after(&e->forms, &e->m);
    hd_w8(&e->m, G_FRAME_BUSY, 0);
    work_end(e);
}

void engine_listen(hd_engine *e)
{
    e->sample_count = processor_samples(&e->sound, sound_cycles(e->clock + PICTURE_CLOCKS), e->samples, ENGINE_SAMPLES);
}

engine_step_kind engine_step(hd_engine *e, uint16_t pad_1, uint16_t pad_2)
{
    engine_step_kind kind = e->busy <= e->clock ? ENGINE_PLAYED : e->loading ? ENGINE_LOADING : ENGINE_LATE;
    if (kind == ENGINE_PLAYED && mode_draws_random(hd_r8(&e->m, G_FRAME_MODE))) {
        for (uint64_t waited = e->clock - e->busy; waited >= RANDOM_CLOCKS; waited -= RANDOM_CLOCKS)
            random_step(&e->m);
    }
    if (kind != ENGINE_LOADING)
        engine_frame(e, pad_1, pad_2, kind == ENGINE_LATE);
    engine_draw(e);
    engine_listen(e);
    e->clock += PICTURE_CLOCKS;
    return kind;
}
