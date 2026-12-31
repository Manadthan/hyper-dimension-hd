#include "sound.h"
#include "game.h"

enum { MUSIC_QUEUE = 0xC7, EFFECT_QUEUE = 0xCB, QUEUE_SIZE = 4, EMPTY = 0xFF };

/* Première place libre d'une file ; pleine, elle perd sa plus ancienne demande, ou la deuxième si `keep_first`. */
static void queue_push(hd_machine *m, uint32_t queue, uint8_t value, bool keep_first)
{
    uint32_t at = 0;
    while (at < QUEUE_SIZE && hd_r8(m, queue + at) != EMPTY)
        at++;
    if (at == QUEUE_SIZE) {
        for (at = keep_first; at < QUEUE_SIZE - 1; at++)
            hd_w8(m, queue + at, hd_r8(m, queue + at + 1));
    }
    hd_w8(m, queue + at, value);
}

/* $00:DE31 — S-CPU. Demande un bruitage. Le bruitage $B6 n'est jamais retiré de la tête de la file. */
void sound_effect_queue(hd_machine *m, uint8_t sound)
{
    queue_push(m, EFFECT_QUEUE, sound, hd_r8(m, EFFECT_QUEUE) == 0xB6);
}

/* $00:DE6F — S-CPU. */
void music_queue(hd_machine *m, uint8_t command)
{
    queue_push(m, MUSIC_QUEUE, command, false);
}

/* $00:DE5A — S-CPU. Sous $80, la table $00:DCE8 donne la commande ; le bit 6 est transmis tel quel. */
void music_play(hd_machine *m, uint8_t music)
{
    music_queue(m, music >= 0x80 ? music : (uint8_t)((music & 0x40) | hd_r8(m, 0x00DCE8 + (music & 0x3Fu))));
}

/* $00:DB61 — S-CPU. Prépare la lecture d'une voix, table $00:DB98 : envoyée par morceaux au processeur sonore. */
void voice_start(hd_machine *m, uint8_t voice)
{
    uint32_t entry = 0x00DB98 + voice * 3u;
    hd_w8(m, 0x0678, 0x36);
    hd_w8(m, 0x067A, 0x4B);
    hd_w16(m, 0xD7, hd_r16(m, entry));
    hd_w8(m, 0xD9, hd_r8(m, entry + 2));
    hd_w16(m, 0x0674, 0x3700);
    hd_w16(m, 0x067B, 0);
    hd_w16(m, 0x067D, 0x0100);
    hd_w8(m, 0x0671, 1);
}

/* $0D:D82E — S-CPU. Bruitage d'un combattant : le joueur 2 emploie d'autres numéros, table $0D:D852. */
void fighter_sound(hd_machine *m, uint16_t fighter, uint8_t sound)
{
    hd_w8(m, 0xE0, sound);
    sound_effect_queue(m, (uint8_t)(fighter == PLAYER_1 ? sound : sound + hd_r8(m, 0x0DD852 + sound)));
}

/* $00:DE9F — S-CPU. Joue une voix ; si une autre est en cours, un bruitage, sauf dans l'état $3E ($82 en vol) et pour
 * les personnages 6 et 9. */
void voice_play(hd_machine *m, uint16_t fighter, uint8_t voice)
{
    int playing = hd_r8(m, 0x0671), character = hd_r8(m, fighter);
    if (playing == 0 || playing == 0xFF)
        voice_start(m, voice);
    else if (hd_r8(m, fighter + FT_STATE) != (hd_r8(m, G_FLIGHT) ? 0x82 : 0x3E) && character != 6 && character != 9)
        fighter_sound(m, fighter, 0x32);
}
