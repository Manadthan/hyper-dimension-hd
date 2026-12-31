#include "menu.h"
#include "compression.h"
#include "display.h"
#include "entries.h"
#include "sound.h"

bool pressed(const hd_machine *m, unsigned player, uint16_t buttons)
{
    return hd_r16(m, G_NEW_PADS + player * 2) & buttons;
}

bool pressed_any(const hd_machine *m, uint16_t buttons) { return pressed(m, 0, buttons) || pressed(m, 1, buttons); }

void step_next(hd_machine *m) { hd_add8(m, M_STEP, 1); }

void variables_clear(hd_machine *m)
{
    for (uint32_t at = MENU_VARIABLES; at < MENU_VARIABLES_END; at++)
        hd_w8(m, at, 0);
}

/* --- Sons et tuiles */

void music_stop(hd_machine *m)
{
    hd_w8(m, 0x066F, 0xFF);
    sound_restart(m);
}

void music_begin(hd_machine *m, uint8_t music)
{
    music_samples_load(m, music);
    music_load(m, music);
    music_play(m, 1);
}

void music_change(hd_machine *m, uint8_t music)
{
    music_stop(m);
    music_begin(m, music);
}

void tiles_load(hd_machine *m, uint32_t source, uint16_t to)
{
    lzss_decode(m, source);
    vram_upload_7e8000(m, to);
}

void palettes_setup(hd_machine *m, const palette_place *places, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        palette_load(m, places[i].palette, places[i].to);
    hd_set8(m, G_TRANSFERS, 0x80);
    vram_queue_flush(m);
}

/* --- Luminosité */

static bool light_time(hd_machine *m)
{
    hd_add16(m, M_TIME, 1);
    return hd_r16(m, M_TIME) == hd_r16(m, M_FADE_PERIOD);
}

static void light_change(hd_machine *m, int last, int by)
{
    if (!light_time(m))
        return;
    int light = hd_r8(m, P_INIDISP);
    if (light == last)
        step_next(m);
    else
        display_set(m, P_INIDISP, (uint8_t)(light + by));
    hd_w16(m, M_FADE_PERIOD, 0);
    hd_w16(m, M_TIME, 0);
}

/* $02:87D4 — S-CPU. */
void light_up(hd_machine *m) { light_change(m, 15, 1); }

/* $02:87F7 — S-CPU. */
void light_down(hd_machine *m) { light_change(m, 0, -1); }

void light_up_every(hd_machine *m, uint16_t period)
{
    hd_w16(m, M_FADE_PERIOD, period);
    light_up(m);
}

void light_down_every(hd_machine *m, uint16_t period)
{
    hd_w16(m, M_FADE_PERIOD, period);
    light_down(m);
}

int leave_to(hd_machine *m, int mode)
{
    if (hd_r8(m, G_FRAME) & 7)
        return NO_MODE;
    int light = hd_r8(m, P_INIDISP) & 15;
    if (light == 0)
        return mode;
    if (light == 15)
        music_fade(m);
    hd_add8(m, P_INIDISP, -1);
    return NO_MODE;
}

/* --- Mosaïque, une trame sur deux */

/* $02:8A19 — S-CPU. */
void mosaic_grow(hd_machine *m)
{
    uint8_t mosaic = hd_r8(m, P_MOSAIC);
    if (mosaic >= 0x84)
        step_next(m);
    else if (!(hd_r8(m, G_FRAME) & 1))
        display_set(m, P_MOSAIC, (uint8_t)((mosaic + 0x10) | 4));
}

/* $02:89ED — S-CPU. Au menu des options, éclaire aussi la première ligne. */
void mosaic_shrink(hd_machine *m)
{
    uint8_t mosaic = hd_r8(m, P_MOSAIC);
    if (!mosaic) {
        step_next(m);
        if (hd_r8(m, M_STEP) == 0x0D)
            hd_w16(m, O_LINE, 0);
    } else if (!(hd_r8(m, G_FRAME) & 1)) {
        uint8_t next = (uint8_t)(mosaic - 0x10);
        display_set(m, P_MOSAIC, next & 0x80 ? 0 : next);
    }
}
