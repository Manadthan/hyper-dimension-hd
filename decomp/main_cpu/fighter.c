#include "fighter.h"
#include "entries.h"
#include "game.h"

/* $0D:D7DB — S-CPU. L'autre combattant. */
uint16_t fighter_opponent(uint16_t fighter)
{
    return fighter ^ (PLAYER_1 ^ PLAYER_2);
}

/* $0D:D7B1 — S-CPU. */
void fighter_stop_speed(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_SPEED_X, 0);
    hd_w16(m, fighter + FT_SPEED_Y, 0);
}

/* $0D:D7A0 — S-CPU. Annule vitesses et recul. */
void fighter_stop(hd_machine *m, uint16_t fighter)
{
    fighter_stop_speed(m, fighter);
    hd_w16(m, fighter + FT_RECOIL_X, 0);
    hd_w16(m, fighter + FT_RECOIL_Y, 0);
    hd_w16(m, fighter + FT_RECOIL_X_TIME, 0);
    hd_w16(m, fighter + FT_RECOIL_Y_TIME, 0);
}

/* $0D:D78A — S-CPU. Toutes les 16 trames, la jauge d'étourdissement regagne 1 jusqu'à 20. */
void stun_gauge_recover(hd_machine *m, uint16_t fighter)
{
    int stun = hd_r16(m, fighter + FT_STUN);
    if (!(hd_r8(m, G_FRAME) & 15) && (uint16_t)(stun + 1) <= 20)
        hd_w16(m, fighter + FT_STUN, stun + 1);
}

/* $01:8316 — S-CPU. Palette d'un combattant, en deux exemplaires sauf en mode combat, et demande de transfert. */
void fighter_palette_load(hd_machine *m, uint16_t fighter, uint16_t number)
{
    uint16_t to = fighter == PLAYER_1 ? 0x100 : 0x120;
    if ((hd_r8(m, G_MODE) & 0x3F) != 1)
        palette_load(m, number, to);
    palette_load(m, number, (uint16_t)(to + 0x80));
    hd_w16(m, 0x9D, 0x200);
    hd_w16(m, 0x9B, 0x80);
    hd_w16(m, 0x9F, 0x100);
    hd_set8(m, G_TRANSFERS, 0x40);
}

/* $01:8563 — S-CPU. Efface le bit 6 de +$28, sauf dans les états où l'on subit un coup. */
static void clear_hit_flag(hd_machine *m, uint16_t fighter, uint8_t flight)
{
    int state = hd_r8(m, fighter + FT_STATE);
    bool kept = flight ? (state >= 0x74 && state < 0x78) || state == 0x84
                                   : (state >= 0x13 && state < 0x21) || state == 0x40 || state == 0x42 || state == 0x43;
    if (!kept)
        hd_clear8(m, fighter + FT_FLAGS_28, 0x40);
}

/* $01:8518 — S-CPU. Change l'état : phase et minuteries à zéro, attaque et enchaînement annulés. */
void fighter_set_state(hd_machine *m, uint16_t fighter, uint8_t state)
{
    fighter_set_state_in(m, fighter, state, hd_r8(m, G_FLIGHT));
}

void fighter_set_state_in(hd_machine *m, uint16_t fighter, uint8_t state, uint8_t flight)
{
    hd_add8(m, fighter + FT_STATE_COUNT, 1);
    hd_w8(m, fighter + FT_STATE, state);
    if (state != 0x1E && state != 0x30)
        hd_w8(m, fighter + FT_JUGGLES, 0);
    hd_w8(m, fighter + FT_HOVER_TIME, 0);
    hd_w8(m, fighter + FT_FLAGS_26, (hd_r8(m, fighter + FT_FLAGS_26) & ~0x22) | 4);
    hd_clear8(m, fighter + FT_FLAGS_27, 0x21);
    hd_clear8(m, fighter + FT_FLAGS_28, 0x18);
    hd_w16(m, fighter + FT_LATE_CHARGE, 0);
    hd_w16(m, fighter + FT_SOUNDS_DONE, 0);                 /* effets et sons déjà joués par l'animation */
    hd_w16(m, fighter + FT_OBJECTS_DONE, 0);
    clear_hit_flag(m, fighter, flight);
    hd_clear8(m, fighter + FT_FLAGS_25, 0x80);
    hd_w16(m, fighter + FT_IMAGE_SHOWN, 0xFFFF);
    hd_w16(m, fighter + FT_STATE_TIME, 0);
    hd_w16(m, fighter + FT_PHASE, 0);
    hd_w16(m, fighter + FT_FRAME_TIME, 0);
}

/* $0D:C455 — S-CPU. Vrai si le combattant tourne le dos à l'adversaire, entre les étapes 5 et 16 exclues ; lance alors le
 * demi-tour, sauf si `facing_only` (retenue à l'entrée). */
bool fighter_turn_check(hd_machine *m, uint16_t fighter, bool facing_only)
{
    int step = hd_r8(m, G_FIGHT_STEP) & 0x3F;
    uint16_t x = hd_r16(m, fighter + FT_X_INT), other = hd_r16(m, fighter_opponent(fighter) + FT_X_INT);
    if ((step >= 5 && step < 0x11) || x == other)
        return false;
    if (hd_r8(m, fighter + FT_FACING) & 0x40 ? x >= other || (other & 0x8000) : x < other)
        return false;
    if (!facing_only)
        fighter_set_state(m, fighter, hd_r8(m, G_FLIGHT) ? 0x83 : 0x41);
    return true;
}

/* $0D:D8D5 — S-CPU. Dessine un combattant derrière l'autre. */
void fighter_draw_behind(hd_machine *m, uint16_t fighter)
{
    if (fighter == PLAYER_1)
        hd_set8(m, I_FLAGS, 1);
    else
        hd_clear8(m, I_FLAGS, 1);
}

void fighter_draw_front(hd_machine *m, uint16_t fighter)
{
    fighter_draw_behind(m, fighter_opponent(fighter));
}

/* $0D:D8A2 — S-CPU. L'attaque peut toucher et s'enchaîner ; son auteur passe devant. */
void fighter_attack_start(hd_machine *m, uint16_t fighter)
{
    hd_set8(m, fighter + FT_FLAGS_25, 0x80);
    hd_set8(m, fighter + FT_FLAGS_26, 0x20);
    fighter_draw_front(m, fighter);
}

/* $0D:D8E9 — S-CPU. */
void fighter_attack_end(hd_machine *m, uint16_t fighter)
{
    hd_clear8(m, fighter + FT_FLAGS_25, 0x80);
    hd_clear8(m, fighter + FT_FLAGS_26, 0x20);
}

/* $0D:D8FA — S-CPU. */
void fighter_guard_clear(hd_machine *m, uint16_t fighter)
{
    hd_clear8(m, fighter + FT_FLAGS_26, 3);
}

/* $0D:E0A1 — S-CPU. Éteint le rayon d'un combattant, s'il en tient un. */
void fighter_beam_end(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, fighter + FT_FLAGS_27) & 0x20))
        return;
    hd_clear8(m, fighter + FT_FLAGS_27, 0x20);
    hd_set8(m, fighter == PLAYER_1 ? I_BEAM_1 + 1 : I_BEAM_2 + 1, 1);
}

/* $2A:BB9B — S-CPU. Oublie ce que l'ordinateur préparait. */
void fighter_combo_reset(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + 0x53u, 0);
    hd_w8(m, fighter + FT_STATE_COUNT, 0);
    hd_w16(m, fighter + 0x5Cu, 0);
}

/* $0D:DC8B — S-CPU. Vrai si l'attaque en cours a porté et permet un enchaînement (bit 7 du troisième octet du coup). */
bool fighter_can_chain(const hd_machine *m, uint16_t fighter)
{
    uint8_t state = hd_r8(m, fighter + FT_STATE);
    if (state < 0x90 || !(hd_r8(m, fighter + FT_FLAGS_26) & 0x20) || (hd_r8(m, fighter + FT_FLAGS_25) & 0x80))
        return false;
    return hd_r8(m, move_data_find(m, hd_r8(m, fighter), state, hd_r8(m, fighter + FT_PHASE)) + 2) & 0x80;
}

/* $0D:DCFB — S-CPU. Après un contre (bit 1 de +$28), la riposte se perd dès que la direction n'est plus vers l'arrière. */
void fighter_counter_check(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, fighter + FT_FLAGS_28) & 2))
        return;
    int pad = hd_r8(m, fighter + FT_HELD_RAW + 1u) ^ (hd_r8(m, fighter + FT_FACING) ? 3 : 0);
    bool back = hd_r8(m, G_FLIGHT) ? pad & 2 : (pad & 15) == 2 || (pad & 15) == 6;
    if (!back)
        hd_clear8(m, fighter + FT_FLAGS_28, 2);
}

/* $0D:EA5D — S-CPU. Étapes du combat où les manettes sont ignorées. */
bool fight_step_scripted(const hd_machine *m)
{
    int step = hd_r8(m, G_FIGHT_STEP) & 0x3F;
    return step >= 5 && step < 0x16;
}

/* $0D:EA72 — S-CPU. */
void fighters_ki_check(hd_machine *m)
{
    for (int i = 0; i < 2; i++) {
        uint16_t fighter = i ? PLAYER_2 : PLAYER_1;
        if (!hd_r16(m, fighter + FT_KI))
            hd_set8(m, fighter + FT_FLAGS_27, 4);
    }
}

/* $0D:EA89 — S-CPU. Une fois le vaincu à terre (bit 5 de +$28), le vainqueur au repos et les projectiles disparus, tous deux
 * passent à l'état $FB. */
void ko_check(hd_machine *m)
{
    static const uint16_t FIGHTERS[2] = { PLAYER_1, PLAYER_2 };
    int objects = 0;
    for (int i = 0; i < 2; i++) {
        int state = hd_r8(m, FIGHTERS[i] + FT_STATE);
        if (state == 0xFB || state == 0x3E || state == 0x82)
            return;
    }
    for (uint32_t at = OBJECTS; at < OBJECTS_END; at += OBJECT_SIZE)
        objects |= hd_r8(m, at);                   /* les bits de tous les objets sont réunis avant le test */
    if ((objects & 0xC0) == 0xC0)
        return;
    bool alive[2] = { hd_r16(m, PLAYER_1 + FT_KI), hd_r16(m, PLAYER_2 + FT_KI) };
    if (alive[0] && alive[1])
        return;
    for (int i = 0; i < 2; i++) {
        if (alive[i] ? hd_r8(m, FIGHTERS[i] + FT_STATE) != (hd_r8(m, G_FLIGHT) ? 0x60 : 0) : !(hd_r8(m, FIGHTERS[i] + FT_FLAGS_28) & 0x20))
            return;
    }
    fighter_set_state(m, PLAYER_1, 0xFB);
    fighter_set_state(m, PLAYER_2, 0xFB);
}
