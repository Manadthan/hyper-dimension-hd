#include "zoom.h"
#include "arithmetic.h"

enum {
    BITMAP = 0x600000,         /* BW-RAM vue comme une image : un point de 4 bits par adresse, le premier dans les bits bas */
    COMMAND_COUNT = 0x3046,    /* mot : le S-CPU peut attendre qu'il change */
    STEPS = 0x304A,            /* sept mots */
    STEP_END = 0x1680,         /* un pas plus grand : pas d'image */
    WIDTH = 64, HEIGHT = 32
};

/* $00:8C0E — SA-1. Dessine 64 × 32 points d'une image de 128 × 128 octets, un par point, rangée sur 256 octets par ligne. `step` : pas
 * dans l'image, 8 bits après la virgule. Le centre de l'image ($40, $40) tombe juste sous la dernière ligne : seule la moitié haute est
 * dessinée. L'original prévoit une matrice entière, mais en met à zéro les deux termes croisés. Un pas nul, ou au-delà de $600, lirait
 * hors de l'image. */
static void image_draw(hd_machine *m, uint32_t image, uint32_t to, uint16_t step)
{
    uint16_t first = (uint16_t)(0x40 + sa1_scale(step, (uint16_t)-32)), last = (uint16_t)(0x40 + sa1_scale(step, 32));
    uint16_t across = (uint16_t)((last - first) * 4), start = (uint16_t)(first << 8), down = across, line = start;
    for (uint32_t row = 0; row < HEIGHT; row++, line = (uint16_t)(line + down)) {
        uint16_t column = row ? start : (uint16_t)(start - across); /* la première ligne part un point trop à gauche */
        for (uint32_t i = 0; i < WIDTH; i++) {
            column = (uint16_t)(column + across);
            bool inside = column < 0x8000 && line < 0x8000;
            hd_w8(m, BITMAP + to + row * WIDTH + i, inside ? hd_r8(m, image + (line & 0xFF00u) + (column >> 8)) : 0);
        }
    }
}

/* $00:8B03 — SA-1, commande 9. Quatre places ; les trois premières prennent une autre image si leur premier pas est trop grand. Reste d'une
 * version antérieure : aucun code ne la demande, les images annoncées en banque $07 n'y sont plus, et la BW-RAM qu'elle remplit
 * ($6000 à $6FFF) sert maintenant aux historiques des manettes. */
void sa1_command_09_bitmap(hd_machine *m)
{
    static const uint32_t IMAGES[] = { 0x078000, 0x078040, 0x07C000, 0x07C040, 0x078040, 0x078080, 0x07C040 };
    for (uint32_t i = 0; i < 7; i++) {
        uint32_t place = i % 4;
        uint16_t step = hd_r16(m, STEPS + i * 2);
        if (step < STEP_END && (i < 4 || hd_r16(m, STEPS + place * 2) >= STEP_END))
            image_draw(m, IMAGES[i], place * WIDTH * HEIGHT, step);
    }
    hd_add16(m, COMMAND_COUNT, 1);
}
