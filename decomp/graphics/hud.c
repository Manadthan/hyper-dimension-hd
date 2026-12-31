#include "hud.h"
#include "compression.h"
#include "display.h"
#include "entries.h"
#include "game.h"

/* Une case de la carte fait 2 octets : le numéro de tuile puis ses attributs, laissés tels quels. Une ligne en fait 32. */
enum { MAP = 0x7F0000, LINE = 0x40, RIGHT_SIDE = 0x70A0 };

/* $00:C5FC — S-CPU. Trois chiffres hauts de deux tuiles. Le ki ne dépasse pas 400 : au-delà de 999, l'original ne garde que
 * le reste de la division par 1000. */
void hud_ki_number(hd_machine *m, uint16_t ki, uint16_t at)
{
    int digits[3] = { ki / 100 % 10, ki / 10 % 10, ki % 10 };
    for (uint16_t i = 0; i < 3; i++) {
        uint32_t cell = MAP | (uint16_t)(at + 2 * i);
        hd_w8(m, cell, digits[i] * 2 + 0x3E);
        hd_w8(m, cell + LINE, digits[i] * 2 + 0x3F);
    }
}

static int take(int *left, int most)
{
    int taken = *left < most ? *left : most;
    *left -= taken;
    return taken;
}

/* $00:C62D — S-CPU. Barre de dix tuiles : 5 points, huit fois 8 points, puis 5. Elle vaut la moitié du ki, moins un point.
 * Celle du joueur 2 est la même, retournée. */
void hud_ki_bar(hd_machine *m, uint16_t ki, uint16_t at)
{
    int left = ki / 2 > 1 ? ki / 2 - 1 : ki != 0;
    if (left > 0xFF)
        left = 0xFF;
    uint8_t tiles[10];
    tiles[0] = hd_r8(m, 0x00C6C9 + (uint32_t)take(&left, 5));
    for (int i = 1; i < 9; i++)
        tiles[i] = hd_r8(m, 0x00C6CF + (uint32_t)take(&left, 8));
    tiles[9] = hd_r8(m, 0x00C6D8 + (uint32_t)take(&left, 5));
    bool mirrored = at + 18 >= RIGHT_SIDE;
    for (int i = 0; i < 10; i++)
        hd_w8(m, MAP | (uint16_t)(at + 2 * i), tiles[mirrored ? 9 - i : i]);
}

/* $00:C6DE — S-CPU. Couleur de la barre : fixe à partir de 81 points de ki ; en dessous, elle change toutes les 3 trames. */
void hud_ki_color(hd_machine *m, uint16_t ki, uint16_t color)
{
    static const uint16_t BLINK[] = { 0x000C, 0x37FF, 0x0ABF, 0x00DC };
    hd_w16(m, (uint32_t)G_PALETTES + color, ki > 80 ? 0x37FF : BLINK[hd_r16(m, G_FRAME) % 12 / 3]);
}

/* $00:C57D — S-CPU. Le ki affiché rejoint le ki réel d'un point par trame. */
void hud_ki_update(hd_machine *m)
{
    for (uint32_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter += 0x100) {
        int ki = hd_r16(m, fighter + FT_KI), shown = hd_r16(m, fighter + FT_KI_SHOWN);
        if (ki != shown)
            hd_w16(m, fighter + FT_KI_SHOWN, shown + (shown < ki ? 1 : -1));
    }
    hud_ki_number(m, hd_r16(m, PLAYER_1 + FT_KI_SHOWN), 0x7082);
    hud_ki_bar(m, hd_r16(m, PLAYER_1 + FT_KI_SHOWN), 0x708A);
    hud_ki_number(m, hd_r16(m, PLAYER_2 + FT_KI_SHOWN), 0x70B8);
    hud_ki_bar(m, hd_r16(m, PLAYER_2 + FT_KI_SHOWN), 0x70A2);
}

/* $00:C5CE — S-CPU. Couleurs 10 et 14 de la première palette, envoyées à la CGRAM si aucun autre envoi n'est prévu. */
void hud_ki_colors(hd_machine *m)
{
    hud_ki_color(m, hd_r16(m, PLAYER_1 + FT_KI_SHOWN), 0x14);
    hud_ki_color(m, hd_r16(m, PLAYER_2 + FT_KI_SHOWN), 0x1C);
    if (hd_r8(m, G_TRANSFERS) & 0xC0)
        return;
    hd_w16(m, 0x9D, G_PALETTES);
    hd_w16(m, 0x9B, 0);
    hd_w16(m, 0x9F, 0x20);
    hd_set8(m, G_TRANSFERS, 0x40);
}

/* $00:C731 — S-CPU. Nombre de recharges : une tuile en haut, deux en bas ; à droite, ces deux-là sont échangées et la tuile
 * du haut est dans la seconde case. */
void hud_recharge_number(hd_machine *m, uint16_t count, uint16_t at)
{
    uint32_t cell = MAP | at;
    bool right = at >= RIGHT_SIDE;
    int tile = (count & 0xFF) * 3 + 0x17;
    hd_w8(m, cell + (right ? 2 : 0), tile);
    hd_w8(m, cell + LINE + (right ? 2 : 0), tile + 1);
    hd_w8(m, cell + LINE + (right ? 0 : 2), tile + 2);
}

/* $00:C71C — S-CPU. */
void hud_recharge_update(hd_machine *m)
{
    hud_recharge_number(m, hd_r16(m, PLAYER_1 + 0x66), 0x7088);
    hud_recharge_number(m, hd_r16(m, PLAYER_2 + 0x66), 0x70B4);
}

/* --- Mise en place */

/* $00:C4B5 — S-CPU. Écrit un nom, 9 tuiles de la table $00:C511. Celui du joueur 2 est poussé contre le bord droit. En mode
 * histoire, le personnage 8 porte un autre nom. */
void hud_name(hd_machine *m, uint8_t character, uint16_t at)
{
    enum { TILES = 9, SECOND_NAME = 0x70E2 };
    if (!hd_r8(m, G_DEMO) && !hd_r8(m, G_GAME_TYPE) && character == 8)
        character = 10;
    for (uint32_t i = 0; i < TILES; i++)
        hd_w8(m, MAP + at + 2 * i, hd_r8(m, 0x00C511 + character * 9u + i));
    if (at + 2 * TILES < SECOND_NAME)
        return;
    while (!hd_r8(m, MAP + SECOND_NAME + 2 * (TILES - 1))) {
        for (uint32_t i = TILES - 1; i > 0; i--)
            hd_w8(m, MAP + SECOND_NAME + 2 * i, hd_r8(m, MAP + SECOND_NAME + 2 * (i - 1)));
        hd_w8(m, MAP + SECOND_NAME, 0);
    }
}

/* $00:C4A5 — S-CPU. */
void hud_names(hd_machine *m)
{
    hud_name(m, hd_r8(m, PLAYER_1), 0x70CC);
    hud_name(m, hd_r8(m, PLAYER_2), 0x70E2);
}

/* $00:C430 — S-CPU. Tuiles, carte et palette de l'affichage. Dans les suites de décors 4, 9, 14 et 16, un bit d'attribut
 * de la carte est retiré : l'affichage n'y est plus prioritaire. */
void hud_load(hd_machine *m)
{
    int circuit = hd_r8(m, G_CIRCUIT);
    resource_load(m, 0x0F);
    vram_upload_7e8000(m, 0x3000);
    lzss_decode(m, 0x00A441);
    if (circuit == 4 || circuit == 9 || circuit == 14 || circuit == 16) {
        for (uint32_t i = 0; i < 0x780; i += 2)
            hd_clear8(m, G_DECODED + 0x81 + i, 0x20);
    }
    vram_upload_7e8000(m, 0x3800);
    hud_names(m);
    hud_ki_update(m);
    hud_recharge_update(m);
    palette_load(m, 0x0F, 0);
    hd_set8(m, G_TRANSFERS, 0x88);
    hd_w8(m, P_BG34NBA, 3);
    hd_w8(m, P_BG3SC, 0x38);
}
