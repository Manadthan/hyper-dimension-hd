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

/* $01:84B3 — S-CPU. Tuiles de la ressource `number`, à envoyer en VRAM à l'adresse `to` : place des techniques. */
void fighter_extra_graphics_load(hd_machine *m, uint16_t fighter, uint16_t number, uint16_t to)
{
    bool second = fighter != PLAYER_1;
    uint32_t transfer = second ? 0x94 : 0x8D;
    resource_entry(m, number);
    hd_w16(m, transfer + 2, hd_r16(m, 0x00));
    hd_w16(m, transfer + 4, hd_r16(m, 0x02));
    hd_w16(m, transfer + 5, hd_r16(m, 0x03));
    hd_w16(m, transfer, to);
    hd_set8(m, G_TRANSFERS, second ? 2 : 1);
}

/* $01:84EF — S-CPU. Palette des techniques d'un combattant. */
void fighter_extra_palette_load(hd_machine *m, uint16_t fighter, uint16_t number)
{
    palette_load(m, number, fighter == PLAYER_1 ? 0x100 : 0x120);
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $01:8418 — S-CPU. Remet les tuiles et la palette de techniques propres au personnage. */
void fighter_extra_restore(hd_machine *m, uint16_t fighter)
{
    uint32_t character = hd_r8(m, fighter) * 2u;
    fighter_extra_graphics_load(m, fighter, hd_r16(m, 0x01848B + character), fighter == PLAYER_1 ? 0x6800 : 0x7800);
    if ((hd_r8(m, G_MODE) & 0x7F) < 4)
        fighter_extra_palette_load(m, fighter, hd_r16(m, 0x01849F + character));
}

/* $0D:E041 — S-CPU. Met une palette de 16 couleurs, à `at` octets, à une couleur unie. L'ancienne est gardée $0200 octets
 * plus loin. */
void fighter_palette_flash(hd_machine *m, uint16_t fighter, uint16_t color, uint16_t at)
{
    uint32_t palette = G_PALETTES + (uint32_t)(uint16_t)(fighter == PLAYER_1 ? at : at + 0x20);
    for (uint32_t i = 0; i < 32; i += 2) {
        hd_w16(m, palette + 0x200 + i, hd_r16(m, palette + i));
        hd_w16(m, palette + i, color);
    }
    hd_set8(m, G_TRANSFERS, 0x80);
}
