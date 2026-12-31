#include "fight_steps.h"
#include "camera.h"
#include "display.h"
#include "fight.h"
#include "fight_start.h"
#include "game.h"
#include "hud.h"
#include "movement.h"
#include "sound.h"
#include "stage.h"
#include "stage_change.h"

/* Bit 7 du numéro : l'image n'avance pas pendant cette trame. Le décompte des étapes est l'octet qui suit le numéro. */
enum { STILL = 0x80, STEP_TIME = G_FIGHT_STEP + 1, PLAY = 4 };

/* Chargement : décor préparé en $7F:0000, sur $C000 octets, et envoyé par morceaux de $0800. */
enum { SENT = 0xAF, SENT_TO = 0xB1, BUFFER_SIZE = 0xC000, PART = 0x800 };

/* Couleurs du décor : palettes 2 à 7 des plans. */
enum { SCENE = 0x40, SCENE_END = 0x100, ALL_COLORS = 0x200, WHITE = 0x7FFF };

static void next_step(hd_machine *m)
{
    hd_add8(m, G_FIGHT_STEP, 1);
}

/* --- Chargement du décor */

/* $0E:83E4 — S-CPU. Étapes 6 et 13 : tout le décor est décompressé en une fois, plans éteints. */
void step_stage_open(hd_machine *m)
{
    hd_set8(m, G_FIGHT_STEP, STILL);
    hd_clear8(m, P_TM, 0x0F);
    hd_w8(m, G_UPLOAD_LATER, 1);
    stage_load(m);
    stage_animate(m);
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_w16(m, SENT, 0);
    hd_w16(m, SENT_TO, 0);
    next_step(m);
}

/* $0E:8411 — S-CPU. Étapes 7 et 14 : un morceau par trame, puis les registres d'affichage du nouveau décor. */
void step_stage_send(hd_machine *m)
{
    hd_set8(m, G_FIGHT_STEP, STILL);
    speed_lines_step(m);
    hd_w8(m, 0xA3, 0x7F);
    int sent = hd_r16(m, SENT), to = hd_r16(m, SENT_TO);
    if (sent >= BUFFER_SIZE) {
        display_registers_send(m);
        next_step(m);
        return;
    }
    hd_w16(m, 0xA1, sent);
    hd_w16(m, 0xA4, to);
    hd_w16(m, 0xA6, PART);
    hd_w16(m, SENT, sent + PART);
    hd_w16(m, SENT_TO, to + PART / 2);
    hd_set8(m, G_TRANSFERS, 4);
    voice_stop(m);
}

/* $0E:83D1 — S-CPU. Étape 0 : décor de départ, et affichage du combat. */
void step_first_open(hd_machine *m)
{
    step_stage_open(m);
    hd_w8(m, G_UPLOAD_LATER, 1);
    hud_load(m);
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_clear8(m, G_TRANSFERS, 0x80);
}

/* $0E:8408 — S-CPU. Étape 1. */
void step_first_send(hd_machine *m)
{
    step_stage_send(m);
    beam_windows_start(m);
}

/* $0E:8568 — S-CPU. Étape 2 : toutes les couleurs à zéro. */
void step_blackout(hd_machine *m)
{
    hd_set8(m, G_FIGHT_STEP, STILL);
    palette_save(m, 0, ALL_COLORS, 0);
    for (uint32_t i = 0; i < ALL_COLORS; i += 2)
        hd_w16(m, G_PALETTES + i, 0);
    next_step(m);
}

static void brighten(hd_machine *m, uint16_t from, uint16_t to)
{
    const palette_fade fade = { from, to, 16, 0, 1 };
    if (palette_fade_step(m, &fade))
        next_step(m);
    hd_w8(m, P_TM, 0x13);
}

/* $0E:85B0 — S-CPU. Étape 3 : le combat apparaît, en 17 trames. */
void step_reveal(hd_machine *m)
{
    hd_set8(m, G_FIGHT_STEP, STILL);
    brighten(m, 0, ALL_COLORS);
}

/* --- Combat */

/* $0E:85E6 — S-CPU. Étape 4, le combat lui-même. */
void step_play(hd_machine *m)
{
    background_loop(m);
    m->hardware->sa1(m, 0x0E);
    camera_publish(m);
    int freeze = hd_r8(m, I_FREEZE);
    if (!freeze || (freeze & 0x80)) {
        fight_quit_check(m);
        fighters_move(m);
    }
    stage_animate(m);
}

/* --- Changement de décor par le côté */

/* $0E:860D — S-CPU. Étape 5. */
void step_side_leave(hd_machine *m)
{
    m->hardware->sa1(m, 0x0E);
    camera_publish(m);
    stage_animate(m);
    change_side_leave(m);
}

/* $0E:8625 — S-CPU. Étape 8. */
void step_side_fly(hd_machine *m)
{
    speed_lines_step(m);
    camera_publish(m);
    stage_animate(m);
    change_side_fly(m);
}

/* $0E:8451 — S-CPU. Étape 9 : le nouveau décor est caché par des fenêtres fermées, et décalé de 264 points. */
void step_curtain_close(hd_machine *m)
{
    bool right = hd_r8(m, G_LAUNCH_WAY) & 0x40;
    for (uint32_t i = 0; i < WINDOW_HALF; i += 2) {
        hd_w16(m, WINDOW_TOP + i, 0xFF);
        hd_w16(m, WINDOW_BOTTOM + i, 0xFF);
    }
    m->hardware->write(m, 0x2123, 0x33);
    m->hardware->write(m, 0x2125, 0);
    hd_w16(m, P_WH0, right ? 0xFFFF : 0);
    hd_w8(m, 0x7E29AE, right ? 0xFF : 0);
    background_scroll(m, right ? -264 : 264, 0xFFFF);
    hd_w8(m, P_W12SEL, 0x33);
    hd_w8(m, P_WOBJSEL, 0);
    hd_set8(m, P_HDMA, 1);
    hd_set8(m, G_TRANSFERS, 0x80);
    next_step(m);
    fighters_palettes_load(m);
}

static int darken(int color, int mask, int amount)
{
    int part = (color & mask) - amount;
    return part < 0 ? 0 : part;
}

/* $0E:84AB — S-CPU. Étape 10 : le rideau s'ouvre de 24 points par trame, le décor glisse à sa place, et le fond revient au
 * noir. */
void step_curtain_open(hd_machine *m)
{
    camera_publish(m);
    hd_w8(m, P_TM, 0x13);
    int color = hd_r16(m, G_PALETTES);
    hd_w16(m, G_PALETTES, darken(color, 0x1F, 3) | darken(color, 0x3E0, 0x60) | darken(color, 0x7C00, 0xC00));
    hd_w16(m, 0x9D, G_PALETTES);
    hd_w16(m, 0x9B, 0);
    hd_w16(m, 0x9F, 2);
    hd_set8(m, G_TRANSFERS, 0x40);
    if (hd_r8(m, G_LAUNCH_WAY) & 0x40) {
        int edge = hd_r8(m, P_WH0);
        if (edge) {
            hd_w8(m, P_WH0, edge < 24 ? 0 : edge - 24);
            background_scroll(m, 24, 0xFFFF);
        }
        windows_open_left(m);
    } else {
        int edge = hd_r8(m, P_WH1);
        if (edge != 0xFF) {
            hd_w8(m, P_WH1, edge + 24 > 0xFF ? 0xFF : edge + 24);
            background_scroll(m, -24, 0xFFFF);
        }
        windows_open_right(m);
    }
    for (uint32_t i = 0; i < WINDOW_HALF; i += 2) {
        if (hd_r16(m, WINDOW_TOP + i) != 0xFF00 || hd_r16(m, WINDOW_BOTTOM + i) != 0xFF00)
            return;
    }
    next_step(m);
}

/* $0E:8636 — S-CPU. Étape 11. */
void step_side_arrive(hd_machine *m)
{
    camera_publish(m);
    stage_animate(m);
    change_side_arrive(m);
}

/* --- Changement de décor par le haut ou le bas */

/* $0E:8643 — S-CPU. Étape 12. */
void step_height_leave(hd_machine *m)
{
    m->hardware->sa1(m, 0x0E);
    camera_publish(m);
    stage_animate(m);
    change_height_leave(m);
}

/* $0E:865B — S-CPU. Étape 15. */
void step_height_arrive(hd_machine *m)
{
    camera_publish(m);
    stage_animate(m);
    change_height_arrive(m);
}

/* $0E:8668 — S-CPU. Étape 16. */
void step_height_end(hd_machine *m)
{
    camera_publish(m);
    stage_animate(m);
    change_height_end(m);
}

/* --- Éclairs et assombrissements, demandés par les techniques. Étapes 17 à 21 : combat arrêté. */

/* Vrai quand la luminosité est descendue à 6 sur 16. */
static bool dim(hd_machine *m)
{
    const palette_fade fade = { SCENE, SCENE_END, 6, 1, 1 };
    return palette_fade_step(m, &fade);
}

static void hold(hd_machine *m)
{
    hd_add8(m, STEP_TIME, -1);
    if (hd_r8(m, STEP_TIME))
        return;
    next_step(m);
    hd_w8(m, STEP_TIME, 6);
}

static void whiten(hd_machine *m)
{
    for (uint32_t i = SCENE; i < SCENE_END; i += 2)
        hd_w16(m, G_PALETTES + i, WHITE);
    hd_set8(m, G_TRANSFERS, 0x80);
}

static void whiten_saved(hd_machine *m)
{
    hd_copy(m, G_PALETTES + 0x200 + SCENE, G_PALETTES + SCENE, SCENE_END - SCENE);
    whiten(m);
}

/* $0E:8675 — S-CPU. Étape 17. */
void step_dim_start(hd_machine *m)
{
    palette_save(m, SCENE, SCENE_END, 15);
    next_step(m);
}

/* $0E:868A — S-CPU. Étape 18. */
void step_dim(hd_machine *m)
{
    if (!dim(m))
        return;
    hd_w8(m, STEP_TIME, 24);
    next_step(m);
}

/* $0E:86AD — S-CPU. Étape 19. */
void step_dim_hold(hd_machine *m)
{
    hold(m);
}

/* $0E:86B8 — S-CPU. Étape 20. */
void step_brighten(hd_machine *m)
{
    brighten(m, SCENE, SCENE_END);
}

/* $0E:86BB — S-CPU. Étape 21. */
void step_return(hd_machine *m)
{
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* --- Étapes 22 et suivantes : les combattants continuent d'avancer. */

static void keep_moving(hd_machine *m)
{
    camera_publish(m);
    fighters_move(m);
}

/* $0E:86C0 — S-CPU. Étape 22 : décor blanc pendant 16 trames. */
void step_flash(hd_machine *m)
{
    keep_moving(m);
    whiten_saved(m);
    hd_w8(m, STEP_TIME, 16);
    next_step(m);
}

/* $0E:86F0 — S-CPU. Étape 23. */
void step_flash_end(hd_machine *m)
{
    keep_moving(m);
    hd_add8(m, STEP_TIME, -1);
    if (hd_r8(m, STEP_TIME))
        return;
    palette_restore(m, SCENE, SCENE_END);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:871B — S-CPU. Étape 24 : fin d'un rayon. */
void step_beams_reset(hd_machine *m)
{
    hd_clear8(m, P_HDMA, 1);
    beam_windows_start(m);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:8729 — S-CPU. Étape 28. Le bit 7 des indicateurs arrête l'animation du décor. */
void step_scene_dim_start(hd_machine *m)
{
    keep_moving(m);
    hd_set8(m, I_FLAGS, 0x80);
    palette_save(m, SCENE, SCENE_END, 15);
    next_step(m);
}

/* $0E:874B — S-CPU. Étape 29 : le décor reste sombre après elle. */
void step_scene_dim(hd_machine *m)
{
    keep_moving(m);
    if (dim(m))
        hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:8774 — S-CPU. Étape 30. */
void step_scene_hold(hd_machine *m)
{
    keep_moving(m);
    hold(m);
}

/* $0E:8787 — S-CPU. Étape 31. */
void step_scene_brighten(hd_machine *m)
{
    brighten(m, SCENE, SCENE_END);
}

/* $0E:878A — S-CPU. Étape 32. */
void step_scene_return(hd_machine *m)
{
    keep_moving(m);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:8797 — S-CPU. Étape 33 : décor blanc, animation remise en marche. */
void step_scene_flash(hd_machine *m)
{
    keep_moving(m);
    hd_clear8(m, I_FLAGS, 0x80);
    whiten_saved(m);
    hd_w8(m, STEP_TIME, 16);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:87CE — S-CPU. Étape 34 : couleurs d'origine. */
void step_scene_restore(hd_machine *m)
{
    keep_moving(m);
    hd_clear8(m, I_FLAGS, 0x80);
    palette_restore(m, SCENE, SCENE_END);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:87FA — S-CPU. Étape 35 : décor blanc, sans garder les couleurs. */
void step_scene_white(hd_machine *m)
{
    keep_moving(m);
    hd_set8(m, I_FLAGS, 0x80);
    whiten(m);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* $0E:8825 — S-CPU. Étape 36 : décor blanc, couleurs gardées. */
void step_scene_white_save(hd_machine *m)
{
    keep_moving(m);
    hd_set8(m, I_FLAGS, 0x80);
    whiten_saved(m);
    hd_w8(m, G_FIGHT_STEP, PLAY);
}

/* Table $0E:8387. Les étapes 25 à 27 y sont vides : un saut en $0E:0000. */
void fight_step_run(hd_machine *m)
{
    typedef void step_routine(hd_machine *m);
    static step_routine *const STEPS[] = {
        step_first_open, step_first_send, step_blackout, step_reveal, step_play,
        step_side_leave, step_stage_open, step_stage_send, step_side_fly, step_curtain_close, step_curtain_open,
        step_side_arrive,
        step_height_leave, step_stage_open, step_stage_send, step_height_arrive, step_height_end,
        step_dim_start, step_dim, step_dim_hold, step_brighten, step_return,
        step_flash, step_flash_end, step_beams_reset, 0, 0, 0,
        step_scene_dim_start, step_scene_dim, step_scene_hold, step_scene_brighten, step_scene_return,
        step_scene_flash, step_scene_restore, step_scene_white, step_scene_white_save
    };
    unsigned step = hd_r8(m, G_FIGHT_STEP) & 0x3F;
    if (step < sizeof STEPS / sizeof *STEPS && STEPS[step])
        STEPS[step](m);
}
