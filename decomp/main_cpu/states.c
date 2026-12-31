#include "states.h"
#include "characters.h"
#include "commands.h"
#include "damage.h"
#include "fighter.h"
#include "game.h"
#include "movement.h"
#include "reactions.h"
#include "scenes.h"
#include "sound.h"
#include "walk.h"

/* --- Fins communes */

/* $0F:9EB1 — S-CPU. Manipulation, sinon attaque simple ; rien pendant que le combattant encaisse un coup. */
bool state_try_attack(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_FLAGS_25) & 8)
        return false;
    return command_match(m, fighter) || fighter_try_attack(m, fighter);
}

/* $0F:9FA3 — S-CPU. Retour au repos, au sol ou en vol. */
void state_rest(hd_machine *m, uint16_t fighter)
{
    fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x60 : 0x00);
    fighter_stop(m, fighter);
}

/* $0F:9FB8 — S-CPU. Réception au sol, sans bruit pour le personnage 6. */
void state_land(hd_machine *m, uint16_t fighter)
{
    fighter_set_state(m, fighter, 0x3B);
    if (hd_r8(m, fighter) != 6)
        fighter_sound(m, fighter, 0x0C);
    fighter_stop(m, fighter);
}

/* --- États libres */

/* $0F:9EC6, $0F:9F35 — S-CPU. Se retourner, attaquer, charger, ou bien suivre la croix. */
void state_walking(hd_machine *m, uint16_t fighter)
{
    if (!fighter_turn_check(m, fighter, false) && !state_try_attack(m, fighter) && !fighter_try_charge(m, fighter))
        fighter_try_walk(m, fighter);
}

/* $0F:9E94 — S-CPU. Les mêmes, avec le flottement sur place. */
void state_standing(hd_machine *m, uint16_t fighter)
{
    fighter_hover(m, fighter);
    state_walking(m, fighter);
}

/* $0F:9F35 est une copie de $0F:9EC6. */
void state_crouching(hd_machine *m, uint16_t fighter) { state_walking(m, fighter); }

/* $0F:9F4E — S-CPU. Se relever : le repos revient quand l'animation, à sa fin, a remis le temps à 0. */
void state_rising(hd_machine *m, uint16_t fighter)
{
    if (!state_try_attack(m, fighter) && !hd_r16(m, fighter + FT_STATE_TIME))
        state_rest(m, fighter);
}

/* $0F:9F60 — S-CPU. Saut : l'élan est donné à la trame 2 ; attaques permises en l'air, manipulations seulement avant. */
void state_jumping(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_PHASE)) {
        if (hd_r8(m, fighter + FT_STATE_TIME) == 2) {
            hd_w16(m, fighter + FT_SPEED_Y, hd_r16(m, fighter + 0x84u));
            hd_w16(m, fighter + FT_SPEED_X, hd_r16(m, fighter + FT_WORK_0));
        }
        command_match(m, fighter);
        return;
    }
    if (!fighter_landed(m, fighter)) {
        state_try_attack(m, fighter);
        return;
    }
    state_land(m, fighter);
    if (state_try_attack(m, fighter) && fighter_turn_check(m, fighter, true))
        hd_w8(m, fighter + FT_FACING, hd_r8(m, fighter + FT_FACING) ^ 0x40);
}

/* --- Enchaînement */

/* $0D:EC98 — S-CPU. Un combattant dont le bit 7 de +$26 est mis change de palette ($0180 à $018E) un passage sur deux. */
void fighter_palette_cycle(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, fighter + FT_FLAGS_26) & 0x80))
        return;
    hd_add8(m, 0x30E0, 1);
    if (!(hd_r8(m, 0x30E0) & 1))
        return;
    hd_add8(m, 0x30E1, 1);
    if (hd_r8(m, 0x30E1) >= 15)
        hd_w8(m, 0x30E1, 0);
    fighter_palette_load(m, fighter, (uint16_t)(0x180 + hd_r8(m, 0x30E1)));
}

typedef void state_function(hd_machine *m, uint16_t fighter);

static state_function *reconstructed(uint32_t address)
{
    static const struct { uint32_t address; state_function *run; } STATES[] = {
        { 0x0F9E75, state_idle }, { 0x0F9E77, state_beam_follow }, { 0x0F9E94, state_standing }, { 0x0F9EC6, state_walking },
        { 0x0F9F35, state_crouching }, { 0x0F9F4E, state_rising }, { 0x0F9F60, state_jumping }, { 0x0FA081, state_guarding },
        { 0x0FA099, state_guarding_crouched }, { 0x0FA0B1, state_guard_start }, { 0x0FA0E4, state_guard_crouched_start },
        { 0x0FA12E, state_jump_start }, { 0x0FA14C, state_hit }, { 0x0FA16E, state_hit_crouched },
        { 0x0FA190, state_knocked_back }, { 0x0FA1E0, state_falling }, { 0x0FA203, state_thrown_spinning },
        { 0x0FA217, state_thrown }, { 0x0FA297, state_knocked_down }, { 0x0FA35E, state_getting_up }, { 0x0FA3BE, state_idle },
        { 0x0FA3C0, state_blinking }, { 0x0FA3CF, state_idle }, { 0x0FA3D1, state_idle }, { 0x0FA3D3, state_idle },
        { 0x0FA3D5, state_released }, { 0x0FA451, state_landing }, { 0x0FA47B, state_stunned_flying },
        { 0x0FA47F, state_stunned }, { 0x0FA499, state_turning }, { 0x0FA4B5, state_idle }, { 0x0FA4B7, state_dive },
        { 0x0FA560, state_dive_end }, { 0x0FA64B, state_shaken }, { 0x0FA67D, state_idle }, { 0x0FA67F, state_absorbed },
        { 0x0FA954, state_acting }, { 0x0FA966, state_sinking_dead }, { 0x0FA9A4, state_sinking },
        { 0x0FAA21, state_hit_flying }, { 0x0FAA54, state_ending }, { 0x0FAA60, state_ending_crouched },
        { 0x0FAA6C, state_ending }, { 0x0FAA78, state_ending }, { 0x0FAA84, state_duel_attacker }, { 0x0FAB13, state_idle },
        { 0x0FAB15, state_duel_move_up }, { 0x0FAB2D, state_duel_move_down }, { 0x0FAB60, state_duel_defender },
        { 0x0FABEF, state_duel_deflect }, { 0x0FACB1, state_duel_struck }, { 0x0FADA4, state_duel_blasted },
        { 0x0FAE14, state_duel_dodge }, { 0x0FAE9D, state_duel_start }, { 0x0FAF01, state_duel_over },
        { 0x0FAF3D, state_duel_approach }, { 0x0FAFEF, state_idle }, { 0x0FAFF1, state_clash }, { 0x0FB21C, state_idle },
        { 0x0FB21E, state_reload }, { 0x0FB263, state_round_over }, { 0x0FB31B, state_victory },
        { 0x10AEB6, state_knocked_back_6 }, { 0x10AF8E, state_knocked_down_6 }, { 0x20BABA, state_ending_jump },
        { 0x20BDF8, state_ending }, { 0x20BE04, state_ending },
#define CHARACTER_STATE(address, function) { address, function },
        HD_CHARACTER_STATES(CHARACTER_STATE)
#undef CHARACTER_STATE
    };
    for (unsigned i = 0; i < sizeof STATES / sizeof *STATES; i++) {
        if (STATES[i].address == address)
            return STATES[i].run;
    }
    return 0;
}

/* $0F:8004 — S-CPU. Suites d'un coup, compteurs, puis routine de l'état. En démonstration, l'ordinateur tient les deux
 * combattants. `left_in_y` est ce que la lecture de l'animation a laissé dans Y : l'état $53, et les états $BA et $D3 du
 * personnage 5 ($20:E4EB et $20:E56F), s'en servent comme de l'adresse de l'adversaire. L'original modifie ainsi des octets
 * quelconques. */
void fighter_run_state(hd_machine *m, uint16_t fighter, uint16_t left_in_y)
{
    if (hd_r8(m, G_DEMO))
        hd_set8(m, fighter + FT_FLAGS_26, 0x10);
    fighter_guard_result(m, fighter);
    fighter_hit_result(m, fighter);
    stun_gauge_recover(m, fighter);
    fighter_palette_cycle(m, fighter);
    if (hd_r8(m, fighter + FT_NO_THROW_TIME))
        hd_add8(m, fighter + FT_NO_THROW_TIME, -1);
    if (hd_r16(m, fighter + FT_COMMAND_DELAY))
        hd_add16(m, fighter + FT_COMMAND_DELAY, -1);
    hd_w16(m, 0x00, hd_r8(m, fighter + FT_STATE)); /* l'état $A4 du personnage 5 relit $01 sans l'avoir écrit */
    uint32_t states = 0x0F0000 | hd_r16(m, 0x0F8061 + hd_r8(m, fighter) * 2u);
    uint32_t address = hd_r24(m, states + hd_r8(m, fighter + FT_STATE) * 3u);
    state_function *run = reconstructed(address);
    if (run) {
        run(m, fighter);
        return;
    }
    if (address == 0x0FA5A8) {
        state_carried(m, fighter, left_in_y);
        return;
    }
    if (address == 0x20E4EB) {
        piccolo_state_ba(m, fighter, left_in_y);
        return;
    }
    if (address == 0x20E56F)
        piccolo_state_d3(m, fighter, left_in_y);
    /* Aucune autre adresse dans les tables du jeu : test_every_state_and_object_is_reconstructed. */
}
