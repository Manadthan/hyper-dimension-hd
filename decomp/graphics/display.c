#include "display.h"
#include "game.h"

static void send(hd_machine *m, uint16_t reg, int value)
{
    m->hardware->write(m, reg, (uint8_t)value);
}

/* $00:969B — S-CPU. Attend le début du prochain retour de balayage. */
void wait_vblank(hd_machine *m)
{
    while (m->hardware->read(m, 0x4212) & 0x80) {
    }
    while (!(m->hardware->read(m, 0x4212) & 0x80)) {
    }
}

/* $00:967C — S-CPU. Autorise l'interruption d'affichage. */
void nmi_enable(hd_machine *m)
{
    hd_set8(m, P_NMITIMEN, 0x80);
    send(m, 0x4200, hd_r8(m, P_NMITIMEN));
    hd_w8(m, 0x3E, 0);
}

/* $00:9619 — S-CPU. Envoie les copies des registres d'affichage. */
void display_registers_send(hd_machine *m)
{
    static const struct { uint16_t reg, copy; } PAIRS[] = {
        { 0x2105, P_BGMODE }, { 0x2107, P_BG1SC }, { 0x2109, P_BG3SC }, { 0x210B, P_BG12NBA }, { 0x2123, P_W12SEL }
    }, WINDOWS[] = {
        { 0x2126, P_WH0 }, { 0x2128, P_WH2 }, { 0x212C, P_TM }, { 0x212E, P_TMW }, { 0x2130, P_CGWSEL }
    };
    send(m, 0x2101, hd_r8(m, P_OBJSEL));
    for (int i = 0; i < 5; i++)
        hd_out16(m, PAIRS[i].reg, hd_r16(m, PAIRS[i].copy));
    send(m, 0x2125, hd_r8(m, P_WOBJSEL));
    for (int i = 0; i < 5; i++)
        hd_out16(m, WINDOWS[i].reg, hd_r16(m, WINDOWS[i].copy));
    for (uint32_t i = 3; i-- > 0;)
        send(m, 0x2132, hd_r8(m, P_COLDATA + i));
    send(m, 0x2133, hd_r8(m, P_SETINI));
}

void display_color_send(hd_machine *m, uint8_t color)
{
    hd_w8(m, P_COLDATA, color);
    send(m, 0x2132, color);
}

/* Table à deux niveaux : ses données sont dans la même banque qu'elle. */
void hdma_set(hd_machine *m, unsigned channel, uint16_t mode_and_register, uint32_t table)
{
    uint16_t base = (uint16_t)(0x4300 + channel * 16);
    hd_out16(m, base, mode_and_register);
    hd_out16(m, (uint16_t)(base + 2), (uint16_t)table);
    send(m, (uint16_t)(base + 4), (uint8_t)(table >> 16));
    send(m, (uint16_t)(base + 7), (uint8_t)(table >> 16));
}

/* --- Mémoire vidéo */

static void vram_send(hd_machine *m, uint16_t to, uint32_t from, uint16_t size)
{
    hd_out16(m, 0x4370, 0x1801);
    hd_out16(m, 0x4372, (uint16_t)from);
    send(m, 0x4374, (uint8_t)(from >> 16));
    hd_out16(m, 0x4375, size);
    hd_out16(m, 0x2116, to);
    send(m, 0x420B, 0x80);
}

static void palette_send(hd_machine *m, uint8_t first, uint16_t from, uint16_t size)
{
    send(m, 0x2121, first);
    hd_out16(m, 0x4372, from);
    hd_out16(m, 0x4375, size);
    hd_out16(m, 0x4370, 0x2200);
    send(m, 0x4374, 0);
    send(m, 0x420B, 0x80);
}

/* $00:A21C — S-CPU. Exécute les envois annoncés par G_TRANSFERS. Les demandes ne sont pas toutes rangées dans le même ordre. */
void vram_queue_flush(hd_machine *m)
{
    int wanted = hd_r8(m, G_TRANSFERS);
    if (wanted & 0x80)
        palette_send(m, 0, G_PALETTES, 0x200);
    else if (wanted & 0x40)
        palette_send(m, hd_r8(m, 0x9B), hd_r16(m, 0x9D), hd_r16(m, 0x9F));
    if (wanted & 1)
        vram_send(m, hd_r16(m, 0x8D), hd_r24(m, 0x8F), hd_r16(m, 0x92));
    if (wanted & 2)
        vram_send(m, hd_r16(m, 0x94), hd_r24(m, 0x96), hd_r16(m, 0x99));
    if (wanted & 4)
        vram_send(m, hd_r16(m, 0xA4), hd_r24(m, 0xA1), hd_r16(m, 0xA6));
    if (wanted & 8)
        vram_send(m, 0x3840, 0x7F7080, 0x80);      /* barres et nombres de ki */
    if (wanted & 0x10)
        vram_send(m, hd_r16(m, 0xAB), hd_r24(m, 0xA8), hd_r16(m, 0xAD));
    hd_w8(m, G_TRANSFERS, 0);
}

/* $00:A35A — S-CPU. Envoie les données décompressées. Pendant un combat, elles vont dans un tampon en $7F, que l'étape de
 * chargement envoie ensuite par morceaux. */
void vram_upload_7e8000(hd_machine *m, uint16_t to)
{
    uint16_t size = hd_r16(m, G_DECODED_SIZE);
    if (hd_r8(m, G_UPLOAD_LATER)) {
        hd_copy(m, 0x7F0000 | (uint16_t)(to * 2), G_DECODED, size);
        return;
    }
    hd_out16(m, 0x2116, to);
    hd_out16(m, 0x4370, 0x1801);
    hd_out16(m, 0x4375, size);
    hd_out16(m, 0x4372, (uint16_t)G_DECODED);
    send(m, 0x4374, 0x7E);
    send(m, 0x420B, 0x80);
}

/* --- Fenêtres : un bord gauche et un bord droit par ligne. $00FF (tout) devient d'abord vide, d'un côté. */

/* $00:A3D0 — S-CPU. Le bord gauche recule de 24 points. */
void windows_open_left(hd_machine *m)
{
    hd_w16(m, 0x00, 0x18);
    for (uint32_t i = 0; i < 2 * WINDOW_HALF; i += 2) {
        uint32_t line = i < WINDOW_HALF ? WINDOW_TOP + i : WINDOW_BOTTOM + i - WINDOW_HALF;
        uint16_t sides = hd_r16(m, line), moved = (uint16_t)(sides - 0x18);
        hd_w16(m, line, sides == 0x00FF ? 0xFFFF : moved < 0xFF00 ? 0xFF00 : moved);
    }
}

/* $00:A40A — S-CPU. Le bord droit avance de 24 points. */
void windows_open_right(hd_machine *m)
{
    hd_w16(m, 0x00, 0x1800);
    for (uint32_t i = 0; i < 2 * WINDOW_HALF; i += 2) {
        uint32_t line = i < WINDOW_HALF ? WINDOW_TOP + i : WINDOW_BOTTOM + i - WINDOW_HALF;
        int sides = hd_r16(m, line);
        hd_w16(m, line, sides == 0x00FF ? 0 : sides + 0x1800 > 0xFFFF ? 0xFF00 : sides + 0x1800);
    }
}

/* --- Fondus. Les couleurs d'origine sont gardées $0200 octets après la palette. */
enum { SAVED = 0x200 };

/* $0D:DF40 — S-CPU. Garde les couleurs avant un fondu, qui partira de la luminosité `level`. */
void palette_save(hd_machine *m, uint16_t from, uint16_t to, uint8_t level)
{
    hd_copy(m, G_PALETTES + SAVED + (uint32_t)from, G_PALETTES + (uint32_t)from, (uint32_t)(to - from));
    hd_set8(m, G_TRANSFERS, 0x80);
    hd_w8(m, G_FADE_LEVEL, level);
}

void palette_restore(hd_machine *m, uint16_t from, uint16_t to)
{
    hd_copy(m, G_PALETTES + (uint32_t)from, G_PALETTES + SAVED + (uint32_t)from, (uint32_t)(to - from));
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $0D:DF64 — S-CPU. Une étape de fondu ; vrai quand la luminosité visée était déjà atteinte. */
bool palette_fade_step(hd_machine *m, const palette_fade *fade)
{
    int level = hd_r8(m, G_FADE_LEVEL);
    if (level == fade->target) {
        if (!fade->down)
            palette_restore(m, fade->from, fade->to);
        hd_set8(m, G_TRANSFERS, 0x80);
        return true;
    }
    send(m, 0x4207, 0);        /* écrit sans raison visible, par un registre de calcul écrit sur deux octets */
    int factor = (level * 16) & 0xFF;
    for (uint32_t at = fade->from; at < fade->to; at += 2) {
        int color = hd_r16(m, G_PALETTES + SAVED + at);
        int red = (color & 31) * factor >> 8, green = (color >> 5 & 31) * factor >> 8, blue = (color >> 10 & 31) * factor >> 8;
        hd_w16(m, G_PALETTES + at, red | green << 5 | blue << 10);
    }
    hd_set8(m, G_TRANSFERS, 0x80);
    if (fade->down) {
        level = (uint8_t)(level - fade->step);
        level = level & 0x80 ? 0 : level;
        level = level < fade->target ? fade->target : level;
    } else {
        level = (uint8_t)(level + fade->step);
        level = level < fade->target ? level : fade->target;
    }
    hd_w8(m, G_FADE_LEVEL, level);
    return false;
}
