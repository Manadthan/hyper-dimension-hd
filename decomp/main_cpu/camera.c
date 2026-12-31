#include "camera.h"
#include "game.h"

/* Position du décor, puis positions de ses plans, qui avancent chacun à leur vitesse. */
enum { PLANE_A = 0x055C, POSITION = 0x0560, PLANE_B = 0x0566, PLANE_C = 0x056A, SCROLL = 0x7A };

/* Sinus et cosinus d'un angle, sur 24 bits : 16 bits de fraction, 8 bits entiers signés. Angle complet : 256. */
enum { SINE = 0x35EC, COSINE = 0x35EF, SINE_TABLE = 0x00A0D3 };

static void set_ratio(hd_machine *m, uint32_t to, int fraction, int whole)
{
    hd_w16(m, to, fraction);
    hd_w8(m, to + 2, whole);
}

/* Négation telle que le jeu la fait : le report vers les deux octets hauts ne vient pas de l'octet bas, il est fourni par
 * l'instruction précédente. Le résultat diffère donc souvent de la vraie négation de 256. */
static void negate_ratio(hd_machine *m, uint32_t at, int carry)
{
    int middle = (hd_r8(m, at + 1) ^ 0xFF) + carry;
    hd_w8(m, at, -hd_r8(m, at));
    hd_w8(m, at + 1, middle);
    hd_w8(m, at + 2, (hd_r8(m, at + 2) ^ 0xFF) + (middle >> 8));
}

/* $00:A002 — S-CPU. `carry` : retenue à l'entrée ; elle change le résultat pour les seuls angles $80 et $C0. */
void rotation_set(hd_machine *m, uint8_t angle, bool carry)
{
    int index = (angle & 0x3F) * 2;
    if (!index) {
        set_ratio(m, SINE, 0, angle >> 6 & 1);
        set_ratio(m, COSINE, 0, !(angle & 0x40));
    } else {
        if (angle & 0x40)
            index = 0x80 - index;
        set_ratio(m, SINE, hd_r16(m, SINE_TABLE + (uint32_t)index), 0);
        set_ratio(m, COSINE, hd_r16(m, SINE_TABLE + 0x80 - (uint32_t)index), 0);
        carry = true;
    }
    if (angle & 0x80)
        negate_ratio(m, SINE, carry);
    if (angle >= 0x40 && angle < 0xC0)
        negate_ratio(m, COSINE, 0);
}

/* Décors 6 à 8 : la matrice de perspective change d'angle. Le SA-1 calcule 4 lignes à la fois (commande 4). */
static void rotate_ground(hd_machine *m, bool carry)
{
    rotation_set(m, hd_r8(m, 0x35F4), carry);
    for (uint32_t line = 0; line < 0x180; line += 16) {
        hd_w16(m, 0x3000, (int)line);
        hd_w16(m, 0x3080, 4);
        m->hardware->sa1(m, 4);
        for (uint32_t i = 0; i < 4; i++) {
            uint32_t from = 0x3000 + 8 * i, to = 0x7E2408 + line + 4 * i;
            hd_w16(m, to, hd_r16(m, from + 6));
            hd_w16(m, to + 2, hd_r16(m, from + 2));
            hd_w16(m, to + 0x206, hd_r16(m, from));
            hd_w16(m, to + 0x208, hd_r16(m, from + 4));
        }
    }
}

/* Ajoute le défilement, borné à 0-255 sauf si le bit 15 de `unbounded` est mis. */
static int scroll_position(int position, int amount, uint16_t unbounded)
{
    int value = (int16_t)(position + amount);
    if (unbounded & 0x8000)
        return value;
    return value < 0 ? 0 : value > 0xFF ? 0xFF : value;
}

/* $00:BC94, et $00:BC8C sans limites (suite commune en $00:BC9A) — S-CPU. Table $00:BCB5 : une branche par famille de décors. */
void background_scroll(hd_machine *m, int amount, uint16_t unbounded)
{
    int stage = hd_r8(m, G_STAGE), position = hd_r16(m, POSITION);
    hd_w16(m, 0x00, amount);
    hd_w16(m, 0x02, unbounded);
    if (stage >= 6 && stage <= 8) {
        int angle = hd_r16(m, PLANE_A) + (uint16_t)amount;
        hd_w16(m, SCROLL, angle);
        hd_w16(m, PLANE_A, angle);
        if (!unbounded)
            rotate_ground(m, angle >> 16);
        return;
    }
    if (stage >= 3 && stage <= 5) {
        position = scroll_position(position + 0x80, amount, unbounded) - 0x80;
        hd_w16(m, SCROLL, position);
        hd_w16(m, POSITION, position);
        int half = (uint16_t)position >> 1;
        hd_w16(m, 0x00, half);
        hd_w16(m, PLANE_C, (position & 0x8000 ? 0x8000 : 0) - half);
        hd_w16(m, PLANE_A, (position & 0x8000 ? 0x1000 : 0) - (half >> 3));
        return;
    }
    position = scroll_position(position, amount, unbounded);
    int half = (uint16_t)position >> 1;
    if (half & 0x4000)
        half |= 0x8000;
    hd_w16(m, SCROLL, position);
    hd_w16(m, POSITION, position);
    if (stage <= 2) {
        hd_w16(m, PLANE_B, position);
        hd_w16(m, PLANE_C, position);
        hd_w16(m, PLANE_A, half + 0x40);
    } else if (stage >= 9 && stage <= 11) {
        int quarter = (uint16_t)position >> 2;
        quarter = quarter & 0x2000 ? quarter | 0x8000 : quarter + 0x60;
        hd_w16(m, PLANE_A, position);
        hd_w16(m, PLANE_B, quarter);
        hd_w16(m, PLANE_C, quarter);
    } else if (stage == 16) {
        hd_w16(m, PLANE_A, position);
        hd_w16(m, PLANE_B, half + 0x40);
        hd_w16(m, PLANE_C, half + 0x40);
    } else {
        hd_w8(m, 0x7E2814, 0x80);
        hd_w16(m, PLANE_A, position);
        hd_w16(m, PLANE_C, position * 2);
        hd_w16(m, PLANE_B, half + 0x40);
    }
}

/* $00:BEF1 — S-CPU. Décors 6 à 8 : le ciel défile seul, de 6 par trame. */
void background_loop(hd_machine *m)
{
    int stage = hd_r8(m, G_STAGE);
    if (stage < 6 || stage > 8)
        return;
    hd_w16(m, 0x35EA, hd_r16(m, 0x0562) + 0x80);
    int position = (hd_r16(m, 0x0564) + 6) & 0x3FF;
    hd_w16(m, 0x0564, position);
    hd_w16(m, POSITION, position);
    hd_w16(m, 0x35E8, position + 0x80);
    for (uint32_t i = 0; i < 4; i++)
        m->hardware->write(m, (uint16_t)(0x211F + i / 2), hd_r8(m, 0x35E8 + i)); /* centre du mode 7 */
}

/* Décors 6 à 8 : le ciel occupe 48 lignes de la table $05AF. Son décalage change par paliers quand le sol tourne : d'un demi
 * point toutes les 8 lignes au plus, vers l'un ou l'autre côté selon l'angle. */
static void sky_slant(hd_machine *m, int position)
{
    enum { ROWS = 0x05AF, END = 0xC0, HALF = 0x80 };
    int angle = (int16_t)(hd_r16(m, SCROLL) - 0x80);
    int first = ((angle < 0 ? ~angle : angle) & 0xE0) >> 4;
    hd_w16(m, 0x08, 0);                            /* banque de la table ; piccolo_state_d3 relit ce mot */
    int32_t value = (int32_t)(position << 8), step = first == 0 ? 0 : angle < 0 ? HALF : -HALF;
    for (uint32_t row = 0; row < END;) {
        int line = first;
        do {
            hd_w16(m, ROWS + row, value >> 8);
            row += 4;
            line++;
        } while (row < END && line < 8);
        value += step;
    }
}

/* Décors 6 à 8 : le ciel avance de 6 points, et la matrice calculée par le SA-1 devient celle que l'affichage lit. */
static void publish_floor(hd_machine *m)
{
    int position = (hd_r16(m, 0x0564) + 6) & 0x3FF;
    hd_w16(m, 0x35EA, hd_r16(m, 0x0562) + 0x80);
    hd_w16(m, 0x0564, position);
    hd_w16(m, POSITION, position);
    hd_w16(m, 0x35E8, position + 0x80);
    for (uint32_t i = 0; i < 4; i++)
        m->hardware->write(m, (uint16_t)(0x211F + i / 2), hd_r8(m, 0x35E8 + i));
    sky_slant(m, position);
    hd_copy(m, 0x7E2000, 0x7E2404, 0x190);
    hd_copy(m, 0x7E2202, 0x7E2606, 0x190);
}

/* $00:BF6D — S-CPU. Donne la position de la caméra au SA-1, puis la hauteur du décor à l'affichage (table $00:BFB3). */
void camera_publish(hd_machine *m)
{
    hd_copy(m, 0x30AA, G_CAMERA_X, 6);
    m->hardware->write(m, 0x2131, hd_r8(m, P_CGADSUB));
    int stage = hd_r8(m, G_STAGE), height = hd_r16(m, 0x7C);
    if (stage >= 6 && stage <= 8)
        publish_floor(m);
    else if ((stage >= 3 && stage <= 5) || stage == 16)
        hd_w16(m, 0x7E2824, hd_r16(m, 0x00BA91) - height * 16);
    else
        hd_w16(m, 0x7E29B3, hd_r16(m, 0x00BA96) - height);
}
