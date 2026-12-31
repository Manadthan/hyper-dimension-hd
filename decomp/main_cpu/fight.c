#include "fight.h"
#include "animation.h"
#include "camera.h"
#include "commands.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "hud.h"
#include "movement.h"
#include "objects.h"
#include "situation.h"

enum { STEP_PLAY = 4, PAD_START = 0x10 };

static void original(hd_machine *m, uint32_t address)
{
    hd_call call = { 0 };
    m->hardware->original(m, address, &call);
}

/* $0F:B445 — S-CPU. Routine de chaque objet actif, par famille, puis destruction de ceux qui sont à plus de 160 points du
 * centre de l'image, sauf les genres $09/8, $08/20 et $08/21. */
void objects_update(hd_machine *m)
{
    for (uint16_t object = OBJECTS; object < OBJECTS_END; object += OBJECT_SIZE) {
        int type = hd_r8(m, object);
        if (type & 0x80) {
            hd_call call = { .x = object, .until = 0x0FB47D };
            /* PAS ENCORE RECONSTRUIT : une routine par famille, puis par numéro. */
            m->hardware->original(m, 0x0F0000 | hd_r16(m, 0x0FB467 + ((uint32_t)type & 15) * 2), &call);
        }
    }
    int x = hd_r16(m, G_CAMERA_X_INT) + 0x80, y = hd_r16(m, G_CAMERA_Y_INT) + 0x70;
    for (uint16_t object = OBJECTS; object < OBJECTS_END; object += OBJECT_SIZE) {
        int kind = hd_r16(m, object) & 0x1F0F;
        if (!hd_r8(m, object) || kind == 0x0809 || kind == 0x1408 || kind == 0x1508)
            continue;
        int dx = (int16_t)(x - hd_r16(m, object + OB_X + 0u)), dy = (int16_t)(y - hd_r16(m, object + OB_Y + 0u));
        if (dx <= -0xA0 || dx >= 0xA0 || dy <= -0xA0 || dy >= 0xA0)
            object_destroy(m, object);
    }
}

/* $0D:C4E5 — S-CPU. Quitter l'entraînement par Select, ou la démonstration par Start, A, ou à la fin de son temps ($30E2). */
void fight_quit_check(hd_machine *m)
{
    if (!hd_r8(m, G_DEMO)) {
        if (hd_r8(m, G_GAME_TYPE) != 3 || !((hd_r8(m, G_NEW_PADS + 1) | hd_r8(m, G_NEW_PADS + 3)) & 0x20))
            return;
        hd_set8(m, I_FLAGS, 2);
    } else if ((hd_r16(m, G_NEW_PADS) | hd_r16(m, G_NEW_PADS + 2)) & 0x1080) {
        hd_w8(m, G_DEMO, 2);
    } else {
        hd_add16(m, 0x30E2, -1);
        if (hd_rs16(m, 0x30E2) >= 0)
            return;
    }
    hd_w16(m, G_BRIGHTNESS, 0);
    original(m, 0x00DF40);                         /* fin du son : PAS ENCORE RECONSTRUIT */
}

/* $0E:85E6 — S-CPU. Étape 4, le combat lui-même. */
void fight_step_play(hd_machine *m)
{
    background_loop(m);
    m->hardware->sa1(m, 0x0E);
    original(m, 0x00BF6D);                         /* camera_publish : PAS ENCORE RECONSTRUIT */
    int freeze = hd_r8(m, I_FREEZE);
    if (!freeze || (freeze & 0x80)) {
        fight_quit_check(m);
        fighters_move(m);
    }
    original(m, 0x00C15F);                         /* stage_animate : PAS ENCORE RECONSTRUIT */
}

/* $0E:836B — S-CPU. Étape du combat, par la table $0E:8387 : chargements, présentation, combat, coups spéciaux, fin. */
void fight_step_dispatch(hd_machine *m)
{
    hd_clear8(m, G_FIGHT_STEP, 0x80);
    uint32_t step = hd_r8(m, G_FIGHT_STEP) & 0x3F;
    if (step == STEP_PLAY)
        fight_step_play(m);
    else
        original(m, 0x0E0000 | hd_r16(m, 0x0E8387 + step * 2)); /* PAS ENCORE RECONSTRUIT */
}

/* $0D:CEC5 — S-CPU. Quand l'image est noire, attend la fin du compte $0506 puis choisit le mode suivant. */
int fight_end_check(hd_machine *m)
{
    if (hd_r16(m, G_BRIGHTNESS) || !(hd_r8(m, G_FRAME) & 7))
        return NO_MODE;
    hd_add8(m, 0x0506, -1);
    if (hd_r8(m, 0x0506))
        return NO_MODE;
    m->hardware->write(m, 0x420C, 0);
    hd_w8(m, 0x0524, 0);
    hd_w8(m, 0x066F, 0xFF);
    original(m, 0x00DDA2);                         /* sound_restart : PAS ENCORE RECONSTRUIT */
    int demo = hd_r8(m, G_DEMO), type = hd_r8(m, G_GAME_TYPE);
    if (demo) {
        hd_w8(m, G_DEMO, 1);
        return demo == 1 ? 5 : 4;
    }
    if ((hd_r8(m, I_FLAGS) & 0x20) && (type == 0 || type == 2))
        return 1;
    return hd_r8(m, 0x0DCF2F + ((uint32_t)type & 3));
}

static void sounds_step(hd_machine *m)
{
    hd_add8(m, 0xDF, 1);
    original(m, 0x00DA04);                         /* envoi des voix : PAS ENCORE RECONSTRUIT */
    original(m, 0x00DA1D);
    hd_w8(m, 0xDF, 0);
}

/* Pause, par Start : seulement pendant le combat, et pas quand un combattant est à terre ou avec les objets $0A/30 et $0A/31. */
static bool paused(hd_machine *m)
{
    int first = hd_r16(m, OBJECTS);
    if (hd_r8(m, G_DEMO) || (hd_r8(m, G_FIGHT_STEP) & 0x3F) != STEP_PLAY || first == 0x1E0A || first == 0x1F0A ||
        !hd_r16(m, PLAYER_1 + FT_KI) || !hd_r16(m, PLAYER_2 + FT_KI))
        return false;
    bool pressed = (hd_r8(m, G_NEW_PADS + 1) | hd_r8(m, G_NEW_PADS + 3)) & PAD_START, was = hd_r8(m, I_PAUSE);
    if (pressed)
        hd_w8(m, I_PAUSE, !was);
    return was != pressed;
}

static void fighter_commands(hd_machine *m, uint16_t fighter)
{
    if (fighter_can_chain(m, fighter)) {
        command_match(m, fighter);
        return;
    }
    fighter_late_charge(m, fighter);
    fighter_late_command(m, fighter);
}

/* Combattants et objets avancent, sauf pendant l'arrêt sur image qui suit un coup. */
static int fighters_step(hd_machine *m)
{
    int freeze = hd_r8(m, I_FREEZE);
    if (freeze && !(freeze & 0x80)) {
        hd_add8(m, I_FREEZE, -1);
        fighter_freeze_step(m, PLAYER_1);
        fighter_freeze_step(m, PLAYER_2);
        objects_update(m);
        return NO_MODE;
    }
    hd_clear8(m, I_FREEZE, 0x80);
    int mode = fight_end_check(m);
    if (mode != NO_MODE || (hd_r8(m, G_FIGHT_STEP) & 0x80))
        return mode;
    if ((hd_r8(m, G_FIGHT_STEP) & 0x3F) == STEP_PLAY)
        m->hardware->sa1(m, 0x0A);                 /* collisions */
    fighter_animate(m, PLAYER_1);
    fighter_animate(m, PLAYER_2);
    if (!(hd_r8(m, G_TRANSFERS) & 1))
        fighter_graphics_update(m, PLAYER_1);
    if (!(hd_r8(m, G_TRANSFERS) & 2))
        fighter_graphics_update(m, PLAYER_2);
    objects_update(m);
    return NO_MODE;
}

/* $0E:821C — S-CPU. Une trame. À la fin du round, une trame sur deux est sautée : c'est le ralenti. */
int fight_frame(hd_machine *m)
{
    bool slow = (hd_r8(m, I_FLAGS) & 2) && (hd_r8(m, G_FRAME) & 1);
    if (slow || paused(m)) {
        sounds_step(m);
    } else {
        fight_step_dispatch(m);
        sounds_step(m);
        fighters_input(m);
        fighters_ki_check(m);
        ko_check(m);
        fighter_situation(m, PLAYER_1);
        fighter_situation(m, PLAYER_2);
        fighter_commands(m, PLAYER_1);
        fighter_commands(m, PLAYER_2);
        int mode = fighters_step(m);
        if (mode != NO_MODE)
            return mode;
    }
    m->hardware->sa1(m, 3);                        /* sprites */
    if (hd_r8(m, G_FIGHT_STEP) & 0x80)
        return NO_MODE;
    if (!(hd_r8(m, G_TRANSFERS) & 3)) {
        hud_ki_update(m);
        hud_recharge_update(m);
        hd_set8(m, G_TRANSFERS, 8);
    }
    hud_ki_colors(m);
    return NO_MODE;
}
