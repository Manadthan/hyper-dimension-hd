#include "entries.h"
#include "compression.h"
#include "game.h"

/* Les deux fonctions « entry » laissent l'entrée trouvée en $0000 : les appelants l'y lisent. */
enum { ENTRY = 0x0000 };

/* $00:995B — S-CPU. value × factor, avec les multiplicateurs de la console. Produit sur 24 bits en $04, $07 mis à 0. */
uint32_t multiply_8x16(hd_machine *m, uint8_t factor, uint16_t value)
{
    uint32_t product = (uint32_t)factor * value;
    hd_w16(m, 0x04, (uint16_t)product);
    hd_w16(m, 0x06, (int)(product >> 16));
    return product;
}

/* $00:B265 — S-CPU. Copie l'entrée de 11 octets d'une ressource : graphismes (24 bits), taille (0 = compressé),
 * palette (24 bits), taille de la palette, un octet. */
void resource_entry(hd_machine *m, uint16_t number)
{
    uint32_t from = 0x088000 + (uint16_t)(multiply_8x16(m, 11, number));
    for (uint32_t i = 0; i < 11; i++)
        hd_w8(m, ENTRY + i, hd_r8(m, from + i));
}

/* $00:B2AB — S-CPU. Place les données d'une ressource en $7E:8000, décompressées, et leur taille en G_DECODED_SIZE. */
void resource_load(hd_machine *m, uint16_t number)
{
    resource_entry(m, number);
    uint32_t source = hd_r24(m, ENTRY);
    uint16_t size = hd_r16(m, ENTRY + 3), at = 0;
    if (!size) {
        lzss_decode(m, source);
        return;
    }
    do {
        hd_w16(m, G_DECODED + at, hd_r16(m, source + at));
        at = (uint16_t)(at + 2);
    } while (at < size);
    hd_w16(m, G_DECODED_SIZE, at);
}

/* $00:B2D6 — S-CPU. Entrée de 5 octets d'une palette : adresse sur 24 bits, taille (0 = compressé). */
void palette_entry(hd_machine *m, uint16_t number)
{
    uint32_t from = 0x098000 + (uint16_t)(multiply_8x16(m, 5, number));
    for (uint32_t i = 0; i < 5; i++)
        hd_w8(m, ENTRY + i, hd_r8(m, from + i));
}

/* $00:B303 — S-CPU, partie commune à $00:B2F9 et $00:B2FC. Copie la palette décrite en $0000 à la place `to` du tampon. */
void palette_load_entry(hd_machine *m, uint16_t to)
{
    uint32_t source = hd_r24(m, ENTRY);
    uint16_t size = hd_r16(m, ENTRY + 3), at = 0;
    if (!size) {
        lzss_decode(m, source);
        source = G_DECODED;
        size = hd_r16(m, G_DECODED_SIZE);
    }
    do {
        hd_w16(m, G_PALETTES + (uint32_t)to + at, hd_r16(m, source + at));
        at = (uint16_t)(at + 2);
    } while (at < size);
}

/* $00:B2FC — S-CPU. */
void palette_load(hd_machine *m, uint16_t number, uint16_t to)
{
    palette_entry(m, number);
    palette_load_entry(m, to);
}

/* $0D:D7E5 — S-CPU. Donnée d'un coup : table $3D:8000 par personnage, puis par état à partir de $90 ; chaque liste contient
 * des entrées de 6 octets classées par phase. Rend l'adresse qui suit l'octet de phase retenu. */
uint32_t move_data_find(const hd_machine *m, uint8_t character, uint8_t state, uint8_t phase)
{
    const uint32_t bank = 0x3D0000;
    uint16_t states = hd_r16(m, 0x3D8000 + character * 2u);
    uint16_t list = hd_r16(m, bank + states + (uint16_t)((state - 0x90) * 2)), at = 0;
    for (;;) {
        int limit = hd_r8(m, bank + list + at++);
        if (limit == 0xFF || limit >= phase)
            return bank | (uint16_t)(list + at);
        at = (uint16_t)(at + 5);
    }
}
