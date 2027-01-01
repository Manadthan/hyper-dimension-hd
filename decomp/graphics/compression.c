#include "compression.h"
#include "game.h"

/* Arguments des commandes SA-1, en I-RAM. */
enum { ARG_SOURCE = 0x3000, ARG_OFFSET = 0x3004, RESULT_END = 0x3028, RESULT_SIZE = 0x30A4, BUFFER = 0x6C00 };

/* Une référence remonte avant le début des données : zéros à écrire avant de reprendre à la position 0.
 * Le compteur d'origine tient sur 8 bits signés, d'où un seul zéro au-delà de 129. */
static int leading_zeros(int position)
{
    int count = (uint8_t)~position;
    return count > 0x80 ? 1 : count + 1;
}

/* $00:D7C8 — S-CPU. Taille sur 16 bits, puis groupes de 8 éléments annoncés par un octet de drapeaux (bit bas d'abord) :
 * octet tel quel, ou référence (longueur - 3 sur 4 bits, distance sur 12 bits). Écrit en $7E:8000.
 * La taille reste dans G_DECODED_SIZE. */
void lzss_decode(hd_machine *m, uint32_t source)
{
    uint32_t bank = source & 0xFF0000;
    uint16_t from = (uint16_t)source;
    uint16_t size = hd_r16(m, bank | from), to = 0;
    int flags = 0, left = 0;
    from = (uint16_t)(from + 2);
    hd_w16(m, G_DECODED_SIZE, size);
    do {
        if (!left) {
            flags = hd_r8(m, bank | from++);
            left = 8;
        }
        left--;
        bool literal = flags & 1;
        flags >>= 1;
        if (literal) {
            hd_w8(m, G_DECODED + to++, hd_r8(m, bank | from++));
            continue;
        }
        uint16_t reference = hd_r16(m, bank | from);
        int count = (reference & 15) + 3, copy = (int16_t)(to - (reference >> 4));
        from = (uint16_t)(from + 2);
        if (copy < 0) {
            for (int zeros = leading_zeros(copy); zeros && count; zeros--, count--)
                hd_w8(m, G_DECODED + to++, 0);
            copy = 0;
        }
        while (count--)
            hd_w8(m, G_DECODED + to++, hd_r8(m, G_DECODED + (uint32_t)copy++));
    } while (to < size);
    hd_toil(m, size * 35u);
}

/* $00:8A68 — SA-1, commande 7. Même format que $00:D7C8, vers la BW-RAM en $6C00 + décalage. */
void sa1_command_07_lzss(hd_machine *m)
{
    uint32_t source = hd_r24(m, ARG_SOURCE), bank = source & 0xFF0000;
    uint16_t from = (uint16_t)source, start = (uint16_t)(BUFFER + hd_r16(m, ARG_OFFSET)), to = start;
    uint16_t size = hd_r16(m, bank | from), end = (uint16_t)(start + size);
    int flags = 0, left = 0;
    from = (uint16_t)(from + 2);
    hd_w16(m, RESULT_SIZE, size);
    hd_w16(m, RESULT_END, end);
    do {
        if (!left) {
            flags = hd_r8(m, bank | from++);
            left = 8;
        }
        left--;
        bool literal = flags & 1;
        flags >>= 1;
        if (literal) {
            hd_w8(m, to++, hd_r8(m, bank | from++));
            continue;
        }
        uint16_t reference = hd_r16(m, bank | from);
        int count = (reference & 15) + 3, position = to - start, copy = (int16_t)(position - (reference >> 4));
        from = (uint16_t)(from + 2);
        if (copy < 0) {
            for (int zeros = leading_zeros(copy); zeros && count; zeros--, count--)
                hd_w8(m, to++, 0);
            if (!count)
                continue;
            copy = hd_r16(m, ARG_OFFSET);
        }
        for (uint16_t at = (uint16_t)(copy | BUFFER); count--; at++)
            hd_w8(m, to++, hd_r8(m, at));
    } while (to < end);
}

/* $00:8E01 — SA-1, commande 11. Taille, puis suites de mots : octet de tête, bit 7 = un mot répété, sinon mots tels quels ;
 * les 7 bits bas donnent le nombre de mots moins un. */
void sa1_command_11_rle(hd_machine *m)
{
    uint32_t source = hd_r24(m, ARG_SOURCE);
    uint16_t to = hd_r16(m, ARG_OFFSET), size = hd_r16(m, source), end = (uint16_t)(to + size);
    source += 2;
    hd_w16(m, RESULT_SIZE, size);
    hd_w16(m, RESULT_END, end);
    do {
        int head = hd_r8(m, source++);
        for (int count = (head & 0x7F) + 1; count; count--) {
            hd_w16(m, BUFFER + (uint32_t)to, hd_r16(m, source));
            to = (uint16_t)(to + 2);
            if (!(head & 0x80))
                source += 2;
        }
        if (head & 0x80)
            source += 2;
    } while (to < end);
}

/* $00:8E5A — SA-1, commande 13. Comme la précédente, avec un troisième cas : bit 7 = copie de mots déjà écrits
 * (distance - 1 sur 7 bits, longueur - 1 dans l'octet suivant, en mots) ; bit 6 = mot répété. */
void sa1_command_13_lz16(hd_machine *m)
{
    uint32_t source = hd_r24(m, ARG_SOURCE);
    uint16_t to = hd_r16(m, ARG_OFFSET), size = hd_r16(m, source), end = (uint16_t)(to + size);
    source += 2;
    hd_w16(m, RESULT_SIZE, size);
    hd_w16(m, RESULT_END, end);
    do {
        int head = hd_r8(m, source++);
        if (head & 0x80) {
            uint16_t at = (uint16_t)(BUFFER + to), copy = (uint16_t)(at - ((head & 0x7F) + 1) * 2);
            int length = (hd_r8(m, source) + 1) * 2;
            source += 2;
            for (int i = 0; i < length; i++)
                hd_w8(m, at++, hd_r8(m, copy++));
            to = (uint16_t)(to + length);
            continue;
        }
        for (int count = (head & 0x3F) + 1; count; count--) {
            hd_w16(m, BUFFER + (uint32_t)to, hd_r16(m, source));
            to = (uint16_t)(to + 2);
            if (!(head & 0x40))
                source += 2;
        }
        if (head & 0x40)
            source += 2;
    } while (to < end);
}
