#include "menu.h"
#include "compression.h"
#include "display.h"
#include "entries.h"
#include "sound.h"
#include "text_map.h"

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

void palettes_ask(hd_machine *m, const palette_place *places, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        palette_load(m, places[i].palette, places[i].to);
    hd_set8(m, G_TRANSFERS, 0x80);
}

void palettes_setup(hd_machine *m, const palette_place *places, unsigned count)
{
    palettes_ask(m, places, count);
    vram_queue_flush(m);
}

/* $02:BA1D — S-CPU. */
void backdrop_start(hd_machine *m)
{
    hdma_set_from(m, 1, 0x3101, 0x06D646, 2);
    display_set(m, P_CGWSEL, 1);
}

/* Les tuiles décodées et les deux cartes de texte. */
void text_layers_clear(hd_machine *m, uint32_t size)
{
    for (uint32_t i = 0; i < size; i++) {
        hd_w8(m, G_DECODED + i, 0);
        hd_w8(m, TEXT_MAP + i, 0);
        hd_w8(m, LINE_MAP + i, 0);
    }
}

/* Pour changer d'écran sans changer de mode. */
void screen_off(hd_machine *m)
{
    nmi_disable(m);
    display_off(m);
}

/* --- Luminosité et attentes */

static bool light_time(hd_machine *m)
{
    hd_add16(m, M_TIME, 1);
    return hd_r16(m, M_TIME) == hd_r16(m, M_FADE_PERIOD);
}

/* $02:881A — S-CPU. */
void light_raise(hd_machine *m)
{
    uint8_t light = hd_r8(m, P_INIDISP);
    if (light == 15)
        step_next(m);
    else
        display_set(m, P_INIDISP, (uint8_t)(light + 1));
}

/* $02:8833 — S-CPU. */
void light_lower(hd_machine *m)
{
    uint8_t light = hd_r8(m, P_INIDISP);
    if (!light)
        step_next(m);
    else
        display_set(m, P_INIDISP, (uint8_t)(light - 1));
}

static void light_change(hd_machine *m, void (*change)(hd_machine *))
{
    if (!light_time(m))
        return;
    change(m);
    hd_w16(m, M_FADE_PERIOD, 0);
    hd_w16(m, M_TIME, 0);
}

/* $02:87D4 — S-CPU. */
void light_up(hd_machine *m) { light_change(m, light_raise); }

/* $02:87F7 — S-CPU. */
void light_down(hd_machine *m) { light_change(m, light_lower); }

/* $02:884A — S-CPU. */
void step_wait(hd_machine *m) { light_change(m, step_next); }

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

void step_after(hd_machine *m, uint16_t frames)
{
    hd_w16(m, M_FADE_PERIOD, frames);
    step_wait(m);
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
