/* États propres à Gotenks. Dans les manipulations, le personnage regarde à droite. */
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

/* --- Outils */

/* $20:B799 et $20:B7CE — S-CPU. Charge une palette et demande l'envoi des couleurs de sprites pendant la prochaine
 * interruption d'affichage. */
static void sprite_palette_change(hd_machine *m, uint16_t number, uint16_t to)
{
    palette_load(m, number, to);
    hd_w16(m, 0x9D, 0x200);
    hd_w16(m, 0x9B, 0x80);
    hd_w16(m, 0x9F, 0x100);
    hd_set8(m, G_TRANSFERS, 0x40);
}

static void body_palette_change(hd_machine *m, uint16_t fighter, uint16_t number)
{
    sprite_palette_change(m, number, fighter == PLAYER_1 ? 0x180 : 0x1A0);
}

static void technique_palette_change(hd_machine *m, uint16_t fighter, uint16_t number)
{
    sprite_palette_change(m, number, fighter == PLAYER_1 ? 0x100 : 0x120);
}

/* --- États */

/* $20:B738 — S-CPU. État $3C. Pose de début de combat, avec un changement de palette du corps à la trame 1, puis trois de la
 * palette de techniques aux trames $76, $7C et $82. */
void gotenks_state_3c(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 1:
        hd_w8(m, fighter + FT_WORK_0, 0);
        hd_w8(m, fighter + FT_WORK_1, 0);
        body_palette_change(m, fighter, 0x23);
        break;
    case 0x76:
        technique_palette_change(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC5));
        break;
    case 0x7C:
        technique_palette_change(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC7));
        break;
    case 0x82:
        technique_palette_change(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC9));
        break;
    }
}

/* $20:B803 — S-CPU. État $3E. Attente jusqu'au fondu. Le combattant court d'abord vers le centre de l'image, à 3 pixels par
 * trame (l'étape boucle entre les trames 7 et $13), puis change six fois de palette entre les trames $44 et $63. */
void gotenks_state_3e(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        if (fighter == PLAYER_1)
            hd_clear8(m, I_FLAGS, 1);
        else
            hd_set8(m, I_FLAGS, 1);
        hd_clear8(m, fighter + FT_FACING, 0x40);
        hd_w16(m, fighter + FT_SPEED_X, 0x300);
        uint16_t camera_x = hd_r16(m, G_CAMERA_X_INT);
        uint16_t x = hd_r16(m, fighter + FT_X_INT);
        uint16_t camera_x2 = (uint16_t)(camera_x + 0x80);
        if (camera_x2 < x) {
            hd_set8(m, fighter + FT_FACING, 0x40);
            hd_w16(m, fighter + FT_SPEED_X, -0x300);
        }
        if (hd_distance(camera_x2, x) < 0x10) {
            hd_w8(m, fighter + FT_STATE_TIME, 0x1A);
            fighter_stop_speed(m, fighter);
        }
    } else if (time >= 0x13) {
        switch (time) {
        case 0x13:
            if (time == 0x13)
                hd_w8(m, fighter + FT_STATE_TIME, 7);
            break;
        case 0x44:
            fighter_palette_load(m, fighter, fighter == PLAYER_1 ? 0x135 : 0x136);
            break;
        case 0x4A:
            fighter_palette_load(m, fighter, fighter == PLAYER_1 ? 0x137 : 0x138);
            break;
        case 0x50:
            fighter_palette_load(m, fighter, fighter == PLAYER_1 ? 0x139 : 0x13A);
            break;
        case 0x57:
            fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0xE8));
            break;
        case 0x5D:
            fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0xF0));
            break;
        case 0x63:
            fighter_palette_load(m, fighter, (uint16_t)(hd_r16(m, fighter + FT_PALETTE) + 0xF8));
            break;
        }
    } else {
        hd_add16(m, fighter + FT_KO_TIME, -1);
        uint16_t camera_x3 = hd_r16(m, G_CAMERA_X_INT);
        uint16_t x2 = hd_r16(m, fighter + FT_X_INT);
        uint16_t camera_x4 = (uint16_t)(camera_x3 + 0x80);
        if (hd_distance(camera_x4, x2) >= 0x10) {
            if (time == 0x13)
                hd_w8(m, fighter + FT_STATE_TIME, 7);
        } else {
            fighter_stop_speed(m, fighter);
            hd_w8(m, fighter + FT_STATE_TIME, 0x13);
        }
    }
    ko_fade(m, fighter);
}

/* $20:B93C — S-CPU. État $82. Vaincu en vol : l'animation reboucle à la trame $3C jusqu'à la fin du fondu. */
void gotenks_state_82(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        hd_w8(m, fighter + FT_STATE_TIME, 0x3C);
    ko_fade(m, fighter);
}

/* $20:B94A — S-CPU. État $3F. Pose de victoire : trois changements de palette, aux trames 6, $0C et $12. L'original y lit la
 * palette du corps sur 8 bits. */
void gotenks_state_3f(hd_machine *m, uint16_t fighter)
{
    uint8_t work = hd_r8(m, fighter + FT_WORK_0);
    if (!work) {
        uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
        if (time == 6) {
            if (!work)
                fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC9));
        } else if (time == 0x0C) {
            if (!work)
                fighter_palette_load(m, fighter, (uint16_t)(hd_r8(m, fighter + FT_PALETTE) + 0xC5));
        } else if (time == 0x12 && !work) {
            fighter_palette_load(m, fighter, hd_r8(m, fighter + FT_PALETTE));
            hd_add8(m, fighter + FT_WORK_0, 1);
        }
    }
}

/* $20:BA00 — S-CPU. État $93 (B de loin). Avance de 2 pixels par trame pendant l'étape 2. */
void gotenks_state_93(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 4:
    case 5:
        return;
    case 2:
        fighter_forward(m, fighter, 0x200);
        break;
    case 3:
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $20:BA52 — S-CPU. État $94 (bas + Y). Frappe une seconde fois à la trame $13. */
void gotenks_state_94(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time)
        state_rest_crouched(m, fighter);
    else if (time == 0x13)
        fighter_attack_start(m, fighter);
}

/* $20:BA6A — S-CPU. État $95 (bas + B). Avance de 2 pixels par trame pendant l'étape 2, accroupi. */
void gotenks_state_95(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
    case 4:
        return;
    case 2:
        fighter_forward(m, fighter, 0x200);
        break;
    case 3:
        fighter_stop_speed(m, fighter);
        break;
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest_crouched(m, fighter);
}

/* $20:BAD6 — S-CPU. État $A1 (bas, bas-arrière, arrière, X, au sol). Saute en avant à la trame 6 (2 pixels vers la droite
 * mais 1,875 vers la gauche) et redevient libre au sol. */
void gotenks_state_a1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 6) {
        if (time == 6) {
            if (hd_r8(m, fighter + FT_FACING) & 0x40)
                hd_w16(m, fighter + FT_SPEED_X, -0x1E0);
            else
                hd_w16(m, fighter + FT_SPEED_X, 0x200);
            hd_w16(m, fighter + FT_SPEED_Y, -0x480);
        } else if (fighter_landed(m, fighter)) {
            state_rest(m, fighter);
        }
    }
}

/* $20:BB09 — S-CPU. État $A5 (bas-avant + Y, au sol). Glissade à 3 pixels par trame à partir de la trame 8, ralentie ensuite
 * de 1/16 de pixel par trame ; une autre commande peut l'interrompre. Vers la gauche, l'arrêt n'est vu qu'au changement de
 * signe, donc une trame plus tard. */
void gotenks_state_a5(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        fighter_set_state(m, fighter, 0xA6);
        fighter_stop(m, fighter);
    } else {
        switch (hd_r8(m, fighter + FT_PHASE)) {
        case 0:
            if (time == 8)
                fighter_forward(m, fighter, 0x300);
            return;
        case 2:
        case 3:
        case 4:
        case 5: {
            uint16_t speed_x = hd_r16(m, fighter + FT_SPEED_X);
            if (!speed_x)
                return;
            if ((int16_t)speed_x >= 0) {
                uint16_t speed_x2 = (uint16_t)(speed_x - 0x10);
                hd_w16(m, fighter + FT_SPEED_X, speed_x2);
                if ((int16_t)(speed_x2) < 0)
                    hd_w16(m, fighter + FT_SPEED_X, 0);
            } else {
                hd_add16(m, fighter + FT_SPEED_X, 0x10);
                if (speed_x + 0x10 > 0xFFFF)
                    hd_w16(m, fighter + FT_SPEED_X, 0);
            }
            break;
        }
        }
        command_match(m, fighter);
    }
}

/* $20:BB8B — S-CPU. État $A7 (avant, bas-avant, bas, bas-arrière, arrière, Y, au sol). Saisie : l'adversaire est tenu,
 * retourné à la trame $25, puis projeté en arrière avec 40 de dégât à la trame $27. */
void gotenks_state_a7(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    hd_w8(m, fighter + FT_CONTACTS, 0xF0);
    fighter_hold_opponent(m, fighter, 0x20BC0E);
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        hd_set8(m, fighter + FT_FLAGS_27, 2);
        break;
    case 1:
        fighter_draw_behind(m, fighter);
        break;
    case 0x25:
        hd_w8(m, other + FT_FACING, hd_r8(m, fighter + FT_FACING));
        break;
    case 0x27:
        fighter_sound(m, other, 0x30);
        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
            .damage = 0x28, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING) ^ 0x40, .speed_x = 0x280,
                .speed_y = -0x800, .stun = 6 });
        break;
    }
}

/* $20:BC5E — S-CPU. État $A8 (bas, bas-avant, avant, Y, au sol). Court vers l'adversaire à 5 pixels par trame ; à moins de
 * 80 pixels, s'arrête, saute à la trame $1C et retombe dans l'état $AA. */
void gotenks_state_a8(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
    case 1:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x0A) {
            if (hd_r8(m, fighter + FT_FACING) & 0x40) {
                hd_w16(m, fighter + FT_SPEED_X, -0x500);
                hd_w16(m, fighter + FT_WORK_0, 0xFD00);
                hd_w16(m, fighter + FT_WORK_2, 0xFE80);
            } else {
                hd_w16(m, fighter + FT_SPEED_X, 0x500);
                hd_w16(m, fighter + FT_WORK_0, 0x300);
                hd_w16(m, fighter + FT_WORK_2, 0x180);
            }
        }
        break;
    case 2: {
        uint16_t other_x = hd_r16(m, fighter_opponent(fighter) + FT_X_INT);
        uint16_t x = hd_r16(m, fighter + FT_X_INT);
        if (hd_distance(other_x, x) >= 0x50 && hd_r8(m, fighter + FT_STATE_TIME) < 0x16) {
            uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
            if (!(time & 1))
                object_dust(m, fighter);
            return;
        }
        hd_w8(m, fighter + FT_STATE_TIME, 0x16);
        hd_w16(m, fighter + FT_SPEED_X, 0);
        break;
    }
    case 3:
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x1C) {
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
            hd_w16(m, fighter + FT_SPEED_Y, -0x600);
        }
        break;
    case 4:
        if (fighter_landed(m, fighter)) {
            state_land(m, fighter);
            object_dust(m, fighter);
            fighter_set_state(m, fighter, 0xAA);
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_2));
        }
        break;
    }
}

/* $20:BD1A et $20:C278 — S-CPU. États $A9, $B1. Chute jusqu'au sol, puis atterrissage. */
void gotenks_state_a9(hd_machine *m, uint16_t fighter)
{
    if (fighter_landed(m, fighter))
        state_land(m, fighter);
}

/* $20:BD26 — S-CPU. État $AA. Suite de l'état $A8 : glissade ralentie de 1/8 de pixel par trame, avec de la poussière toutes
 * les 4 trames. */
void gotenks_state_aa(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        uint16_t speed_x = hd_r16(m, fighter + FT_SPEED_X);
        if (speed_x) {
            if ((int16_t)speed_x >= 0) {
                uint16_t speed_x2 = (uint16_t)(speed_x - 0x20);
                hd_w16(m, fighter + FT_SPEED_X, speed_x2);
                if ((int16_t)(speed_x2) < 0)
                    hd_w16(m, fighter + FT_SPEED_X, 0);
            } else {
                hd_add16(m, fighter + FT_SPEED_X, 0x20);
                if (speed_x + 0x20 > 0xFFFF)
                    hd_w16(m, fighter + FT_SPEED_X, 0);
            }
            if (!(time & 3))
                object_dust(m, fighter);
        }
    }
}

/* $20:BE10 — S-CPU. État $AC (arrière, bas-arrière, bas, bas-avant, avant, A, au sol (10 de ki)). Charge les tuiles de la
 * technique ; le projectile est créé par l'animation. */
void gotenks_state_ac(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE_TIME) == 2)
        fighter_extra_graphics_load(m, fighter, 0x49, fighter == PLAYER_1 ? 0x6B00 : 0x7B00);
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $20:BE38 — S-CPU. États $AD, $DB (bas, bas-arrière, avant, A, au sol (10 de ki) ; bas, bas-arrière, avant, A, en vol (10
 * de ki)). Technique chargée : relâcher A avant la trame $16 ou $22 mène à une fin plus courte de l'animation ; les rangs
 * +$6C et +$6E sautent alors les sons et les objets qui n'ont pas servi. */
void gotenks_state_ad(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time >= 2) {
        if (time == 2) {
            fighter_extra_graphics_load(m, fighter, 0x4A, fighter == PLAYER_1 ? 0x6B00 : 0x7B00);
            return;
        }
        if (time < 0x11)
            return;
        if (time < 0x2E) {
            if (!(hd_r8(m, fighter + FT_HELD_RAW) & 0x80)) {
                if (time < 0x16) {
                    hd_w8(m, fighter + FT_STATE_TIME, 0x52);
                    hd_w8(m, fighter + FT_OBJECTS_DONE, 2);
                    hd_w8(m, fighter + FT_SOUNDS_DONE, 2);
                } else if (time < 0x22) {
                    hd_w8(m, fighter + FT_STATE_TIME, 0x3C);
                    hd_w8(m, fighter + FT_OBJECTS_DONE, 1);
                    hd_w8(m, fighter + FT_SOUNDS_DONE, 1);
                }
            }
            return;
        }
    }
    if (!time)
        state_rest(m, fighter);
}

/* $20:BE96 — S-CPU. État $AE (avant, arrière, bas-arrière, bas, bas-avant, avant, Y, au sol). Charge les tuiles de la
 * technique ; le reste vient de l'animation. */
void gotenks_state_ae(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 2)
        fighter_extra_graphics_load(m, fighter, 0x49, fighter == PLAYER_1 ? 0x6B00 : 0x7B00);
    else if (!time)
        state_rest(m, fighter);
}

/* $20:BEBE — S-CPU. État $B6. Suite de l'état $AE : l'objet $03 de la famille 4 tient l'adversaire. Le combattant le
 * rejoint, l'envoie en l'air, saute à sa hauteur et le renvoie vers le bas ; après 300 à 315 trames, et dès que l'objet est
 * loin des bords de l'image, l'adversaire en sort avec 120 de dégât. Si l'objet a disparu, le combat reprend aussitôt. */
void gotenks_state_b6(hd_machine *m, uint16_t fighter)
{
    uint16_t other = fighter_opponent(fighter);
    fighter_hit_palette_end(m, fighter);
    fighter_hit_palette_end(m, other);
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time != 1 && time != 2 && time != 3) {
        if (time < 0x10) {
            hd_w8(m, fighter + FT_STATE_TIME, 2);
            uint16_t object = object_of_kind(m, fighter, 0x403);
            if (object) {
                if (hd_r8(m, object + OB_TIME) == 4 && fighter_landed(m, fighter)) {
                    hd_w8(m, fighter + FT_STATE_TIME, 0x10);
                    fighter_forward(m, fighter, 0x300);
                }
                return;
            }
        } else if (time < 0x23) {
            fighter_hit_palette_end(m, fighter);
            uint16_t object2 = object_of_kind(m, fighter, 0x403);
            if (object2) {
                uint16_t x = hd_r16(m, fighter + FT_X_INT);
                uint16_t object_x = hd_r16(m, object2 + OB_X);
                if (hd_distance(x, object_x) >= 0x20) {
                    if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x22)
                        hd_w8(m, fighter + FT_STATE_TIME, 0x16);
                } else {
                    hd_w8(m, fighter + FT_STATE_TIME, 0x22);
                    fighter_stop(m, fighter);
                }
                return;
            }
        } else if (time >= 0x3C) {
            if (time >= 0x4D) {
                if (time < 0x61) {
                    if (time != 0x54) {
                        if (fighter_landed(m, fighter)) {
                            fighter_advance(m, fighter);
                            hd_w16(m, fighter + FT_WORK_0, (hd_r8(m, G_FRAME) & 0x0F) + 0x12C);
                        }
                        return;
                    }
                    hd_clear8(m, fighter + FT_FLAGS_28, 8);
                    uint16_t object3 = object_of_kind(m, fighter, 0x403);
                    if (object3) {
                        if (hd_r8(m, fighter + FT_FACING) & 0x40)
                            hd_w16(m, object3 + OB_SPEED_X, -0x1000);
                        else
                            hd_w16(m, object3 + OB_SPEED_X, 0x1000);
                        hd_w16(m, object3 + OB_SPEED_Y, 0x1000);
                        hd_add8(m, object3 + OB_TIME, 1);
                        return;
                    }
                } else if (!hd_r16(m, fighter + FT_WORK_0)) {
                    uint16_t object4 = object_of_kind(m, fighter, 0x403);
                    if (object4) {
                        uint16_t object_x2 = hd_r16(m, object4 + OB_X);
                        uint16_t camera_x = hd_r16(m, G_CAMERA_X_INT);
                        if ((uint16_t)(object_x2 - camera_x) < 0x40 || (uint16_t)(camera_x + 0x100 - object_x2) < 0x40 ||
                            hd_r16(m, object4 + OB_Y) < 0x40 || hd_r16(m, object4 + OB_Y) >= 0xD0)
                            return;
                        hd_w16(m, fighter + FT_WORK_0, object_x2);
                        hd_w16(m, fighter + FT_WORK_2, hd_r16(m, object4 + OB_Y));
                        hd_w16(m, object4, 0x188A);
                        hd_w16(m, object4 + OB_IMAGE, 0);
                        hd_w16(m, object4 + OB_FLAGS, 4);
                        hd_w16(m, object4 + OB_SPEED_X, 0);
                        hd_w16(m, object4 + OB_SPEED_Y, 0);
                        hd_w16(m, object4 + OB_TIME, 0);
                        fighter_scripted_damage(m, fighter, &(hd_scripted_hit){
                            .damage = 0x78, .state = 0x1B, .facing = hd_r16(m, fighter + FT_FACING), .speed_x = 0x280,
                                .speed_y = -0x700, .stun = 6 });
                        uint16_t work = hd_r16(m, fighter + FT_WORK_0);
                        hd_w16(m, other + FT_X_INT, work);
                        hd_w16(m, other + FT_SCREEN_X + 1u, work - hd_r16(m, G_CAMERA_X_INT));
                        uint16_t work2 = hd_r16(m, fighter + FT_WORK_2);
                        hd_w16(m, other + FT_Y_INT, work2);
                        hd_w16(m, other + FT_SCREEN_Y + 1u, work2);
                        fighter_sound(m, other, 0x30);
                    }
                } else {
                    hd_add16(m, fighter + FT_WORK_0, -1);
                    fighter_hover_step(m, fighter);
                    return;
                }
            } else if (time >= 0x3D) {
                if (time == 0x3D) {
                    hd_w16(m, fighter + FT_SPEED_Y, -0xA00);
                    return;
                }
                uint16_t object5 = object_of_kind(m, fighter, 0x403);
                if (object5) {
                    uint16_t y = hd_r16(m, fighter + FT_Y_INT);
                    uint16_t object_y = hd_r16(m, object5 + OB_Y);
                    if (hd_distance(y, object_y) < 0x20) {
                        hd_w16(m, object5 + OB_SPEED_Y, 0);
                        hd_set8(m, fighter + FT_FLAGS_28, 8);
                        hd_w8(m, fighter + FT_STATE_TIME, 0x4C);
                        hd_add8(m, object5 + OB_TIME, 1);
                    } else {
                        hd_w8(m, fighter + FT_STATE_TIME, 0x3E);
                    }
                    return;
                }
            } else {
                return;
            }
        } else if (time == 0x2A) {
            uint16_t object6 = object_of_kind(m, fighter, 0x403);
            if (object6) {
                hd_w16(m, object6 + OB_SPEED_Y, -0xC00);
                return;
            }
        } else {
            return;
        }
        hd_w8(m, G_FIGHT_STEP, 0x1F);
        state_rest(m, fighter);
        return;
    }
    hd_clear8(m, fighter + FT_FLAGS_25, 8);
    hd_set8(m, fighter + FT_CONTACTS, 0x40);
    fighter_palette_restore(m, fighter);
}

/* $20:C155 — S-CPU. État $AF ((R) + Y, au sol). Avance d'un pixel par trame derrière l'adversaire dans l'ordre du dessin,
 * puis bondit vers lui à la trame $20. */
void gotenks_state_af(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_PHASE)) {
    case 0:
        fighter_forward(m, fighter, 0x100);
        fighter_draw_behind(m, fighter);
        break;
    case 4:
        fighter_stop(m, fighter);
        if (hd_r8(m, fighter + FT_STATE_TIME) == 0x20)
            fighter_leap_to_opponent(m, fighter);
        break;
    case 5:
    case 6:
    case 7:
    case 8:
        if (!hd_r16(m, fighter + FT_STATE_TIME))
            state_rest(m, fighter);
        break;
    }
}

/* $20:C1F9 — S-CPU. État $B0 (avant, bas, Y, en l'air). Plonge en diagonale à la trame 6. Un coup porté fait rebondir en
 * arrière (état $B1) ; sinon l'état $B2 suit au sol. */
void gotenks_state_b0(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
    } else if (time == 6) {
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
    } else if (time >= 6) {
        if (fighter_landed(m, fighter)) {
            fighter_stop(m, fighter);
            fighter_set_state(m, fighter, 0xB2);
        } else if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, 0xB1);
            fighter_forward(m, fighter, -0x100);
            hd_w16(m, fighter + FT_SPEED_Y, -0x700);
        } else {
            hd_w8(m, fighter + FT_STATE_TIME, 0x0A);
        }
    }
}

/* $20:C28E — S-CPU. État $B3 (avant, arrière, avant, A, en l'air (5 de ki)). Lance une technique en l'air : recule et
 * remonte à la trame $0C, puis retombe. */
void gotenks_state_b3(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x49, fighter == PLAYER_1 ? 0x6B00 : 0x7B00);
    } else if (time == 0x0C) {
        fighter_jump_attack_count(m, fighter);
        fighter_forward(m, fighter, -0x200);
        hd_w16(m, fighter + FT_SPEED_Y, -0x500);
    } else if (fighter_landed(m, fighter)) {
        state_land(m, fighter);
    }
}

/* $20:C2DF — S-CPU. État $B4 (arrière, bas-arrière, bas, bas-avant, avant, Y, au sol). Trois coups : aux trames $15 et $29,
 * puis course à 4 pixels par trame ; à moins de 48 pixels de l'adversaire, l'animation passe au coup sauté de la trame $62. */
void gotenks_state_b4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_jump_begin(m, fighter);
    } else {
        if (time != 0x15 && time != 0x29) {
            if (time == 0x3C) {
                if (hd_r8(m, fighter + FT_FACING) & 0x40) {
                    hd_w16(m, fighter + FT_SPEED_X, -0x400);
                    hd_w16(m, fighter + FT_WORK_0, 0xFE00);
                } else {
                    hd_w16(m, fighter + FT_SPEED_X, 0x400);
                    hd_w16(m, fighter + FT_WORK_0, 0x200);
                }
                return;
            }
            if (time != 0x62) {
                if (hd_r8(m, fighter + FT_PHASE) == 0x0F) {
                    if (!(time & 3))
                        object_dust(m, fighter);
                    uint16_t other_x = hd_r16(m, fighter_opponent(fighter) + FT_X_INT);
                    uint16_t x = hd_r16(m, fighter + FT_X_INT);
                    if (hd_distance(other_x, x) < 0x30)
                        hd_w8(m, fighter + FT_STATE_TIME, 0x5A);
                    if (hd_r8(m, fighter + FT_STATE_TIME) >= 0x5A)
                        fighter_stop(m, fighter);
                }
                return;
            }
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
            hd_w16(m, fighter + FT_SPEED_Y, -0xA00);
        }
        fighter_attack_start(m, fighter);
    }
}

/* $20:C3AC — S-CPU. État $C0 (Y en vol). Avance de 5 pixels par trame entre les trames $0A et $22. */
void gotenks_state_c0(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 0x0A:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x500 : 0x500);
        break;
    case 0x22:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:C3DA — S-CPU. État $C1 (B en vol). Avance de 5 pixels par trame entre les trames 4 et $20. */
void gotenks_state_c1(hd_machine *m, uint16_t fighter)
{
    switch (hd_r8(m, fighter + FT_STATE_TIME)) {
    case 0:
        state_rest(m, fighter);
        break;
    case 4:
        hd_w16(m, fighter + FT_SPEED_X, hd_r8(m, fighter + FT_FACING) ? -0x500 : 0x500);
        break;
    case 0x20:
        fighter_stop(m, fighter);
        break;
    }
}

/* $20:C408 — S-CPU. État $C2 (haut + Y en vol). Monte de 5 pixels par trame à partir de la trame 8 ; un coup porté mène à
 * l'état $CE. */
void gotenks_state_c2(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 8)
            hd_w16(m, fighter + FT_SPEED_Y, -0x500);
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80))
            fighter_set_state(m, fighter, 0xCE);
    }
}

/* $20:C42F — S-CPU. État $C3 (bas + B en vol). Descend de 5 pixels par trame à partir de la trame 8 ; un coup porté mène à
 * l'état $CE. */
void gotenks_state_c3(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        if (time == 8)
            hd_w16(m, fighter + FT_SPEED_Y, 0x500);
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80))
            fighter_set_state(m, fighter, 0xCE);
    }
}

/* $20:C484 — S-CPU. État $CE. Descend d'un demi-pixel par trame, puis repos. */
void gotenks_state_ce(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
    else
        hd_w16(m, fighter + FT_SPEED_Y, 0x80);
}

/* $20:C499 — S-CPU. État $D0. Monte d'un demi-pixel par trame, puis repos. */
void gotenks_state_d0(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
    else
        hd_w16(m, fighter + FT_SPEED_Y, -0x80);
}

/* $20:C4AE — S-CPU. État $D1 (bas, bas-avant, avant, Y, en vol). Deux élans de 4 pixels par trame, aux trames $0A et $1C,
 * puis un plus lent ; un coup porté mène à l'état $D2. */
void gotenks_state_d1(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (!time) {
        state_rest(m, fighter);
    } else {
        switch (time) {
        case 0x0A:
        case 0x1C:
            if (!hd_r8(m, fighter + FT_FACING)) {
                hd_w16(m, fighter + FT_WORK_0, 0x200);
                hd_w16(m, fighter + FT_SPEED_X, 0x400);
            } else {
                hd_w16(m, fighter + FT_WORK_0, 0xFE00);
                hd_w16(m, fighter + FT_SPEED_X, -0x400);
            }
            break;
        case 0x16:
            fighter_stop(m, fighter);
            break;
        case 0x2C:
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
            break;
        }
        if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80))
            fighter_set_state(m, fighter, 0xD2);
    }
}

/* $20:C522 — S-CPU. État $D4 (avant, bas, Y, en vol). Version en vol de l'état $B0 ; les suites sont les états $D5 et $D6. */
void gotenks_state_d4(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        hd_set8(m, fighter + FT_FLAGS_28, 8);
        hd_w16(m, fighter + FT_SPEED_X, 0);
        hd_w16(m, fighter + FT_SPEED_Y, 0);
    } else if (time == 6) {
        fighter_forward(m, fighter, 0x400);
        hd_w16(m, fighter + FT_SPEED_Y, 0x400);
    } else if (time >= 6) {
        if (fighter_landed_in_flight(m, fighter)) {
            fighter_stop(m, fighter);
            fighter_set_state(m, fighter, 0xD6);
        } else if (!(hd_r8(m, fighter + FT_FLAGS_25) & 0x80)) {
            fighter_set_state(m, fighter, 0xD5);
            fighter_forward(m, fighter, -0x100);
            hd_w16(m, fighter + FT_SPEED_Y, 0);
        } else {
            hd_w8(m, fighter + FT_STATE_TIME, 0x0A);
        }
    }
}

/* $20:C5AB — S-CPU. États $D8, $D9 (arrière, bas-arrière, bas, bas-avant, avant, A, en vol (10 de ki)). Lance un projectile,
 * créé par l'animation ; l'état $D9 remplace $D8 si l'adversaire est plus bas, pour viser vers le bas. */
void gotenks_state_d8(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 1) {
        if ((int16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) - hd_r16(m, fighter_opponent(fighter) + FT_SCREEN_Y + 1u)) < 0)
            hd_add8(m, fighter + FT_STATE, 1);
    } else if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x49, fighter == PLAYER_1 ? 0x6B00 : 0x7B00);
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $20:C5ED — S-CPU. État $DA (avant, arrière, avant, A, en vol (5 de ki)). Lance une technique en vol et recule de 2 pixels
 * par trame à partir de la trame $0C. */
void gotenks_state_da(hd_machine *m, uint16_t fighter)
{
    uint8_t time = hd_r8(m, fighter + FT_STATE_TIME);
    if (time == 2) {
        fighter_extra_graphics_load(m, fighter, 0x49, fighter == PLAYER_1 ? 0x6B00 : 0x7B00);
    } else if (time == 0x0C) {
        fighter_jump_attack_count(m, fighter);
        fighter_forward(m, fighter, -0x200);
    }
    if (!hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}
