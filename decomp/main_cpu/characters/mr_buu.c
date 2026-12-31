/* États propres à Mr. Buu. Dans les manipulations, le personnage regarde à droite. */
#include "characters.h"
#include "commands.h"
#include "damage.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "movement.h"
#include "objects.h"
#include "reactions.h"
#include "scenes.h"
#include "sound.h"
#include "states.h"
#include "techniques.h"
#include "walk.h"

/* --- Outils */

/* $0F:EBAD — S-CPU. Palette de l'aura, selon le costume, dans la palette de techniques de l'adversaire. */
static void aura_palette(hd_machine *m, uint16_t fighter)
{
    palette_load(m, hd_r16(m, 0x0FEBD8u + (hd_r8(m, fighter + FT_PALETTE) & 0x0F) * 2u), fighter != PLAYER_1 ? 0x100 : 0x120);
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $0F:F4B8 — S-CPU. Palette de techniques selon le costume. */
static void technique_palette_by_costume(hd_machine *m, uint16_t fighter)
{
    fighter_extra_palette_load(m, fighter, hd_r16(m, 0x0FF4CFu + (hd_r8(m, fighter + FT_PALETTE) & 0x0F) * 2u));
}

/* --- États */

/* $0F:E8C7 — S-CPU. États $0C, $71. Recharge du ki tant que Y et B sont tenus : l'étape 5 reboucle à la trame $0A. Pas de
 * changement de palette pour ce personnage. */
void mr_buu_state_0c(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1)
        hd_w8(m, fighter + FT_WORK_0, 0);
    if (!hd_r8(m, fighter + FT_WORK_0) && (hd_r16(m, fighter + FT_HELD_RAW) & 0xC000) == 0xC000) {
        uint8_t value = hd_r8(m, fighter + FT_PHASE + 1u);
        if (value != hd_r8(m, fighter + FT_PHASE) && value == 5)
            hd_w16(m, fighter + FT_STATE_TIME, 0x0A);
        fighter_charge(m, fighter);
        return;
    }
    hd_add8(m, fighter + FT_WORK_0, 1);
    if (hd_r8(m, fighter + FT_FRAME_TIME) == 0xF0)
        hd_w8(m, fighter + FT_FRAME_TIME + 1u, 0xFF);
    else if (!time)
        state_rest(m, fighter);
}

/* $0F:E913 — S-CPU. État $19. Projeté : montée, chute, puis arrêt au sol sans rebond ni glissade. */
void mr_buu_state_19(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80))
            hd_w8(m, fighter + FT_STATE_TIME, 0x20);
        break;
    case 1:
        if (fighter_landed(m, fighter)) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0D);
            fighter_stop(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x40);
        }
        break;
    case 3:
        if (!hd_r8(m, fighter + FT_STATE_TIME)) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            fighter_set_state(m, fighter, 0x1F);
        }
        break;
    }
}

/* $0F:E965 — S-CPU. États $1B, $1E. Projeté : montée, chute, un rebond en touchant le sol, puis glissade jusqu'à l'état
 * couché $1F. */
void mr_buu_state_1b(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80))
            hd_w8(m, fighter + FT_STATE_TIME, 0x20);
        break;
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x30)
            hd_w8(m, fighter + FT_STATE_TIME, 0x30);
        if (fighter_landed(m, fighter)) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0D);
            fighter_bounce(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x40);
        }
        break;
    case 2:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80) && hd_r8(m, fighter + FT_Y_INT) >= 0xC8) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0C);
            fighter_stop(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x60);
        }
        break;
    case 5:
        fighter_friction(m, fighter);
        if (!hd_r8(m, fighter + FT_STATE_TIME)) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            fighter_set_state(m, fighter, 0x1F);
        }
        break;
    }
}

/* $0F:E9E7 — S-CPU. États $1C, $1D. Projeté plus fort : trois contacts avec le sol, puis glissade ; l'état $1C mène à l'état
 * vaincu, l'état $1D à l'état couché $1F. */
void mr_buu_state_1c(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80))
            hd_w8(m, fighter + FT_STATE_TIME, 0x20);
        break;
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x30)
            hd_w8(m, fighter + FT_STATE_TIME, 0x30);
        if (fighter_landed(m, fighter)) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0D);
            fighter_bounce(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x40);
        }
        break;
    case 2:
    case 3:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80) && hd_r8(m, fighter + FT_Y_INT) >= 0xC8) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0D);
            hd_w16(m, fighter + FT_SPEED_Y, -0x180);
            hd_w8(m, fighter + FT_STATE_TIME, 0x64);
        }
        break;
    case 4:
    case 5:
        if (!(hd_r8(m, fighter + FT_SPEED_Y + 1u) & 0x80) && hd_r8(m, fighter + FT_Y_INT) >= 0xC8) {
            object_dust(m, fighter);
            fighter_sound(m, fighter, 0x0D);
            hd_clear8(m, I_FLAGS, 2);
            fighter_stop(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x88);
        }
        break;
    case 6:
    case 7:
        fighter_friction(m, fighter);
        if (hd_r8(m, fighter + FT_STATE) == 0x1C) {
            if (hd_r8(m, fighter + FT_STATE_TIME) >= 0xAC)
                fighter_down(m, fighter);
        } else if (!hd_r8(m, fighter + FT_STATE_TIME)) {
            hd_w8(m, fighter + FT_WORK_0, 1);
            fighter_set_state(m, fighter, 0x1F);
        }
        break;
    }
}

/* $0F:EABC — S-CPU. État $3E. Vaincu : attend la fin du fondu. */
void mr_buu_state_3e(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
}

/* $0F:EAC8 — S-CPU. État $82. Vaincu en vol : l'image s'éloigne vers la droite à 4 pixels par trame ; hors de l'écran, un
 * objet ($1588) est créé, puis l'image revient vers le centre à 2 pixels par trame. */
void mr_buu_state_82(hd_machine *m, uint16_t fighter)
{
    ko_fade(m, fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    switch (time) {
    case 0:
        hd_w8(m, fighter + FT_STATE_TIME, 0x29);
        break;
    case 1:
        hd_clear8(m, fighter + FT_FACING, 0x40);
        aura_palette(m, fighter);
        break;
    case 2:
        fighter_extra_graphics_load(m, fighter, 0x939, fighter == PLAYER_1 ? 0x6800 : 0x7800);
        break;
    case 3:
        fighter_extra_graphics_load(m, fighter, 0x93A, fighter == PLAYER_1 ? 0x7800 : 0x6800);
        break;
    default:
        if (time < 0x2A) {
            if ((uint16_t)(hd_r16(m, fighter + FT_X_INT) + hd_r16(m, fighter + FT_DRAW_X)) >= (uint16_t)(hd_r16(m,
                G_CAMERA_X_INT) + 0x140)) {
                hd_w16(m, fighter + FT_Y_INT, 0xB0);
                uint16_t object = object_free_slot(m, fighter);
                if (object) {
                    hd_w16(m, object, 0x1588);
                    hd_w16(m, object + OB_X, hd_r16(m, fighter + FT_X_INT) + hd_r16(m, fighter + FT_DRAW_X));
                    hd_w16(m, object + OB_Y, hd_r16(m, fighter + FT_Y_INT));
                    if (fighter == PLAYER_1) {
                        hd_w16(m, object + OB_IMAGE, 0x1800);
                        hd_w16(m, object + OB_FLAGS, 2);
                    } else {
                        hd_w16(m, object + OB_IMAGE, 0x800);
                        hd_w16(m, object + OB_FLAGS, 0);
                    }
                }
            } else {
                hd_add16(m, fighter + FT_DRAW_X, 4);
                hd_w8(m, fighter + FT_STATE_TIME, 0x28);
            }
        } else if ((uint16_t)(hd_r16(m, fighter + FT_X_INT) + hd_r16(m, fighter + FT_DRAW_X)) >= (uint16_t)(hd_r16(m,
            G_CAMERA_X_INT) + 0x80)) {
            hd_add16(m, fighter + FT_DRAW_X, -2);
        }
        break;
    }
}

/* $0F:EBE8 — S-CPU. État $94 (bas + Y). Rien d'autre que l'animation, puis retour accroupi à sa dernière image. */
void mr_buu_state_94(hd_machine *m, uint16_t fighter)
{
    if (!hd_r16(m, fighter + FT_STATE_TIME)) {
        state_rest_crouched(m, fighter);
        hd_w8(m, fighter + FT_PHASE, 2);
        hd_w8(m, fighter + FT_IMAGE, 0x0B);
    }
}

/* $0F:EBFC — S-CPU. État $95 (bas + B). Avance de 2 pixels par trame pendant l'étape 2, puis retour accroupi à sa dernière
 * image. */
void mr_buu_state_95(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 3:
        return;
    case 2:
        fighter_forward(m, fighter, 0x200);
        break;
    case 4:
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME)) {
        state_rest_crouched(m, fighter);
        hd_w8(m, fighter + FT_PHASE, 2);
        hd_w8(m, fighter + FT_IMAGE, 0x0B);
    }
}

/* $0F:EC60 — S-CPU. État $9D (avant + X, au sol). Saisie : l'adversaire est tenu, puis projeté avec 40 de dégât à la trame
 * $27 ; le combattant passe dans l'état $9C. */
void mr_buu_state_9d(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 1:
        hd_set8(m, fighter + FT_FLAGS_27, 1);
        fighter_draw_behind(m, fighter);
        fighter_palette_restore(m, other);
        hd_w16(m, other + FT_SPEED_X, 0);
        hd_w16(m, other + FT_SPEED_Y, 0);
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        hd_set8(m, other + FT_CONTACTS, 0x40);
        hd_set8(m, fighter + FT_CONTACTS, 0x40);
        break;
    case 0x0E:
        hd_w8(m, fighter + FT_CONTACTS, 0xF0);
        hd_add8(m, fighter + FT_PHASE, 1);
        fighter_hold_opponent(m, fighter, 0xFED3E);
        hd_add8(m, fighter + FT_PHASE, -1);
        return;
    case 0x27:
        hd_add8(m, fighter + FT_PHASE, 1);
        fighter_hold_opponent(m, fighter, 0xFED3E);
        hd_add8(m, fighter + FT_PHASE, -1);
        fighter_set_state(m, fighter, 0x9C);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280, .speed_y = -0x700,
                .stun = 6 });
        break;
    }
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0xFED3E);
}

/* $0F:EE42 — S-CPU. État $9E (bas + B, en l'air). Tombe jusqu'au sol, rebondit en avant à l'étape 3, puis retombe et reprend
 * l'état de saut. */
void mr_buu_state_9e(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
        if (fighter_landed(m, fighter))
            hd_w8(m, fighter + FT_STATE_TIME, 0x18);
        else
            hd_w8(m, fighter + FT_STATE_TIME, 8);
        break;
    case 3:
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        break;
    case 5:
        if (fighter_landed(m, fighter)) {
            fighter_jump_attack_count(m, fighter);
            state_jump_begin(m, fighter);
        } else {
            hd_w8(m, fighter + FT_STATE_TIME, 0x28);
        }
        break;
    }
}

/* $0F:EEBB — S-CPU. État $A1 (bas, bas-arrière, arrière, X, au sol). Saute en avant dès l'étape 0 ; toucher le sol à l'étape
 * 3 mène à la trame $18, puis au repos. */
void mr_buu_state_a1(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_forward(m, fighter, 0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        return;
    case 1:
    case 2:
        return;
    case 3:
        if (!fighter_landed(m, fighter))
            return;
        hd_w8(m, fighter + FT_STATE_TIME, 0x18);
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $0F:EF31 — S-CPU. États $A4, $CD (arrière tenu, avant, B, au sol ; arrière tenu, avant, B, en vol). Charge à 4 pixels par
 * trame à partir de la trame $18, avec de nouvelles frappes aux trames $1D, $31 et $45 ; s'arrête à la trame $54. */
void mr_buu_state_a4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 0x18) {
        fighter_forward(m, fighter, 0x400);
    } else {
        if (time != 0x1D && time != 0x31 && time != 0x45) {
            if (time == 0x54)
                hd_w16(m, fighter + FT_SPEED_X, 0);
            return;
        }
        fighter_attack_start(m, fighter);
    }
}

/* $0F:EF88 — S-CPU. État $B1. Grande technique, conduite par +$F0 : saute, rejoint le centre de l'image en l'air, tire un
 * rayon vers le sol qui balaie l'image ; la lumière l'emplit 300 trames, puis l'adversaire subit 130 de dégât. */
void mr_buu_state_b1(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    uint32_t beam = beam_of(fighter);
    fighter_hit_palette_end(m, fighter);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        if (!hd_r8(m, fighter + FT_FRAME_TIME))
            state_rest(m, fighter);
    } else {
        if (time == 1) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, G_FIGHT_STEP, 0x1C);
        }
        uint8_t work = hd_r8(m, fighter + FT_WORK_0);
        if (work >= 3 && work < 9)
            fighter_hover_step(m, fighter);
        switch (hd_r8(m, fighter + FT_WORK_0)) {
        case 0:
            if (hd_r8(m, G_FIGHT_STEP) == 4)
                hd_add8(m, fighter + FT_WORK_0, 1);
            else
                hd_w8(m, fighter + FT_STATE_TIME, 1);
            break;
        case 1: {
            if ((uint16_t)(hd_r16(m, G_CAMERA_X_INT) + 0x80) < hd_r16(m, fighter + FT_X_INT))
                hd_set8(m, fighter + FT_FACING, 0x40);
            else
                hd_clear8(m, fighter + FT_FACING, 0x40);
            uint16_t value = fighter_speed(m, fighter, 0x19);
            hd_w16(m, fighter + FT_SPEED_Y, value);
            hd_add8(m, fighter + FT_WORK_0, 1);
            break;
        }
        case 2:
            if ((int16_t)hd_r16(m, fighter + FT_SPEED_Y) >= 0) {
                fighter_stop(m, fighter);
                hd_set8(m, fighter + FT_FLAGS_28, 8);
                fighter_forward(m, fighter, 0x200);
                hd_add8(m, fighter + FT_WORK_0, 1);
            } else {
                hd_w16(m, fighter + FT_STATE_TIME, 0x11);
            }
            break;
        case 3: {
            uint16_t camera_x = hd_r16(m, G_CAMERA_X_INT);
            uint16_t x = hd_r16(m, fighter + FT_X_INT);
            uint16_t camera_x2 = (uint16_t)(camera_x + 0x80);
            if (hd_distance(camera_x2, x) < 4) {
                hd_w16(m, fighter + FT_X_INT, camera_x + 0x80);
                hd_w16(m, fighter + FT_Y_INT, 0x6C);
                fighter_stop(m, fighter);
                hd_clear8(m, fighter + FT_FACING, 0x40);
                hd_add8(m, fighter + FT_WORK_0, 1);
            } else {
                hd_w8(m, fighter + FT_STATE_TIME, 0x23);
            }
            break;
        }
        case 4:
            if (hd_r8(m, fighter + FT_STATE_TIME) == 0x4E) {
                hd_w16(m, beam, 6);
                hd_w16(m, beam + BM_X, hd_r16(m, fighter + FT_X_INT));
                hd_w16(m, beam + BM_Y, hd_r16(m, fighter + FT_Y_INT) - 0x40);
                hd_w16(m, beam + BM_X2, hd_r16(m, G_CAMERA_X_INT));
                hd_w16(m, beam + BM_Y2, 0xC8);
                hd_w16(m, beam + BM_SIZE, 2);
                hd_w16(m, beam + 0x0Cu, 0xC00);
                hd_add8(m, fighter + FT_WORK_0, 1);
            }
            break;
        case 5: {
            uint16_t camera_x3 = hd_r16(m, G_CAMERA_X_INT);
            uint16_t right = hd_r16(m, beam + BM_X2);
            uint16_t camera_x4 = (uint16_t)(camera_x3 + 0xFF);
            if (camera_x4 != right && camera_x4 >= right) {
                hd_add16(m, beam + BM_X2, 8);
                return;
            }
            screen_beam_start(m, fighter);
            fighter_advance(m, fighter);
            hd_add8(m, fighter + FT_WORK_0, 1);
            break;
        }
        case 6:
            fighter_hover_step(m, fighter);
            if (screen_beam_grow(m, fighter)) {
                hd_w8(m, G_FIGHT_STEP, 0x23);
                hd_add8(m, fighter + FT_WORK_0, 1);
                hd_w16(m, fighter + FT_WORK_2, 0x12C);
            }
            break;
        case 7:
            hd_add16(m, fighter + FT_WORK_2, -1);
            if (!hd_r16(m, fighter + FT_WORK_2)) {
                hd_w16(m, fighter + FT_SPEED_Y, -0x400);
                hd_w8(m, G_FIGHT_STEP, 0x21);
                hd_clear8(m, fighter + FT_FLAGS_28, 8);
                hd_w8(m, I_BEAM_1, 0);
                hd_w8(m, I_BEAM_2, 0);
                hd_w8(m, G_FIGHT_STEP, 0x22);
                hd_add8(m, fighter + FT_WORK_0, 1);
            } else {
                screen_sparks(m, fighter);
            }
            break;
        case 8:
            fighter_sound(m, other, 0x30);
            fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                .damage = 0x82, .state = 0x1B, .facing = hd_r16(m, other + FT_FACING) ^ 0x40, .speed_x = 0x280,
                    .speed_y = -0x700, .stun = 6 });
            hd_set8(m, other + FT_FLAGS_26, 0x80);
            hd_add8(m, fighter + FT_WORK_0, 1);
            break;
        case 9:
            if (fighter_landed(m, fighter))
                state_land(m, fighter);
            break;
        }
    }
}

/* $0F:F2B3 — S-CPU. États $A6, $CF. À la trame $50, l'adversaire est replacé à 44 pixels devant le combattant et rejeté vers
 * l'avant et vers le bas. */
void mr_buu_state_a6(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
        hd_clear8(m, fighter + FT_FLAGS_25, 8);
        if (!hd_r8(m, fighter + FT_FRAME_TIME))
            state_rest(m, fighter);
    } else if (time == 0x50) {
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) - 0x2C);
            hd_w16(m, other + FT_SPEED_X, -0x200);
        } else {
            hd_w16(m, other + FT_X_INT, hd_r16(m, fighter + FT_X_INT) + 0x2C);
            hd_w16(m, other + FT_SPEED_X, 0x200);
        }
        hd_w16(m, other + FT_Y_INT, hd_r16(m, fighter + FT_Y_INT) - 0x20);
        hd_w16(m, other + FT_SPEED_Y, 0x200);
        fighter_advance(m, other);
        hd_add8(m, other + FT_WORK_0, 1);
    }
}

/* $0F:F336 — S-CPU. États $A8, $D1 (arrière tenu, avant, Y, au sol ; arrière tenu, avant, Y, en vol). Charge à 6 pixels par
 * trame, qui dure 24 trames ou s'arrête au premier coup porté ; une autre commande peut l'interrompre. */
void mr_buu_state_a8(hd_machine *m, uint16_t fighter)
{
    if (!command_match(m, fighter)) {
        switch (hd_r8(m, fighter + FT_PHASE)) {
        case 0:
        case 1: {
            uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
            if (time == 0x10) {
                fighter_forward(m, fighter, 0x600);
            } else if (time < 2) {
                hd_w16(m, fighter + FT_WORK_0, 0);
                hd_w16(m, fighter + FT_SPEED_X, 0);
                hd_w16(m, fighter + FT_SPEED_Y, 0);
            }
            break;
        }
        case 2:
        case 3:
            if (!hd_r8(m, G_FLIGHT))
                object_dust(m, fighter);
            if (hd_r8(m, fighter + FT_FLAGS_25) & 0x80) {
                hd_add8(m, fighter + FT_WORK_0, 1);
                if (hd_r8(m, fighter + FT_STATE_TIME) < 0x1A)
                    return;
                if (hd_r8(m, fighter + FT_WORK_0) < 0x18) {
                    hd_w8(m, fighter + FT_STATE_TIME, 0x10);
                    return;
                }
            }
            hd_w8(m, fighter + FT_STATE_TIME, 0x1A);
            fighter_forward(m, fighter, 0x180);
            break;
        case 8:
            if (!hd_r8(m, fighter + FT_STATE_TIME))
                state_rest(m, fighter);
            break;
        }
    }
}

/* $0F:F3E8 — S-CPU. État $AA (bas, bas-avant, avant, Y, au sol). Bond en avant, puis second élan plus lent après avoir
 * touché le sol : ses vitesses sont gardées dans +$F0 et +$F2. */
void mr_buu_state_aa(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, -0x300);
            hd_w16(m, fighter + FT_WORK_0, 0xFF00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, 0x300);
            hd_w16(m, fighter + FT_WORK_0, 0x100);
        }
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        hd_w16(m, fighter + FT_WORK_2, 0xFE00);
        break;
    case 3:
        if (fighter_landed(m, fighter))
            hd_w8(m, fighter + FT_STATE_TIME, 0x40);
        break;
    case 4:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_2));
        break;
    case 5:
        if (fighter_landed(m, fighter)) {
            hd_w8(m, fighter + FT_STATE_TIME, 0x4C);
            hd_w16(m, fighter + FT_SPEED_X, 0);
        } else {
            hd_w8(m, fighter + FT_STATE_TIME, 0x46);
        }
        break;
    case 6:
        if (!time)
            state_rest(m, fighter);
        break;
    }
}

/* $0F:F498 — S-CPU. États $AC, $D5 (bas tenu, haut, Y, au sol ; bas tenu, haut, Y, en vol). Lance une technique avec une
 * palette choisie selon le costume ; l'autre palette revient à la fin. */
void mr_buu_state_ac(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
        fighter_extra_palette_load(m, fighter, 0x25);
    } else if (time == 1) {
        technique_palette_by_costume(m, fighter);
    }
}

/* $0F:F4DF — S-CPU. État $AD ((R) + B, au sol). Avance d'un pixel par trame derrière l'adversaire dans l'ordre du dessin,
 * puis bondit vers lui à la trame $26. */
void mr_buu_state_ad(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_forward(m, fighter, 0x100);
        fighter_draw_behind(m, fighter);
        break;
    case 5:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x26)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 6:
    case 7:
    case 8:
    case 9:
    case 0x0A:
    case 0x0B:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $0F:F589 — S-CPU. État $C0 (Y en vol). Avance de 4 pixels par trame entre les trames 8 et $30. */
void mr_buu_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x400 : 0x400);
        break;
    case 0x30:
        fighter_stop(m, fighter);
        break;
    }
}

/* $0F:F5B7 — S-CPU. État $C1 (B en vol). Avance de 4 pixels par trame entre les trames 8 et $32. */
void mr_buu_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 8:
        fighter_forward(m, fighter, 0x400);
        break;
    case 0x32:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $0F:F5F2 — S-CPU. État $C2 (haut + Y, en vol). Monte de 4 pixels par trame entre les trames $1C et $40, avec de nouvelles
 * frappes aux trames $1D et $31. */
void mr_buu_state_c2(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else if (time == 0x1C) {
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
    } else {
        if (time != 0x1D && time != 0x31) {
            if (time == 0x40)
                hd_w16(m, fighter + FT_SPEED_Y, 0);
            return;
        }
        fighter_attack_start(m, fighter);
    }
}

/* $0F:F654 — S-CPU. État $C4 (X en vol). Avance de 2 pixels par trame entre les trames 6 et $1B. */
void mr_buu_state_c4(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 6:
        fighter_forward(m, fighter, 0x200);
        break;
    case 0x1B:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
}

/* $0F:F68F — S-CPU. État $CA (bas, bas-arrière, arrière, X, en vol). Avance en descendant entre les trames $0C et $12. */
void mr_buu_state_ca(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0C:
        fighter_forward(m, fighter, 0x180);
        hd_w16(m, fighter + FT_SPEED_Y, 0x200);
        break;
    case 0x12:
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
        break;
    }
}

/* $0F:F6D0 — S-CPU. État $D3 (bas, bas-avant, avant, Y, en vol). Bond, puis plongeon à l'étape 3 avec les vitesses gardées
 * dans +$F0 et +$F2. */
void mr_buu_state_d3(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) >= 2) {
    } else {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        uint16_t value = hd_r16(m, fighter + FT_COMMAND_SPEED_Y);
        hd_w16(m, fighter + FT_SPEED_Y, value);
    }
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        if (hd_r8(m, fighter + FT_FACING) & 0x40) {
            hd_w16(m, fighter + FT_SPEED_X, -0x300);
            hd_w16(m, fighter + FT_WORK_0, 0xFD00);
        } else {
            hd_w16(m, fighter + FT_SPEED_X, 0x300);
            hd_w16(m, fighter + FT_WORK_0, 0x300);
        }
        hd_w16(m, fighter + FT_SPEED_Y, -0x400);
        hd_w16(m, fighter + FT_WORK_2, 0x500);
        break;
    case 3:
        hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + FT_WORK_2));
        break;
    case 5:
    case 6:
    case 7:
        fighter_stop_speed(m, fighter);
        if (!hd_r8(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $0F:F75D — S-CPU. États $AE, $D7 (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Projectile chargé : tant que A reste tenu, il avance peu à peu devant le combattant et grandit aux trames $26 et
 * $2E (numéro de l'objet + 1) ; il part à 4 pixels par trame à la trame $36. */
void mr_buu_state_ae(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time) {
        if (time == 1) {
            hd_w8(m, fighter + FT_WORK_0, 0);
            hd_w8(m, fighter + FT_WORK_2, 0x34);
            hd_w8(m, fighter + FT_WORK_3, 0);
        }
        if (!(hd_r8(m, fighter + FT_HELD_RAW) & 0x80))
            hd_w8(m, fighter + FT_WORK_0, 1);
        uint16_t object = object_of_kinds(m, fighter, 0xF08, 0x1108);
        if (!object)
            return;
        uint8_t time2 = hd_r8(m, fighter + FT_STATE_TIME);
        if (time2) {
            if (time2 < 0x37) {
                if (time2 == 0x36) {
                    hd_w16(m, object + OB_SPEED_X, (hd_r8(m, fighter + FT_FACING) & 0x40) ? -0x400 : 0x400);
                } else {
                    if (time2 == 0x26 || time2 == 0x2E) {
                        if (hd_r8(m, fighter + FT_WORK_0)) {
                            hd_w8(m, fighter + FT_STATE_TIME, 0x35);
                            return;
                        }
                        hd_add8(m, object + OB_NUMBER, 1);
                        hd_add8(m, object, 0x10);
                    }
                    uint16_t work = hd_r16(m, fighter + FT_WORK_2);
                    hd_add16(m, fighter + FT_WORK_2, 1);
                    hd_w16(m, object + OB_X, ((hd_r8(m, fighter + FT_FACING) & 0x40) ? (uint16_t)(-work)
                        : work) + hd_r16(m, fighter + FT_X_INT));
                }
            }
            return;
        }
    }
    state_rest(m, fighter);
}

/* $0F:F827 — S-CPU. États $AF, $D8 (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki) ; arrière,
 * bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Un objet ($12 ou $13 de la famille 8) suit le combattant, 56
 * pixels au-dessus de sa position ; dès que son bit $40 est effacé, il est remis 48 trames plus tard. */
void mr_buu_state_af(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 1)
            hd_w8(m, fighter + FT_WORK_0, 0);
        else if (time == 0x8A)
            hd_add8(m, beam_of(fighter) + 1u, 1);
        uint16_t object = object_of_kinds(m, fighter, 0x1208, 0x1308);
        if (object) {
            hd_w16(m, object + OB_X, hd_r16(m, fighter + FT_X_INT));
            hd_w16(m, object + OB_Y, hd_r16(m, fighter + FT_Y_INT) - 0x38);
            if (!hd_r8(m, fighter + FT_WORK_0)) {
                if (!(hd_r8(m, object) & 0x40))
                    hd_w8(m, fighter + FT_WORK_0, 0x30);
            } else {
                hd_add8(m, fighter + FT_WORK_0, -1);
                if (!hd_r8(m, fighter + FT_WORK_0))
                    hd_set8(m, object, 0x40);
            }
        }
    }
}
