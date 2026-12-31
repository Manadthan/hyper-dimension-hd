#include "stage_change.h"
#include "display.h"
#include "fight_start.h"
#include "fighter.h"
#include "game.h"
#include "movement.h"
#include "stage.h"

enum { GO_LEFT = 0x40, GO_UP = 0x80 };

static void send(hd_machine *m, uint16_t reg, uint8_t value)
{
    m->hardware->write(m, reg, value);
}

/* --- Décors voisins */

/* Une sortie : un décor, ou deux au choix. Le choix se fait selon la moitié du décor où est le combattant, ou selon le côté
 * que regarde son adversaire. */
typedef struct { uint8_t by, first, second; } stage_exit;
enum { BY_NOTHING, BY_HALF, BY_FACING, CLOSED };
enum { SKY = 0x80, ELSEWHERE = 0xFF }; /* SKY : passage fermé pendant la démonstration */
#define TO(a) { BY_NOTHING, a, a }
#define HALF(a, b) { BY_HALF, a, b }       /* à gauche de $0100, à droite */
#define FACING(a, b) { BY_FACING, a, b }   /* adversaire tourné vers la droite, vers la gauche */
#define NO { CLOSED, 0, 0 }

/* Pour chaque suite de décors (G_CIRCUIT) : décor quitté, sorties par le haut, le côté et le bas. Tiré du code $0D:E1A7 à
 * $0D:EA53, une branche par suite (table $0D:E175). Les suites 9, 14 et 16 reprennent la 4. */
typedef struct { uint8_t circuit, stage; stage_exit exits[3]; } stage_link;
static const stage_link LINKS[] = {
    { 0, 0, { HALF(3, 6 | SKY), FACING(12, 13), NO } },
    { 0, 3, { TO(9), TO(6 | SKY), HALF(13, 0) } },
    { 0, 6, { TO(9), TO(3), HALF(0, 12) } },
    { 0, 9, { NO, FACING(6 | SKY, 3), NO } },
    { 0, 12, { HALF(6 | SKY, 3), FACING(13, 0), NO } },
    { 0, 13, { HALF(6 | SKY, 3), FACING(0, 12), NO } },
    { 1, 6, { NO, TO(3), NO } },
    { 1, ELSEWHERE, { NO, TO(6 | SKY), NO } },
    { 2, 3, { NO, NO, TO(0) } },
    { 2, ELSEWHERE, { TO(3), NO, NO } },
    { 3, 9, { NO, TO(3), NO } },
    { 3, ELSEWHERE, { TO(9), NO, NO } },
    { 4, 16, { NO, TO(17), NO } },
    { 4, ELSEWHERE, { NO, TO(16), NO } },
    { 5, 1, { HALF(4, 7 | SKY), FACING(12, 14), NO } },
    { 5, 4, { TO(10), TO(7 | SKY), HALF(14, 1) } },
    { 5, 7, { TO(10), TO(4), HALF(1, 12) } },
    { 5, 10, { NO, FACING(7 | SKY, 4), NO } },
    { 5, 12, { HALF(7 | SKY, 4), FACING(14, 1), NO } },
    { 5, 14, { HALF(7 | SKY, 4), FACING(1, 12), NO } },
    { 6, 7, { NO, TO(4), NO } },
    { 6, ELSEWHERE, { NO, TO(7 | SKY), NO } },
    { 7, 4, { NO, NO, TO(1) } },
    { 7, ELSEWHERE, { TO(4), NO, NO } },
    { 8, 10, { NO, TO(4), NO } },
    { 8, ELSEWHERE, { TO(10), NO, NO } },
    { 10, 2, { HALF(5, 8 | SKY), FACING(12, 15), NO } },
    { 10, 5, { TO(11), TO(8 | SKY), HALF(15, 2) } },
    { 10, 8, { TO(11), TO(5), HALF(2, 12) } },
    { 10, 11, { NO, FACING(8 | SKY, 5), NO } },
    { 10, 12, { HALF(8 | SKY, 5), FACING(15, 2), NO } },
    { 10, 15, { HALF(8 | SKY, 5), FACING(2, 12), NO } },
    { 11, 8, { NO, TO(5), NO } },
    { 11, ELSEWHERE, { NO, TO(8 | SKY), NO } },
    { 12, 5, { NO, NO, TO(2) } },
    { 12, ELSEWHERE, { TO(5), NO, NO } },
    { 13, 11, { NO, TO(5), NO } },
    { 13, ELSEWHERE, { TO(11), NO, NO } },
    { 17, 6, { NO, NO, TO(13) } },
    { 17, ELSEWHERE, { TO(6), NO, NO } },
    { 18, 0, { TO(6 | SKY), TO(13), NO } },
    { 18, 6, { NO, NO, HALF(13, 0) } },
    { 18, 13, { TO(6 | SKY), TO(0), NO } },
    { 19, 6, { NO, NO, HALF(13, 12) } },
    { 19, 12, { TO(6 | SKY), TO(13), NO } },
    { 19, 13, { TO(6 | SKY), TO(12), NO } },
    { 20, ELSEWHERE, { NO, TO(13), NO } },
    { 21, 3, { TO(9), TO(6 | SKY), TO(13) } },
    { 21, 6, { TO(9), TO(3), TO(13) } },
    { 21, 9, { NO, HALF(3, 6 | SKY), NO } },
    { 21, 13, { HALF(3, 6 | SKY), NO, NO } },
    { 22, 0, { TO(6 | SKY), TO(13), NO } },
    { 22, 3, { TO(9), TO(6 | SKY), HALF(13, 0) } },
    { 22, 6, { TO(9), TO(3), HALF(0, 13) } },
    { 22, 9, { NO, FACING(6 | SKY, 3), NO } },
    { 22, 13, { TO(3), TO(0), NO } },
    { 23, 0, { TO(6), NO, NO } },
    { 23, ELSEWHERE, { NO, NO, TO(0) } },
    { 24, 1, { TO(7), NO, NO } },
    { 24, ELSEWHERE, { NO, NO, TO(1) } }
};

/* $0D:E158 — S-CPU. Décor où mène une sortie, mis en G_NEXT_STAGE. */
bool stage_next(hd_machine *m, hd_way way, uint16_t fighter)
{
    int circuit = hd_r8(m, G_CIRCUIT), stage = hd_r8(m, G_STAGE);
    if (circuit == 9 || circuit == 14 || circuit == 16)
        circuit = 4;
    for (unsigned i = 0; i < sizeof LINKS / sizeof *LINKS; i++) {
        const stage_link *link = &LINKS[i];
        if (link->circuit != circuit || (link->stage != stage && link->stage != ELSEWHERE))
            continue;
        const stage_exit *exit = &link->exits[way];
        bool second = exit->by == BY_HALF ? hd_r16(m, fighter + FT_X_INT) >= 0x100
                                          : hd_r8(m, fighter_opponent(fighter) + FT_FACING) & 0x40;
        int next = second && exit->by != BY_NOTHING ? exit->second : exit->first;
        if (exit->by == CLOSED || ((next & SKY) && hd_r8(m, G_DEMO)))
            return false;
        hd_w8(m, G_NEXT_STAGE, next & ~SKY);
        return true;
    }
    return false;
}

/* --- Effets */

/* Bandes de vitesse : quatre réglages des fenêtres, montrés tour à tour. */
static const struct { uint16_t first, second; } BANDS[4] = {
    { 0x5010, 0xD090 }, { 0x6020, 0xE0A0 }, { 0x7030, 0xF0B0 }, { 0x4000, 0xC080 }
};
enum { WIDEST = 3 };

/* $01:8E6D — S-CPU. Table d'affichage par ligne du réglage courant, l'une des huit à partir de $01:8FD0 selon la direction. */
void speed_lines_table(hd_machine *m)
{
    int sides = hd_r16(m, P_WH0), number = (sides >> 12) - 4;
    if (number < 0 || number > 3 || sides != 0x4000 + 0x1010 * number)
        return;
    if (hd_r16(m, G_LAUNCH_WAY) & GO_LEFT)
        number += 4;
    hdma_set(m, 1, 0x2644, 0x018FD0 + 7u * (uint32_t)number);
    hd_set8(m, P_HDMA, 2);
}

/* $01:88FC — S-CPU. Couleur de fond noire, assombrie par une couleur fixe : le voyage commence. */
void speed_lines_start(hd_machine *m)
{
    static const uint8_t COLORS[3] = { 0xE0, 0xEC, 0x9F };
    hd_w16(m, G_PALETTES, 0);
    hd_set8(m, G_TRANSFERS, 0x80);
    hd_w8(m, P_W12SEL, 0);
    send(m, 0x2123, 0);
    hd_w16(m, P_W34SEL, 0xF000);
    hd_out16(m, 0x2124, 0xF000);
    hd_w16(m, P_WH0, BANDS[1].first);
    hd_w16(m, P_WH2, BANDS[1].second);
    hd_w8(m, G_SPEED_LINES, 1);
    hd_out16(m, 0x212A, 0x0C00);
    hd_w16(m, P_CGWSEL, 0x6000);
    hd_out16(m, 0x2130, 0x6000);
    for (int i = 0; i < 3; i++)
        display_color_send(m, COLORS[i]);
    for (uint32_t i = 1; i < 3; i++) {
        hd_w8(m, P_COLDATA + i, COLORS[2]);
        send(m, 0x2132, COLORS[2]);
    }
    speed_lines_table(m);
}

/* $01:8962 — S-CPU. Bande suivante, une fois par trame, pendant les étapes 4 à 9 d'un départ sur le côté. */
void speed_lines_step(hd_machine *m)
{
    int step = hd_r8(m, G_FIGHT_STEP);
    if ((step & 0x3F) < 4 || (step & 0x3F) >= 10 || hd_r8(m, 0x36) != 1 || !(step & 0x40))
        return;
    send(m, 0x2130, 0x10);
    hd_w8(m, P_CGWSEL, 0x10);
    int band = hd_r8(m, G_SPEED_LINES) & 3;
    hd_w16(m, P_WH0, BANDS[band].first);
    hd_w16(m, P_WH2, BANDS[band].second);
    hd_add8(m, G_SPEED_LINES, 1);
    speed_lines_table(m);
    if (band != WIDEST)
        return;
    bool swap = hd_r8(m, P_WOBJSEL) == 0xF0;
    send(m, 0x2125, swap ? 0xA0 : 0xF0);
    hd_w8(m, P_WOBJSEL, swap ? 0xA0 : 0xF0);
    send(m, 0x212B, swap ? 0 : 4);
}

enum { BEAM_TOP = 0x6790, BEAM_BOTTOM = 0x6916 }; /* BW-RAM : une table de fenêtres par ligne, pour les rayons */

/* $2A:A333 — S-CPU. Vide les fenêtres : le même mot recopié jusqu'au bout des deux tables. */
void beam_windows_clear(hd_machine *m)
{
    hd_w16(m, BEAM_TOP + 1, 0xFF);
    hd_w16(m, BEAM_TOP + 3, 0xFF);
    hd_w16(m, BEAM_TOP + 6, 0xFF);
    hd_w16(m, BEAM_BOTTOM + 1, 0xFF);
    hd_copy(m, BEAM_TOP + 8, BEAM_TOP + 6, 0x17F);
    hd_copy(m, BEAM_BOTTOM + 3, BEAM_BOTTOM + 1, 0x17F);
}

/* $2A:A299 — S-CPU. Prépare l'affichage des rayons : ils éclaircissent l'image à travers une fenêtre par ligne. */
void beam_windows_start(hd_machine *m)
{
    static const uint8_t COLORS[3] = { 0x34, 0x54, 0x88 };
    hd_clear8(m, P_HDMA, 1);
    display_color_send(m, 0xE0);
    hd_w8(m, BEAM_TOP, 0x1E);                      /* 30 lignes, puis deux fois 96 */
    hd_w8(m, BEAM_TOP + 5, 0xE0);
    hd_w8(m, BEAM_BOTTOM, 0xE0);                   /* cet octet et la marque de fin, en $6A97, sont aussitôt recouverts */
    hd_w8(m, 0x6A97, 0);
    beam_windows_clear(m);
    display_color_send(m, 0xE0);
    hdma_set(m, 0, 0x2604, 0x006790);
    hd_w8(m, P_TMW, 3);
    send(m, 0x2123, 0);
    send(m, 0x2124, 0);
    send(m, 0x2125, 0xA0);
    send(m, 0x212B, 0);
    send(m, 0x2130, 0x10);
    hd_w8(m, P_CGADSUB, 0x13);
    for (int i = 0; i < 3; i++)
        display_color_send(m, COLORS[i]);
    hd_w8(m, I_BEAM_1, 0);
    hd_w8(m, I_BEAM_2, 0);
    hd_set8(m, P_HDMA, 1);
}

/* --- Étapes du passage */

static uint16_t launched(const hd_machine *m)
{
    return (uint16_t)(PLAYER_2 - hd_r16(m, G_LAUNCHED));
}

/* Hauteur du sol, ou celle du combat en vol. */
static int ground(const hd_machine *m)
{
    return hd_r16(m, G_FLIGHT) ? 0xB0 : 0xC8;
}

/* Position dans l'image, sur 24 bits, déplacée de 8 points. */
static void travel(hd_machine *m, uint32_t position, bool backwards)
{
    int middle = hd_r16(m, position) + (backwards ? -0x800 : 0x800);
    hd_w16(m, position, middle);
    hd_add8(m, position + 2, middle < 0 ? -1 : middle >> 16);
}

/* Vrai quand la position est hors de l'image, assez loin pour changer de décor. */
static bool out_of_view(const hd_machine *m, uint32_t position, bool backwards)
{
    int place = hd_r16(m, position + 1);
    return backwards ? place >= 0x8000 && place < 0xFF40 : place >= 0x1C0;
}

/* $01:8B2E — S-CPU. Remet les deux combattants et la caméra à leur place de départ, sans changer de côté. */
void fighters_replace(hd_machine *m)
{
    int first = hd_rs16(m, PLAYER_1 + FT_SCREEN_X + 1), second = hd_rs16(m, PLAYER_2 + FT_SCREEN_X + 1);
    uint16_t left = first < 0 || (second >= 0 && first < second) ? PLAYER_1 : PLAYER_2, right = fighter_opponent(left);
    hd_w16(m, left + FT_SCREEN_X + 1, 0x40);
    hd_w16(m, right + FT_SCREEN_X + 1, 0xC0);
    hd_w16(m, left + FT_X_INT, 0xC0);
    hd_w16(m, right + FT_X_INT, 0x140);
    for (uint16_t fighter = PLAYER_1; fighter <= PLAYER_2; fighter = (uint16_t)(fighter + PLAYER_2 - PLAYER_1)) {
        hd_w16(m, fighter + FT_SCREEN_Y + 1, ground(m));
        hd_w16(m, fighter + FT_Y_INT, ground(m));
    }
    hd_w16(m, 0x0504, ground(m));
    hd_w16(m, G_CAMERA_X_REST, 0);
    hd_w16(m, G_CAMERA_X, 0);
    hd_w16(m, G_CAMERA_Y, 0);
    hd_w16(m, G_CAMERA_X_INT, 0x80);
    hd_w16(m, G_CAMERA_Y_INT, 0);
    fighter_stop(m, PLAYER_1);
    fighter_stop(m, PLAYER_2);
    hd_w16(m, PLAYER_1 + FT_WORK_0, 0);
    hd_w16(m, PLAYER_2 + FT_WORK_0, 0);
}

/* $01:8A0E — S-CPU. Étape 5 : le combattant sort par le côté. Depuis les décors 9 à 11, le passage est immédiat ; sinon il
 * traverse l'image avec des bandes de vitesse, pendant que le décor suivant se charge. */
void change_side_leave(hd_machine *m)
{
    uint16_t victim = launched(m), other = fighter_opponent(victim);
    bool right = hd_r16(m, G_LAUNCH_WAY) & GO_LEFT;
    travel(m, victim + FT_SCREEN_X, !right);
    if (!out_of_view(m, victim + FT_SCREEN_X, !right))
        return;
    int stage = hd_r8(m, G_STAGE);
    stage_set(m, hd_r8(m, G_NEXT_STAGE));
    fighters_replace(m);
    if (stage >= 9 && stage <= 11) {
        hd_w8(m, 0x0506, 0);
        hd_w8(m, G_LAUNCH_WAY, 0);
        hd_add8(m, G_FIGHT_STEP, 8);
        objects_clear(m);
        return;
    }
    hd_w16(m, victim + FT_SCREEN_X + 1, right ? -0x40 : 0x140);
    hd_w16(m, other + FT_SCREEN_X + 1, right ? -0x80 : 0x180);
    hd_w16(m, other + FT_X_INT, right ? 0 : 0x200);
    hd_w8(m, 0x30E4, 0);                           /* suite de positions du combattant, une par trame de retard */
    hd_w8(m, 0x30E5, 8);
    hd_set8(m, victim + FT_FLAGS_27, 0x40);
    for (uint32_t i = 0; i < 16; i += 2)
        hd_w16(m, 0x30E6 + i, right ? -0x40 : 0x140);
    fighter_set_state(m, other, 0x45);
    speed_lines_start(m);
    hd_add8(m, G_FIGHT_STEP, 1);
    objects_clear(m);
}

/* $01:8BB3 — S-CPU. Étape 8 : il traverse l'image, puis tombe au bout de 40 trames. */
void change_side_fly(hd_machine *m)
{
    uint16_t victim = launched(m);
    bool right = hd_r16(m, G_LAUNCH_WAY) & GO_LEFT, flight = hd_r16(m, G_FLIGHT);
    int place = hd_r16(m, victim + FT_SCREEN_X + 1);
    if (right ? place >= 0x8000 || place < 0xC0 : place > 0x40) {
        hd_w16(m, victim + FT_WORK_0, 0);
        travel(m, victim + FT_SCREEN_X, !right);
        return;
    }
    hd_add16(m, victim + FT_WORK_0, 1);
    if (hd_r16(m, victim + FT_WORK_0) < 40)
        return;
    if (!flight) {
        hd_w16(m, victim + FT_SPEED_Y, 0x400);
        hd_w16(m, victim + FT_SPEED_X, right ? 0x100 : -0x100);
    }
    fighter_set_state(m, victim, flight ? 0x74 : 0x1B);
    hd_w16(m, victim + FT_FLAGS_27, hd_r8(m, victim + FT_FLAGS_27) & 0xBF); /* deux octets : efface aussi FT_FLAGS_28 */
    hd_add16(m, G_FIGHT_STEP, 1);
    hd_clear8(m, P_HDMA, 2);
}

/* $01:8C4A — S-CPU. Étape 11 : l'adversaire le rejoint, et le combat reprend. */
void change_side_arrive(hd_machine *m)
{
    fighters_move(m);
    uint16_t other = fighter_opponent(launched(m));
    bool right = hd_r16(m, G_LAUNCH_WAY) & GO_LEFT;
    hd_add16(m, other + FT_X_INT, right ? 8 : -8);
    int place = hd_r16(m, other + FT_X_INT);
    if (right ? place >= 0x8000 || place < 0xC0 : place >= 0x140)
        return;
    fighter_set_state(m, other, hd_r8(m, G_FLIGHT) ? 0x60 : 0);
    beam_windows_start(m);
    hd_w8(m, G_FIGHT_STEP, 4);
}

/* $01:8CA4 — S-CPU. Étape 12 : le combattant sort par le haut ou par le bas. */
void change_height_leave(hd_machine *m)
{
    uint16_t victim = launched(m);
    bool up = hd_r16(m, G_LAUNCH_WAY) & GO_UP;
    travel(m, victim + FT_SCREEN_Y, up);
    if (!out_of_view(m, victim + FT_SCREEN_Y, up))
        return;
    stage_set(m, hd_r8(m, G_NEXT_STAGE));
    objects_clear(m);
    hd_w8(m, 0x0506, 0);
    hd_add8(m, G_FIGHT_STEP, 1);
}

static void place_height(hd_machine *m, uint16_t fighter, int height)
{
    hd_w16(m, fighter + FT_Y_INT, height);
    hd_w16(m, fighter + FT_SCREEN_Y + 1, height);
}

/* $01:8D17 — S-CPU. Étape 15 : les deux arrivent dans le décor suivant, par le bas ou par le haut. */
void change_height_arrive(hd_machine *m)
{
    uint16_t victim = launched(m), other = fighter_opponent(victim);
    bool up = hd_r16(m, G_LAUNCH_WAY) & GO_UP;
    fighters_replace(m);
    place_height(m, victim, up ? 0x140 : -0x08);
    place_height(m, other, up ? 0x1A0 : -0x20);
    if (hd_r16(m, G_FLIGHT)) {
        fighter_set_state(m, other, up ? 0x44 : 0x46);
    } else {
        hd_w16(m, victim + FT_SPEED_Y, up ? -0xF00 : 1);
        if (!up)
            hd_w16(m, other + FT_SPEED_Y, -0x800);
        hd_w16(m, other + 0x84u, up ? -0xF00 : -0x800); /* vitesse du saut */
        fighter_set_state(m, victim, 0x1B);
        fighter_set_state(m, other, 5);
        hd_add16(m, other + FT_JUMP_ATTACKS, 1);
    }
    fighters_palettes_load(m);
    hd_add16(m, G_FIGHT_STEP, 1);
    hd_w16(m, P_TM, 0x13);
    hd_w16(m, 0x0506, 0x0F);
    beam_windows_start(m);
}

/* $01:8DC1 — S-CPU. Étape 16 : en vol, chacun rejoint sa hauteur ; le combat reprend quand l'adversaire y est. */
void change_height_end(hd_machine *m)
{
    enum { LEVEL = 0xB0 };
    uint16_t victim = launched(m), other = fighter_opponent(victim);
    int step = hd_r16(m, G_LAUNCH_WAY) & GO_UP ? -8 : 8;
    if (hd_r16(m, G_FLIGHT)) {
        if (hd_r16(m, victim + FT_Y_INT) != LEVEL) {
            place_height(m, victim, hd_r16(m, victim + FT_Y_INT) + step);
            if (hd_r16(m, victim + FT_Y_INT) == LEVEL)
                fighter_set_state(m, victim, 0x74);
        }
        place_height(m, other, hd_r16(m, other + FT_Y_INT) + step);
        if (hd_r16(m, other + FT_Y_INT) != LEVEL)
            return;
        fighter_set_state(m, other, 0x60);
    }
    hd_w16(m, G_FIGHT_STEP, 4);
}
