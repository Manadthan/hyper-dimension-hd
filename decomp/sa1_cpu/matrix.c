#include "matrix.h"
#include "arithmetic.h"
#include "game.h"

enum { SINE = 0x35ED, COSINE = 0x35F0 };      /* parties utiles des valeurs que calcule la caméra, 8 bits après la virgule */

/* Une échelle de la table, multipliée par le cosinus et par le sinus : A et B ; puis deux fois A (le bit de signe reste) et
 * deux fois la valeur absolue de B, au signe opposé à celui du sinus. */
static void matrix_line(hd_machine *m, uint32_t at, uint16_t scale)
{
    uint16_t sine = hd_r16(m, SINE);
    uint16_t a = sa1_scale(scale, hd_r16(m, COSINE)), b = sa1_scale(scale, sine);
    int size = b & 0x8000 ? -(int16_t)b : b;
    hd_w16(m, at, a);
    hd_w16(m, at + 2, a << 1 | (a & 0x8000));
    hd_w16(m, at + 4, b);
    hd_w16(m, at + 6, sine & 0x8000 ? size * 2 : -size * 2);
}

/* $00:85B1 — SA-1, commande 4. Quatre lignes de suite ; $3000 : deux fois la place de la première dans la table $00:8698. */
void sa1_command_04_matrix(hd_machine *m)
{
    uint32_t line = 0x008698u + (hd_r16(m, I_ARGUMENT) >> 1);
    for (uint32_t i = 0; i < 4; i++)
        matrix_line(m, I_ARGUMENT + i * 8, hd_r16(m, line + i * 2));
    hd_w16(m, 0x3080, 0);
}

/* $00:8758 — SA-1, commande 12. Une seule ligne, table $00:879D. */
void sa1_command_12_matrix_single(hd_machine *m)
{
    matrix_line(m, I_ARGUMENT, hd_r16(m, 0x00879Du + (hd_r16(m, I_ARGUMENT) >> 1)));
}
