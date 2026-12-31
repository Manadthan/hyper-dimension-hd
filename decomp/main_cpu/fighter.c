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
        hd_w8(m, fighter + 0x7Bu, 0);
    hd_w8(m, fighter + FT_HOVER_TIME, 0);
    hd_w8(m, fighter + FT_FLAGS_26, (hd_r8(m, fighter + FT_FLAGS_26) & ~0x22) | 4);
    hd_clear8(m, fighter + FT_FLAGS_27, 0x21);
    hd_clear8(m, fighter + FT_FLAGS_28, 0x18);
    hd_w16(m, fighter + 0x94u, 0);
    hd_w16(m, fighter + 0x6Cu, 0);                 /* effets et sons déjà joués par l'animation */
    hd_w16(m, fighter + 0x6Eu, 0);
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
