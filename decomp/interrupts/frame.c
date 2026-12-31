#include "frame.h"
#include "display.h"
#include "game.h"
#include "modes.h"
#include "sound.h"
#include "stage_change.h"

static void send(hd_machine *m, uint16_t reg, uint8_t value)
{
    m->hardware->write(m, reg, value);
}

/* $00:96B2 — S-CPU. Boutons tenus et boutons qui viennent d'être enfoncés, une fois la lecture automatique finie. */
void pads_read(hd_machine *m)
{
    while (m->hardware->read(m, 0x4212) & 1) {
    }
    for (uint16_t pad = 0; pad < 4; pad += 2) {
        uint16_t reg = (uint16_t)(0x4218 + pad);
        uint16_t now = (uint16_t)(m->hardware->read(m, reg) | m->hardware->read(m, (uint16_t)(reg + 1)) << 8);
        hd_w16(m, G_NEW_PADS + pad, now & ~hd_r16(m, G_HELD_PADS + pad));
        hd_w16(m, G_HELD_PADS + pad, now);
    }
}

static void sprites_send(hd_machine *m)
{
    hd_out16(m, 0x4370, 0x0400);
    hd_out16(m, 0x4372, I_OAM);
    send(m, 0x4374, 0);
    hd_out16(m, 0x4375, 0x220);
    hd_out16(m, 0x2102, 0);
    send(m, 0x420B, 0x80);
}

static void display_on(hd_machine *m)
{
    send(m, 0x212C, hd_r8(m, P_TM));
    send(m, 0x2100, hd_r8(m, P_INIDISP));
    send(m, 0x4200, hd_r8(m, P_NMITIMEN));
}

static void voice_frame(hd_machine *m)
{
    voice_refill(m);
    voice_step(m);
}

/* La trame précédente n'est pas finie : rien n'avance, sauf les bandes de vitesse et la voix. */
static void frame_late(hd_machine *m)
{
    send(m, 0x420C, hd_r8(m, P_HDMA_SENT));
    display_on(m);
    speed_lines_step(m);
    if (!hd_r8(m, G_SOUND_BUSY))
        voice_frame(m);
}

/* $00:9342 — S-CPU. Envois vers la mémoire vidéo, écran éteint, puis manettes, trame du mode et sons. Une nouvelle interruption
 * peut arriver avant la fin. Quand le mode change, l'original vide la pile : la fin de la trame n'a pas lieu. */
void frame_interrupt(hd_machine *m)
{
    m->hardware->read(m, 0x4210);
    send(m, 0x2100, 0x80);
    if (hd_r8(m, G_FRAME_BUSY)) {
        frame_late(m);
        return;
    }
    send(m, 0x420C, 0);
    vram_queue_flush(m);
    sprites_send(m);
    send(m, 0x420C, hd_r8(m, P_HDMA));
    scroll_send(m);
    display_on(m);
    hd_w8(m, P_HDMA_SENT, hd_r8(m, P_HDMA));

    hd_add8(m, G_FRAME_BUSY, -1);
    pads_read(m);
    hd_w16(m, I_OAM_NEXT, I_OAM);
    int mode = mode_frame(m);
    if (mode != NO_MODE) {
        mode_start(m, mode);
        return;
    }
    sprites_finish(m);
    hd_add8(m, G_SOUND_BUSY, 1);
    sound_queue_flush(m);
    hd_w8(m, G_SOUND_BUSY, 0);
    hd_add16(m, G_FRAME, 1);
    hd_add16(m, 0x30DA, 1);
    for (uint32_t i = 0; i < 3; i++) {             /* trames depuis la dernière répétition d'un bouton tenu */
        hd_add8(m, G_REPEAT_TIMES_1 + i, 1);
        hd_add8(m, G_REPEAT_TIMES_2 + i, 1);
    }
    if ((hd_r8(m, G_FRAME_MODE) & 0x3F) != MODE_FIGHT) {
        hd_add8(m, G_SOUND_BUSY, 1);
        voice_frame(m);
        hd_w8(m, G_SOUND_BUSY, 0);
    }
    hd_w16(m, G_FRAME_BUSY, 0);
}
