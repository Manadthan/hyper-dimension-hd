#include "fight_start.h"
#include "animation.h"
#include "display.h"
#include "entries.h"
#include "fighter.h"
#include "game.h"
#include "graphics.h"
#include "objects.h"
#include "sound.h"
#include "stage.h"
#include "walk.h"

/* $01:8280 — S-CPU. */
void objects_clear(hd_machine *m)
{
    for (uint16_t object = OBJECTS; object < OBJECTS_END; object += OBJECT_SIZE)
        hd_w8(m, object, 0);
}

/* $0D:ECC9 — S-CPU. Oublie les manettes : boutons courants, et leur passé sur $01E0 octets par liste. */
void inputs_clear(hd_machine *m)
{
    hd_w16(m, 0x600C, 0);
    hd_w16(m, 0x600E, 0);
    for (uint32_t i = FT_NEW_RAW; i < FT_WORK_0; i += 2) {
        hd_w16(m, PLAYER_1 + i, 0);
        hd_w16(m, PLAYER_2 + i, 0);
    }
    for (uint32_t i = 0; i < 4 * 0x1E0; i += 2)
        hd_w16(m, 0x6010 + i, 0);
}

/* $01:82A3 — S-CPU. Palettes des deux combattants : 16 par personnage, choisies par le décor (table $01:8304). La suivante
 * pour le joueur 2 si c'est le même personnage. */
void fighters_palettes_load(hd_machine *m)
{
    int light = hd_r8(m, 0x018304 + (uint32_t)hd_r8(m, G_STAGE)) & 15;
    int first = hd_r8(m, PLAYER_1) * 16 + 0x40 + light, second = hd_r8(m, PLAYER_2) * 16 + 0x40 + light;
    hd_w16(m, PLAYER_1 + FT_PALETTE, first);
    fighter_palette_load(m, PLAYER_1, (uint16_t)first);
    second += second == first;
    hd_w16(m, PLAYER_2 + FT_PALETTE, second);
    fighter_palette_load(m, PLAYER_2, (uint16_t)second);
}

/* $01:89FB — S-CPU. Palette commune aux effets. */
void shared_palette_load(hd_machine *m, uint16_t number)
{
    palette_load(m, number, 0x160);
    hd_set8(m, G_TRANSFERS, 0x80);
}

/* $0D:E0BF — S-CPU. Décor de départ : celui de la suite choisie (table $0D:E11F). Si $1B88 interdit les changements de décor,
 * hors histoire et tournoi, G_CIRCUIT est directement le numéro du décor. La démonstration tire au sort ses combattants et sa
 * suite. */
void circuit_start(hd_machine *m)
{
    int type = hd_r8(m, G_GAME_TYPE);
    if (hd_r8(m, G_DEMO)) {
        int random = hd_r8(m, 0x62);
        hd_w8(m, PLAYER_1, hd_r8(m, 0x0DE148 + ((uint32_t)random & 15)));
        hd_w8(m, PLAYER_2, hd_r8(m, 0x0DE148 + (hd_r8(m, 0x63) & 15u)));
        hd_w8(m, G_CIRCUIT, hd_r8(m, 0x0DE138 + (uint32_t)(random >> 4)));
    } else if (type != 0 && type != 2 && hd_r8(m, 0x1B88)) {
        stage_set(m, hd_r8(m, G_CIRCUIT));
        return;
    }
    if (hd_r8(m, G_CIRCUIT) >= 25)
        hd_w8(m, G_CIRCUIT, 0);
    stage_set(m, hd_r8(m, 0x0DE11F + (uint32_t)hd_r8(m, G_CIRCUIT)));
}

static void set_ki(hd_machine *m, uint16_t fighter, int ki)
{
    hd_w16(m, fighter + FT_KI_MAX, ki);
    hd_w16(m, fighter + FT_KI, ki);
    hd_w16(m, fighter + FT_KI_SHOWN, ki);
}

/* $01:8112 — S-CPU. Ki et bonus d'attaque et de défense : réglés par les joueurs, ou par la table $01:81C2 pour chacun des
 * combats de l'histoire, ou fixes en démonstration. La défense propre au personnage s'ajoute. */
void fighter_stats_init(hd_machine *m, uint16_t fighter)
{
    bool second = fighter != PLAYER_1;
    int attack = 0, defense = 0, ki = 999;
    if (hd_r8(m, G_DEMO)) {
        hd_w8(m, fighter + FT_LEVEL, 3);
        hd_set8(m, fighter + FT_FLAGS_26, 0x10);
        hd_w16(m, 0x30E2, 2400);                   /* durée, en trames */
    } else if (hd_r8(m, G_GAME_TYPE)) {
        uint32_t settings = second ? 0x1ACF : 0x1AC9;
        attack = hd_r8(m, settings + 2);
        defense = hd_r8(m, settings + 4);
        ki = hd_r8(m, I_FLAGS) & 0x20 ? 80 : hd_r16(m, settings);
    } else {
        uint32_t entry = 0x0181C2 + (uint8_t)(hd_r8(m, 0x1B28) * 8 + (second ? 4 : 0));
        attack = hd_r8(m, entry);
        defense = hd_r8(m, entry + 1);
        ki = hd_r16(m, entry + 2);
        hd_w8(m, fighter + FT_LEVEL, hd_r8(m, 0x018242 + (uint32_t)hd_r16(m, 0x1B28)));
    }
    hd_w8(m, fighter + FT_ATTACK_BONUS, attack);
    hd_w8(m, fighter + FT_DEFENSE_BONUS, defense + fighter_speed(m, fighter, 0));
    set_ki(m, fighter, ki);
}

/* $01:8004 — S-CPU. Remet un combattant à neuf : état d'attente, place de départ, adresses de ses animations et images. */
void fighter_init(hd_machine *m, uint16_t fighter, uint8_t character)
{
    static const uint8_t BYTES[] = {
        0x01, 0x0A, 0x0B, 0x0C, 0x0D, 0x12, 0x14, 0x16, 0x25, 0x27, 0x28, 0x97, 0x66, 0x67, 0x94, 0x95, 0x6C, 0x6D, 0x6E,
        0x6F, 0x96, 0x7A, 0x31, 0x32, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5C, 0x35, 0x36
    }, WORDS[] = { 0x44, 0x4A, 0x02, 0x04, 0x0E, 0x06, 0x08, 0x10, 0x7C, 0x7E, 0x8C, 0x8E, 0x88, 0x8A };
    bool flight = hd_r16(m, G_FLIGHT), second = fighter != PLAYER_1;
    int height = flight ? 0xB0 : 0xC8;
    hd_w8(m, fighter, character);
    hd_w8(m, fighter + FT_ANIMATION_SET, character);
    for (unsigned i = 0; i < sizeof BYTES; i++)
        hd_w8(m, fighter + BYTES[i], 0);
    for (unsigned i = 0; i < sizeof WORDS; i++)
        hd_w16(m, fighter + WORDS[i], 0);
    hd_w8(m, fighter + FT_STATE, flight ? 0xF9 : 0xF8);
    hd_w8(m, fighter + FT_FLAGS_26, hd_r8(m, fighter + FT_FLAGS_26) & 0x10);
    hd_w16(m, fighter + FT_STUN, 0x14);
    hd_w16(m, fighter + FT_SCREEN_Y + 1, height);
    hd_w16(m, fighter + FT_Y_INT, height);
    hd_w16(m, fighter + FT_GRAPHICS, 0xFFFF);
    hd_w16(m, fighter + FT_GRAVITY, fighter_speed(m, fighter, 0x1D));
    fighter_stats_init(m, fighter);

    hd_copy(m, fighter + 0x1Cu, 0x0987F0 + character * 3u, 3);
    hd_copy(m, fighter + FT_ANIMATIONS, 0x0987D2 + character * 3u, 3);
    hd_w8(m, fighter + FT_FACING, second ? 0x40 : 0);
    hd_w8(m, fighter + FT_SPRITE_PALETTE, second ? 0x0A : 0x08);
    hd_w16(m, fighter + FT_SCREEN_X + 1, second ? 0xC0 : 0x40);
    hd_w16(m, fighter + FT_X_INT, second ? 0x140 : 0xC0);
}

/* Deux options du menu, gardées dans les indicateurs du combat. */
static void set_option(hd_machine *m, uint32_t setting, int bit)
{
    if (hd_r8(m, setting))
        hd_set8(m, I_FLAGS, bit);
    else
        hd_clear8(m, I_FLAGS, bit);
}

/* Musique : celle du combat de l'histoire (table $0E:81C3), celle choisie au menu, ou tirée au sort. */
static void music_start(hd_machine *m)
{
    enum { NO_MUSIC = 10 };
    int random = hd_r8(m, 0x62) & 15, track = (random < 9 ? random : random - 8) + 1;
    if (!hd_r8(m, G_DEMO)) {
        if (!hd_r8(m, G_GAME_TYPE))
            track = hd_r8(m, 0x0E81C3 + (uint32_t)hd_r16(m, 0x1B28));
        else if (hd_r8(m, 0x1AD7))
            track = hd_r8(m, 0x1AD7);
        if (track == NO_MUSIC && hd_r8(m, G_GAME_TYPE))
            return;
    }
    hd_w8(m, 0x30B8, track);
    music_samples_load(m, (uint8_t)track);
    music_load(m, (uint8_t)track);
    music_play(m, 1);
}

/* $0E:8004 — S-CPU. Prépare un combat, affichage éteint. L'original finit par une boucle sans fin en $0E:8215, qui tire des
 * nombres au hasard : le combat avance ensuite dans l'interruption d'affichage. */
void fight_start(hd_machine *m)
{
    circuit_start(m);
    hd_clear8(m, I_FLAGS, hd_r8(m, 0x33) == 1 ? 0xDF : 0xFF);
    set_option(m, 0x1B86, 0x10);
    set_option(m, 0x1B88, 0x08);
    for (int i = 0; i < 2; i++) {
        uint16_t fighter = i ? PLAYER_2 : PLAYER_1;
        fighter_init(m, fighter, hd_r8(m, fighter));
        animation_step(m, fighter);
    }
    objects_clear(m);
    hd_w16(m, G_CAMERA_X_REST, 0);
    hd_w16(m, G_SHAKE, 0);
    hd_w16(m, 0x0585, 0);
    inputs_clear(m);
    hd_w8(m, G_CAMERA_X, 0);
    hd_w8(m, G_CAMERA_Y, 0);
    hd_w16(m, G_CAMERA_X_INT, 0x80);
    hd_w16(m, G_CAMERA_Y_INT, 0);
    hd_w16(m, G_BRIGHTNESS, 0x2A30);
    hd_w8(m, I_PAUSE, 0);
    hd_w8(m, 0x30B3, 0);
    hd_set8(m, I_SOUND, 0x80);
    for (uint32_t i = 0; i < 3; i++) {             /* trames accordées aux manipulations : deux valeurs par réglage */
        hd_w16(m, 0x6000 + 4 * i, 12 << i);
        hd_w16(m, 0x6002 + 4 * i, 12 << i);
    }
    hd_w8(m, P_HDMA, 0);
    hd_w8(m, 0x050A, 0);

    fighter_extra_restore(m, PLAYER_1);
    fighter_extra_restore(m, PLAYER_2);
    vram_queue_flush(m);
    fighter_extra_graphics_load(m, PLAYER_1, 0x34, 0x6B00);
    shared_palette_load(m, 0xE3);
    vram_queue_flush(m);
    fighter_graphics_load(m, PLAYER_1);
    fighter_graphics_load(m, PLAYER_2);
    vram_queue_flush(m);
    fighter_extra_graphics_load(m, PLAYER_1, 0x30, 0x6500);
    fighter_extra_graphics_load(m, PLAYER_2, 0x31, 0x7500);
    palette_load(m, 0x22, 0x140);
    for (uint32_t i = 0; i < 0x100; i += 2)
        hd_w16(m, G_PALETTES + i, 0);
    fighters_palettes_load(m);
    hd_set8(m, G_TRANSFERS, 0x80);
    object_spawn_on_screen(m, 0);
    hd_w8(m, P_OBJSEL, 3);
    hd_w8(m, 0x0506, 0x0F);
    hd_w8(m, P_SETINI, 0);

    sound_bank_load(m, 1);
    sound_bank_load(m, 3);
    hd_w8(m, 0x066F, 0xFF);
    sound_restart(m);
    music_start(m);
    fighter_sounds_load(m, PLAYER_1);
    fighter_sounds_load(m, PLAYER_2);
    voice_stop(m);
    hd_clear8(m, G_MODE, 0x80);
    hd_w8(m, 0x36, hd_r8(m, G_MODE));
    vram_queue_flush(m);
    nmi_enable(m);
}
