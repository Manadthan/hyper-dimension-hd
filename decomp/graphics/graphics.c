#include "graphics.h"
#include "entries.h"
#include "game.h"

/* $01:8382 — S-CPU. Tuiles de l'image courante, si elles ne sont pas déjà là : décompression, puis envoi à prévoir. */
void fighter_graphics_load(hd_machine *m, uint16_t fighter)
{
    uint32_t list = hd_r24(m, fighter + 0x1Cu);
    uint16_t number = hd_r16(m, list + (uint16_t)(hd_r16(m, fighter + FT_IMAGE) * 2));
    if (number == hd_r16(m, fighter + FT_GRAPHICS))
        return;
    hd_w16(m, fighter + FT_GRAPHICS, number);
    resource_entry(m, number);
    bool second = fighter != PLAYER_1;
    uint32_t transfer = second ? 0x94 : 0x8D;      /* adresse en VRAM, source sur 24 bits, taille */
    hd_w16(m, I_ARGUMENT, hd_r16(m, 0x00));
    hd_w16(m, I_ARGUMENT + 2, hd_r16(m, 0x02));
    hd_w16(m, I_ARGUMENT + 4, second ? 0x0A00 : 0);
    m->hardware->sa1(m, 0x0D);
    hd_w16(m, transfer + 2, second ? 0x7600 : 0x6C00);
    hd_w16(m, transfer + 4, 0);
    hd_w16(m, transfer + 5, hd_r16(m, 0x30A4));
    hd_w16(m, transfer, second ? 0x7000 : 0x6000);
    hd_set8(m, G_TRANSFERS, second ? 2 : 1);
}

/* $01:8369 — S-CPU. */
void fighter_graphics_update(hd_machine *m, uint16_t fighter)
{
    int image = hd_r16(m, fighter + FT_IMAGE);
    if (image != hd_r16(m, fighter + FT_IMAGE_SHOWN)) {
        hd_w16(m, fighter + FT_IMAGE_SHOWN, image);
        fighter_graphics_load(m, fighter);
    }
    hd_w16(m, fighter + 0x48u, hd_r16(m, fighter + FT_PHASE));
}
