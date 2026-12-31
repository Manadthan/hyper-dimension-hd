#include "movement.h"
#include "camera.h"
#include "fighter.h"
#include "game.h"

/* --- Flottement */

/* $0D:C40A — S-CPU. Écart vertical du dessin sur un cycle de 48 trames : 0 à -5, puis -6 à -1… par pas de 4 trames. */
void fighter_hover_step(hd_machine *m, uint16_t fighter)
{
    int time = hd_r8(m, fighter + FT_HOVER_TIME) + 1;
    if ((uint8_t)time >= 0x30)
        time = 0;
    hd_w8(m, fighter + FT_HOVER_TIME, time);
    int step = (uint8_t)time >> 2;
    hd_w16(m, fighter + FT_DRAW_Y, step < 6 ? -step : step - 12);
}

/* $0D:C3BD — S-CPU. Table $0D:C3D3 : Freezer flotte partout, Buu en vol et dans l'état $A9, les autres en vol. */
void fighter_hover(hd_machine *m, uint16_t fighter)
{
    int character = hd_r8(m, fighter + FT_CHARACTER);
    bool flight = hd_r8(m, G_FLIGHT);
    if (character == 3)
        return;
    if (character == 6 || flight || (character == 9 && hd_r8(m, fighter + FT_STATE) == 0xA9))
        fighter_hover_step(m, fighter);
}

/* $0D:C430 — S-CPU. Va-et-vient d'un point, par pas de 16 trames : 0, 1, 0, -1. */
void fighter_hover_slow(hd_machine *m, uint16_t fighter)
{
    static const int8_t OFFSETS[4] = { 0, 1, 0, -1 };
    hd_w16(m, fighter + FT_DRAW_Y, OFFSETS[hd_r8(m, G_FRAME) >> 4 & 3]);
}

/* $0D:C4A1 — S-CPU. Distance horizontale entre les deux combattants. */
int fighters_distance(const hd_machine *m, uint16_t fighter)
{
    int distance = (int16_t)(hd_r16(m, fighter_opponent(fighter) + FT_X_INT) - hd_r16(m, fighter + FT_X_INT));
    return (uint16_t)(distance < 0 ? -distance : distance);
}

/* --- Partie commune aux deux axes */

typedef struct {
    uint32_t position, speed, recoil, recoil_time, screen, camera;
    int low, high;                 /* bornes de la position dans le décor */
    int near, far;                 /* bords de l'image, depuis la caméra */
    int recoil_near, recoil_far;   /* un recul s'arrête à ces bords */
    int edge_low, edge_high;       /* au-delà, à l'écran (8.8), le combattant pousse la caméra */
    int bias;
} axis;

static const axis AXIS_X = { FT_X, FT_SPEED_X, FT_RECOIL_X, FT_RECOIL_X_TIME, FT_SCREEN_X, G_CAMERA_X,
                             0x10, 0x1F0, 0x10, 0xF0, 0x11, 0xF0, 0x4000, 0xC000, 1 };
static const axis AXIS_Y = { FT_Y, FT_SPEED_Y, FT_RECOIL_Y, FT_RECOIL_Y_TIME, FT_SCREEN_Y, G_CAMERA_Y,
                             0x70, 0xDF, 0x70, 0xDF, 0x71, 0xD7, 0x7000, 0xD800, 0 };

static const uint16_t FIGHTERS[2] = { PLAYER_1, PLAYER_2 };

/* $0D:CA01 — S-CPU. États, marqués dans la table $0D:CA35, où le recul contre un bord ne passe pas à l'attaquant. */
bool state_ignores_wall(const hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    return hd_r8(m, 0x0DCA35 + (uint32_t)(state >> 3)) >> (state & 7) & 1;
}

/* Recul du dernier coup : il remplace la vitesse. Celui qui recule contre un bord renvoie le recul restant à l'autre. */
static void apply_recoil(hd_machine *m, const axis *a, int speed[2])
{
    int camera = hd_r16(m, a->camera + 1), i;
    for (i = 0; i < 2 && !hd_r16(m, FIGHTERS[i] + a->recoil_time); i++)
        ;
    if (i == 2)
        return;
    uint16_t self = FIGHTERS[i], other = FIGHTERS[1 - i];
    hd_add16(m, self + a->recoil_time, -1);
    speed[i] = hd_rs16(m, self + a->recoil);
    uint16_t position = hd_r16(m, self + a->position + 1);
    bool stopped = speed[i] < 0 ? position < (uint16_t)(camera + a->recoil_near) : position >= (uint16_t)(camera + a->recoil_far);
    if (!stopped || !hd_r16(m, self + FT_KI) || (hd_r8(m, self + FT_FLAGS_25) & 4) || state_ignores_wall(m, self))
        return;
    speed[1 - i] = (int16_t)(speed[1 - i] - speed[i]);
    hd_w16(m, other + a->recoil_time, hd_r16(m, self + a->recoil_time));
    hd_w16(m, other + a->recoil, speed[1 - i]);
    hd_w16(m, self + a->recoil_time, 0);
    hd_w16(m, self + a->recoil, 0);
    if (a == &AXIS_X)
        speed[i] = 0;
}

static int farther(int a, int b)
{
    return a < 0 ? (b < a ? b : a) : (b > a ? b : a);
}

/* Défilement demandé par les combattants proches d'un bord de l'écran : `speed` de celui qui avance vers son bord, la plus
 * grande des deux dans le même sens, leur somme en sens contraires. */
static int camera_push(const hd_machine *m, const axis *a, const int speed[2])
{
    bool edge[2], high[2], pushes[2];
    for (int i = 0; i < 2; i++) {
        uint16_t screen = hd_r16(m, FIGHTERS[i] + a->screen);
        edge[i] = screen < a->edge_low || screen >= a->edge_high;
        high[i] = screen & 0x8000;
        pushes[i] = edge[i] && high[i] == (speed[i] >= 0);
    }
    if (edge[0] && edge[1] && high[0] != high[1])
        pushes[0] = pushes[1] = true;
    if (pushes[0] && pushes[1])
        return (speed[0] < 0) == (speed[1] < 0) ? farther(speed[0], speed[1]) : (int16_t)(speed[0] + speed[1]);
    return pushes[0] ? speed[0] : pushes[1] ? speed[1] : 0;
}

/* $0D:C88F et $0D:CDA0 — S-CPU. Position entière après déplacement ; raccourcit `speed` si elle sort du décor. */
static int next_position(const hd_machine *m, const axis *a, uint16_t fighter, int *speed)
{
    int from = (int)hd_r24(m, fighter + a->position), to = from + *speed, whole = to >> 8 & 0xFFFF;
    if (*speed >= 0 && whole >= a->high)
        whole = a->high - (a == &AXIS_X), to = a == &AXIS_X ? a->high * 256 - 1 : a->high * 256;
    else if (*speed < 0 && (whole < a->low || (whole & 0x8000)))
        whole = a->low, to = a->low * 256;
    else
        return whole;
    *speed = (int16_t)(to - from);
    return whole;
}

/* Garde un combattant dans l'image : s'il en sort, la caméra ne défile pas et il s'arrête au bord. */
static void stay_visible(hd_machine *m, const axis *a, int self, const int next[2], int near, int far, int old_near, int old_far,
                         int speed[2], int *scroll)
{
    uint16_t at = (uint16_t)(next[self] - a->bias), other = (uint16_t)next[1 - self];
    uint16_t position = hd_r16(m, FIGHTERS[self] + a->position + 1);
    if (at < near) {
        if (*scroll <= 0 && other < far)
            return;
        if (speed[self] < 0)
            speed[self] = (int16_t)(old_near - position);
    } else {
        if (at < far || (*scroll >= 0 && (uint16_t)(other - a->bias) >= near))
            return;
        if (speed[self] > 0)
            speed[self] = (int16_t)(old_far - position);
    }
    *scroll = 0;
}

/* Ajoute une vitesse 8.8 à une position de 24 bits. Le report porte sur un mot : il atteint l'octet suivant. */
static void advance(hd_machine *m, uint32_t position, int speed)
{
    int sum = hd_r16(m, position) + (speed & 0xFFFF);
    hd_w16(m, position, sum);
    if (speed < 0 && !(sum >> 16))
        hd_add16(m, position + 2, -1);
    else if (speed >= 0 && sum >> 16)
        hd_add16(m, position + 2, 1);
}

/* Déplace les combattants sur un axe à partir de leurs vitesses. Rend le défilement de la caméra. */
static int move_on_axis(hd_machine *m, const axis *a, int speed[2], int *near, int *far)
{
    int camera = hd_r16(m, a->camera), limit = a == &AXIS_X ? 0xFFFF : 0x1F00;
    int scroll = camera_push(m, a, speed), next[2];
    for (int i = 0; i < 2; i++)
        next[i] = next_position(m, a, FIGHTERS[i], &speed[i]);
    int moved = camera + scroll;
    if (scroll >= 0 && (a == &AXIS_X ? moved > limit : (uint16_t)moved >= limit))
        moved = limit, scroll = (int16_t)(limit - camera);
    else if (scroll < 0 && moved < 0)
        moved = 0, scroll = (int16_t)-camera;
    int before = hd_r16(m, a->camera + 1), after = (uint16_t)moved >> 8;
    *near = after + a->near;
    *far = after + a->far;
    hd_w16(m, G_HISTORY_FIGHTER, *far);            /* temporaire réutilisé, lu ensuite par erreur : voir game.h */
    for (int i = 0; i < 2; i++)
        stay_visible(m, a, i, next, *near, *far, (uint16_t)(before + a->near), (uint16_t)(before + a->far), speed, &scroll);
    hd_add16(m, a->camera, scroll);
    return scroll;
}

/* --- Horizontal */

/* $0D:C8F0 — S-CPU. Vitesses X de la trame. Deux corps en contact qui se poussent prennent la moitié de la somme. */
static void speeds_x(hd_machine *m, int speed[2])
{
    speed[0] = hd_rs16(m, PLAYER_1 + FT_SPEED_X);
    speed[1] = hd_rs16(m, PLAYER_2 + FT_SPEED_X);
    if (hd_r8(m, PLAYER_1 + FT_CONTACTS + 1) & 0x80) {
        bool ordered = hd_r16(m, PLAYER_1 + FT_X_INT) < hd_r16(m, PLAYER_2 + FT_X_INT);
        if (ordered ? speed[0] >= 0 && speed[1] <= 0 : speed[0] <= 0 && speed[1] >= 0)
            speed[0] = speed[1] = (int16_t)(speed[0] + speed[1]) / 2;
    }
    apply_recoil(m, &AXIS_X, speed);
}

/* $0D:C61B — S-CPU. */
void fighters_move_x(hd_machine *m)
{
    int speed[2], near, far;
    speeds_x(m, speed);
    int scroll = move_on_axis(m, &AXIS_X, speed, &near, &far);
    for (int i = 0; i < 2; i++) {
        uint32_t position = FIGHTERS[i] + (uint32_t)FT_X_INT;
        advance(m, FIGHTERS[i] + (uint32_t)FT_X, speed[i]);
        uint16_t x = (uint16_t)(hd_r16(m, position) + 6);
        if ((x & 0x8000) || x < near)
            hd_w16(m, position, near);
        else if ((uint16_t)(x - 12) >= far)
            hd_w16(m, position, far);
        hd_w16(m, FIGHTERS[i] + FT_SCREEN_X + 1u, hd_r16(m, position) - hd_r16(m, G_CAMERA_X_INT));
    }
    if (scroll) {                  /* le décor avance de points entiers, le reste est gardé */
        int total = (int16_t)(hd_r16(m, G_CAMERA_X_REST) + scroll);
        hd_w16(m, G_CAMERA_X_REST, total % 256);
        background_scroll(m, total / 256, 0);
    }
}

/* --- Vertical, au sol */

/* $0D:CB47 — S-CPU. Vrai si le combattant touche le sol, à 200 ; met alors fin à l'état « en l'air ». */
bool fighter_landed(hd_machine *m, uint16_t fighter)
{
    if (hd_rs16(m, fighter + FT_SPEED_Y) < 0 || hd_rs16(m, fighter + FT_Y_INT) < 200)
        return false;
    hd_clear8(m, fighter + FT_FLAGS_27, 1);
    hd_w8(m, fighter + FT_JUMP_ATTACKS, 0);
    if (hd_r8(m, fighter + FT_FLAGS_26) & 0x80) {
        hd_clear8(m, fighter + FT_FLAGS_26, 0x80);
        fighter_palette_load(m, fighter, hd_r16(m, fighter + FT_PALETTE));
    }
    return true;
}

/* $0D:CB79 — S-CPU. Même question en vol, où la limite basse est à 223. Efface aussi l'octet +$28, comme l'original. */
bool fighter_landed_in_flight(hd_machine *m, uint16_t fighter)
{
    if (hd_rs16(m, fighter + FT_SPEED_Y) < 0 || hd_rs16(m, fighter + FT_Y_INT) < 0xDF)
        return false;
    hd_w16(m, fighter + FT_FLAGS_27, hd_r16(m, fighter + FT_FLAGS_27) & 0xFE);
    return true;
}

/* $0D:CAD4 — S-CPU. Vitesse, sol, puis gravité. L'état $1E a sa propre gravité, table $0D:CB33 par personnage. */
void fighter_move_y(hd_machine *m, uint16_t fighter)
{
    int speed = hd_rs16(m, fighter + FT_SPEED_Y);
    if (!speed)
        return;
    int y = (int)hd_r24(m, fighter + FT_Y) + speed;
    hd_w16(m, fighter + FT_Y, y);
    hd_w8(m, fighter + FT_Y + 2u, y >> 16);
    if (fighter_landed(m, fighter)) {
        hd_w16(m, fighter + FT_Y, 200 << 8);
        hd_w16(m, fighter + FT_LANDING_SPEED, speed);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        return;
    }
    if (hd_r8(m, fighter + FT_FLAGS_28) & 8)
        return;
    int gravity = hd_r16(m, fighter + FT_GRAVITY);
    if (hd_r8(m, fighter + FT_STATE) == 0x1E)
        gravity = hd_r16(m, 0x0DCB33 + hd_r8(m, fighter + FT_CHARACTER) * 2u);
    speed = (uint16_t)(speed + gravity);
    hd_w16(m, fighter + FT_SPEED_Y, speed ? speed : 1);   /* jamais 0 en l'air : 0 signifie « au sol » */
}

/* $0D:CA55 — S-CPU. Déplacement vertical des deux combattants, puis caméra : elle suit le plus haut, d'un point par trame. */
void fighters_move_y(hd_machine *m)
{
    int highest = 0;
    for (int i = 0; i < 2; i++)
        fighter_move_y(m, FIGHTERS[i]);
    for (int i = 0; i < 2; i++) {
        int y = hd_r16(m, FIGHTERS[i] + (uint32_t)FT_Y_INT);
        hd_w16(m, FIGHTERS[i] + FT_SCREEN_Y + 1u, y - hd_r16(m, G_CAMERA_Y_INT));
        y = y & 0x8000 ? 0 : y;
        highest = i && y >= highest ? highest : y;
    }
    if ((hd_r8(m, PLAYER_1 + FT_FLAGS_27) | hd_r8(m, PLAYER_2 + FT_FLAGS_27)) & 1)
        return;
    int target = 200 - (highest & 0xFFF8);
    target = (target < 0 ? 0 : target > 0x100 ? 0x100 : target) >> 3;
    int height = hd_r16(m, 0x0585);
    height += (height < target) - (height > target);
    hd_w16(m, 0x0585, height);
    hd_w16(m, G_CAMERA_Y_INT, -height);
    hd_w16(m, G_SCROLL_Y, -height);
    hd_w16(m, 0x0562, -height);
    hd_w16(m, G_SCROLL_Y_2, -height);
}

/* --- Vertical, en vol */

/* $0D:CB96 — S-CPU. Comme l'horizontal, sans gravité ni contact des corps. */
void fighters_fly_y(hd_machine *m)
{
    int near, far, speed[2] = { hd_rs16(m, PLAYER_1 + FT_SPEED_Y), hd_rs16(m, PLAYER_2 + FT_SPEED_Y) };
    apply_recoil(m, &AXIS_Y, speed);
    int scroll = move_on_axis(m, &AXIS_Y, speed, &near, &far), camera = hd_r16(m, G_CAMERA_Y_INT);
    for (int i = 0; i < 2; i++) {
        advance(m, FIGHTERS[i] + (uint32_t)FT_Y, speed[i]);
        int screen = hd_r16(m, FIGHTERS[i] + (uint32_t)FT_Y_INT) - camera;
        hd_w8(m, FIGHTERS[i] + (uint32_t)FT_SCREEN_Y, screen >> 8);      /* octets échangés, comme l'original */
        hd_w8(m, FIGHTERS[i] + FT_SCREEN_Y + 1u, screen);
    }
    if (scroll) {
        int y = (camera < 9 ? camera : 8) - 8;
        hd_w16(m, G_SCROLL_Y, y);
        hd_w16(m, G_SCROLL_Y_2, y);
    }
}

/* --- Ensemble */

/* $0D:C542 — S-CPU. Une trame de déplacement, puis la secousse de l'écran : bit 15 de G_SHAKE actif, amplitude en bits 8 à
 * 11 (tables $0D:C593), durée restante en bits 0 à 7. */
void fighters_move(hd_machine *m)
{
    fighters_move_x(m);
    if (hd_r16(m, G_FLIGHT))
        fighters_fly_y(m);
    else
        fighters_move_y(m);
    if (!(hd_r16(m, G_SHAKE) & 0x8000))
        return;
    hd_add16(m, G_SHAKE, -1);
    int shake = hd_r16(m, G_SHAKE);
    if (!(shake & 0xFF)) {
        hd_w16(m, G_SHAKE, 0);
        return;
    }
    uint32_t list = 0x0D0000 | hd_r16(m, 0x0DC593 + (uint32_t)(shake >> 8 & 15) * 2);
    int y = hd_r16(m, G_SCROLL_Y) + hd_r16(m, list + (uint32_t)(shake & 15) * 2);
    hd_w16(m, G_SCROLL_Y, y);
    hd_w16(m, 0x0562, y);
    hd_w16(m, G_SCROLL_Y_2, y);
}
