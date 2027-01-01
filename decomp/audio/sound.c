#include "sound.h"
#include "game.h"

#include <stddef.h>

enum { MUSIC_QUEUE = 0xC7, EFFECT_QUEUE = 0xCB, QUEUE_SIZE = 4, EMPTY = 0xFF };

/* Variables du dialogue. */
enum {
    SENT = 0xCF,               /* ordre en cours d'envoi */
    ARGUMENT_1 = 0xD1,
    ARGUMENT_2 = 0xD2,
    EFFECT_RANK = 0xD3,        /* un bruitage n'en interrompt un autre que si son rang n'est pas inférieur */
    EFFECT_SENT = 0xD4,
    EFFECT_RANK_SENT = 0xD5,
    COMMAND_SENT = 0xD6,       /* ordre dont l'accusé de réception est attendu, ou 0 */
    MUSIC_LAST = 0x066F,
    EFFECT_LAST = 0x0670
};

/* Voix, envoyées par morceaux pendant qu'elles jouent. */
enum {
    VOICE_FROM = 0xD7,         /* 24 bits : suite des données */
    VOICE_STATE = 0x0671,      /* 0 : aucune ; 1 à 5 : début ; 6 : en cours ; $FF : tout est envoyé */
    VOICE_LEFT = 0x0672,       /* octets restants du bloc en cours */
    VOICE_BUFFER = 0x0674,     /* adresse de départ dans la mémoire du processeur sonore */
    VOICE_TO = 0x0676,
    VOICE_SOUND = 0x0678,      /* bruitage qui joue le tampon, et son rang */
    VOICE_RANK = 0x0679,
    VOICE_RATE = 0x067A,       /* octets consommés par trame */
    VOICE_FILLED = 0x067B,
    VOICE_NEEDED = 0x067D,
    VOICE_COUNTER = 0x067F,
    VOICE_ERROR = 0x0680,
    VOICE_PART = 0x50,
    VOICE_TRIES = 0x400
};

/* --- Files d'attente */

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

/* $00:DF40 — S-CPU. Ordre $83, donné aussi au dernier K.-O. : le volume descend, puis pause (fade_step, dans channels.c). */
void music_fade(hd_machine *m)
{
    music_queue(m, 0x83);
}

/* $00:DB61 — S-CPU. Prépare la lecture d'une voix, table $00:DB98 : envoyée par morceaux au processeur sonore. */
void voice_start(hd_machine *m, uint8_t voice)
{
    uint32_t entry = 0x00DB98 + voice * 3u;
    hd_w8(m, VOICE_SOUND, 0x36);
    hd_w8(m, VOICE_RATE, 0x4B);
    hd_w16(m, VOICE_FROM, hd_r16(m, entry));
    hd_w8(m, VOICE_FROM + 2, hd_r8(m, entry + 2));
    hd_w16(m, VOICE_BUFFER, 0x3700);
    hd_w16(m, VOICE_FILLED, 0);
    hd_w16(m, VOICE_NEEDED, 0x0100);
    hd_w8(m, VOICE_STATE, 1);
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
    int playing = hd_r8(m, VOICE_STATE), character = hd_r8(m, fighter);
    if (playing == 0 || playing == 0xFF)
        voice_start(m, voice);
    else if (hd_r8(m, fighter + FT_STATE) != (hd_r8(m, G_FLIGHT) ? 0x82 : 0x3E) && character != 6 && character != 9)
        fighter_sound(m, fighter, 0x32);
}

/* $00:DDAA — S-CPU. Rien en cours, rien en attente : quatre musiques et quatre bruitages. */
void sound_queues_clear(hd_machine *m)
{
    hd_w16(m, 0x066F, 0xFFFF);
    for (uint32_t i = 0; i < 8; i++)
        hd_w8(m, 0xC7 + i, 0xFF);
}

/* --- Dialogue */

static void port_write(hd_machine *m, unsigned port, uint8_t value)
{
    m->hardware->write(m, (uint16_t)(0x2140 + port), value);
}

/* Le processeur sonore peut changer un port pendant sa lecture : deux lectures de suite doivent s'accorder. */
static uint8_t port_read(hd_machine *m, unsigned port)
{
    uint16_t reg = (uint16_t)(0x2140 + port);
    uint8_t value;
    do {
        value = m->hardware->read(m, reg);
    } while (value != m->hardware->read(m, reg));
    return value;
}

static void port_wait(hd_machine *m, unsigned port, uint8_t value)
{
    while (port_read(m, port) != value) {
    }
}

/* $00:D85D — S-CPU. Fait taire la musique et les bruitages. */
void sound_reset(hd_machine *m)
{
    do {
        port_wait(m, 3, 0);
        port_write(m, 0, 0x80);
        port_write(m, 1, 0x80);
    } while (m->hardware->read(m, 0x2141) != 0x80 || m->hardware->read(m, 0x2142) != 0x80);
    hd_w8(m, COMMAND_SENT, 0);
    hd_w8(m, EFFECT_RANK_SENT, 0);
}

static void arguments_send(hd_machine *m)
{
    port_wait(m, 3, 0);
    port_write(m, 2, hd_r8(m, ARGUMENT_1));
    port_write(m, 3, hd_r8(m, ARGUMENT_2));
}

/* $00:D879 — S-CPU. Envoie un bruitage, sauf si un autre de rang supérieur vient d'être remplacé côté sonore. */
void sound_effect_send(hd_machine *m, uint8_t sound)
{
    hd_w8(m, SENT, sound);
    if (hd_r8(m, EFFECT_RANK) < hd_r8(m, EFFECT_RANK_SENT) && port_read(m, 1) != hd_r8(m, EFFECT_SENT))
        return;
    arguments_send(m);
    port_write(m, 1, sound);
    hd_w8(m, EFFECT_SENT, sound);
    hd_w8(m, EFFECT_RANK_SENT, hd_r8(m, EFFECT_RANK));
}

/* $00:D8AF — S-CPU. Envoie un ordre, une fois le précédent reçu. */
void sound_command_send(hd_machine *m, uint8_t command)
{
    int before = hd_r8(m, COMMAND_SENT);
    hd_w8(m, SENT, command);
    if (before)
        port_wait(m, 2, (uint8_t)before);
    arguments_send(m);
    port_write(m, 0, command);
    hd_w8(m, COMMAND_SENT, command);
}

/* $00:D8DF — S-CPU. */
void sound_command_wait(hd_machine *m, uint8_t command)
{
    sound_command_send(m, command);
    port_wait(m, 2, command);
    hd_w8(m, COMMAND_SENT, 0);
}

static void queue_pop(hd_machine *m, uint32_t queue)
{
    for (uint32_t i = 0; i < QUEUE_SIZE - 1; i++)
        hd_w8(m, queue + i, hd_r8(m, queue + i + 1));
    hd_w8(m, queue + QUEUE_SIZE - 1, EMPTY);
}

/* $00:DDC3 — S-CPU. Envoie la plus ancienne demande de chaque file. */
void sound_queue_flush(hd_machine *m)
{
    uint8_t music = hd_r8(m, MUSIC_QUEUE), effect = hd_r8(m, EFFECT_QUEUE);
    if (music != EMPTY) {
        if (music < 0x80)
            hd_w8(m, MUSIC_LAST, music);
        sound_command_wait(m, music);
        queue_pop(m, MUSIC_QUEUE);
    }
    if (effect != EMPTY) {
        hd_w8(m, EFFECT_LAST, effect);
        sound_effect_send(m, effect);
        queue_pop(m, EFFECT_QUEUE);
    }
}

/* $00:DDA2 — S-CPU. Silence, et files vidées ($00:DDAA). */
void sound_restart(hd_machine *m)
{
    sound_reset(m);
    voice_stop(m);
    hd_w8(m, MUSIC_LAST, EMPTY);
    hd_w8(m, EFFECT_LAST, EMPTY);
    for (uint32_t i = 0; i < 2 * QUEUE_SIZE; i++)
        hd_w8(m, MUSIC_QUEUE + i, EMPTY);
}

/* --- Chargement de la mémoire sonore */

/* Suite de blocs « taille, adresse, données », finie par une taille nulle. Chaque octet est validé par son rang, renvoyé par
 * le processeur sonore. Avec `to`, cette adresse remplace celle de chaque bloc. */
static void upload(hd_machine *m, uint32_t source, const uint16_t *to)
{
    while (m->hardware->read(m, 0x2140) != 0xAA || m->hardware->read(m, 0x2141) != 0xBB) {
        port_wait(m, 3, 0);
        port_write(m, 0, 0xFF);
    }
    hd_w8(m, COMMAND_SENT, 0);
    hd_w8(m, EFFECT_RANK_SENT, 0);
    uint16_t at = 0;
    uint8_t counter = 0xCC;
    for (;;) {
        uint16_t size = hd_r16(m, source + at), address = to ? *to : hd_r16(m, source + (uint16_t)(at + 2));
        at = (uint16_t)(at + 4);
        port_write(m, 2, (uint8_t)address);
        port_write(m, 3, (uint8_t)(address >> 8));
        port_write(m, 1, size != 0);
        port_write(m, 0, counter);
        port_wait(m, 0, counter);
        if (!size)
            return;
        for (counter = 0; size; size--, counter++) {
            port_write(m, 1, hd_r8(m, source + at++));
            port_write(m, 0, counter);
            port_wait(m, 0, counter);
            if (to && counter % 3)                 /* durée seulement : $00:D9E6 relit le port trois fois par essai, et manque un tour du pilote 2 fois sur 3 */
                hd_spend(m, 1);
        }
        counter = (uint8_t)(counter + 2);
        if (!counter)
            counter = 1;
    }
}

/* $00:D914 — S-CPU. L'original attend l'accusé de réception par une seule lecture. */
void sound_upload(hd_machine *m, uint32_t source)
{
    upload(m, source, NULL);
}

/* $00:D980 — S-CPU. Même envoi, à une adresse choisie par l'appelant. */
void sound_upload_at(hd_machine *m, uint32_t source, uint16_t to)
{
    upload(m, source, &to);
}

/* Les appelants laissent l'adresse envoyée en $0000. */
static uint32_t bank_address(hd_machine *m, uint32_t entry)
{
    hd_copy(m, 0x00, entry, 3);
    return hd_r24(m, 0x00);
}

/* $00:DE13 — S-CPU. Table $00:DC30. */
void sound_bank_load(hd_machine *m, uint8_t number)
{
    sound_upload(m, bank_address(m, 0x00DC30 + number * 3u));
}

/* $00:DE0A — S-CPU. Partition d'une musique, table $00:DCA8. */
void music_load(hd_machine *m, uint8_t music)
{
    sound_bank_load(m, hd_r8(m, 0x00DCA8 + (uint32_t)music));
}

/* $00:98C4 — S-CPU. Second envoi fait pour chaque musique, table $0098D6. Rôle supposé : ses instruments. */
void music_samples_load(hd_machine *m, uint8_t music)
{
    sound_bank_load(m, hd_r8(m, 0x0098D6 + (uint32_t)music));
}

/* $00:98EB — S-CPU. Sons d'un combattant, table $00:DD48 : trois adresses par personnage, la première pour le joueur 1, la
 * deuxième pour le joueur 2, la dernière commune mais placée selon le joueur. */
void fighter_sounds_load(hd_machine *m, uint16_t fighter)
{
    uint32_t entry = 0x00DD48 + hd_r8(m, fighter) * 9u;
    bool second = fighter != PLAYER_1;
    sound_upload(m, bank_address(m, second ? entry + 3 : entry));
    uint16_t to = second ? 0x5600 : 0x4000;
    hd_w16(m, 0x03, to);
    sound_upload_at(m, bank_address(m, entry + 6), to);
}

/* --- Voix */

/* $00:DA00 — S-CPU. */
void voice_stop(hd_machine *m)
{
    hd_w8(m, VOICE_STATE, 0);
}

/* $00:DA04 — S-CPU. Une trame de voix jouée : autant d'octets à fournir. */
void voice_refill(hd_machine *m)
{
    int state = hd_r8(m, VOICE_STATE);
    if (state >= 6 && state < 0x80)
        hd_add16(m, VOICE_NEEDED, hd_r8(m, VOICE_RATE));
}

/* $00:DA1D — S-CPU. Envoie un morceau tant que le tampon est en retard ; à la cinquième trame, lance la lecture. */
void voice_step(hd_machine *m)
{
    int state = hd_r8(m, VOICE_STATE);
    if (state == 0 || state >= 0x80)
        return;
    if (state == 5) {
        hd_w8(m, EFFECT_RANK, hd_r8(m, VOICE_RANK));
        sound_effect_send(m, hd_r8(m, VOICE_SOUND));
    }
    if (state <= 5)
        hd_w8(m, VOICE_STATE, state + 1);
    int filled = hd_r16(m, VOICE_FILLED);
    if (filled >= hd_r16(m, VOICE_NEEDED))
        return;
    hd_w16(m, VOICE_FILLED, filled + VOICE_PART);
    voice_send(m);
}

/* Attend que le port 0 rende le compteur. Contrairement aux autres attentes, celle-ci abandonne : le combat continue. */
static bool counter_returned(hd_machine *m)
{
    for (int i = 0; i < VOICE_TRIES; i++) {
        uint8_t value = m->hardware->read(m, 0x2140);
        if (value == m->hardware->read(m, 0x2140) && value == hd_r8(m, VOICE_COUNTER))
            return true;
    }
    return false;
}

/* Envoie jusqu'à la fin du morceau ou de la voix ; rend 0, ou le rang de l'attente restée sans réponse. */
static int voice_part_send(hd_machine *m)
{
    uint32_t source = hd_r24(m, VOICE_FROM);
    uint16_t at = 0, left = hd_r16(m, VOICE_LEFT);
    bool new_block = hd_r8(m, VOICE_STATE) == 2;
    for (;;) {
        if (new_block) {
            hd_w16(m, VOICE_TO, hd_r16(m, VOICE_BUFFER));
            left = hd_r16(m, source + at);
            hd_w16(m, VOICE_LEFT, left);
            at = (uint16_t)(at + 2);
        }
        if (!left) {
            if (!counter_returned(m))
                return 3;
            hd_add8(m, VOICE_COUNTER, 1);
            hd_w8(m, VOICE_STATE, 0xFF);
            break;
        }
        if (!counter_returned(m))
            return 1;
        hd_add8(m, VOICE_COUNTER, 1);
        port_write(m, 2, hd_r8(m, VOICE_TO));
        port_write(m, 3, hd_r8(m, VOICE_TO + 1));
        port_write(m, 1, hd_r8(m, source + at));
        port_write(m, 0, hd_r8(m, VOICE_COUNTER));
        hd_add16(m, VOICE_TO, 1);
        at++;
        left--;
        new_block = left == 0;
        if (!new_block && at >= VOICE_PART) {
            if (!counter_returned(m))
                return 2;
            hd_add8(m, VOICE_COUNTER, 1);
            hd_w16(m, VOICE_LEFT, left);
            hd_w16(m, VOICE_FROM, hd_r16(m, VOICE_FROM) + at);
            break;
        }
    }
    port_write(m, 3, 0);
    port_write(m, 1, 0);
    port_write(m, 0, hd_r8(m, VOICE_COUNTER));
    return counter_returned(m) ? 0 : 4;
}

/* $00:DA52 — S-CPU. Un morceau de voix : ordre $98 ($99 pour le premier), puis chaque octet avec son adresse. Sans réponse,
 * la voix est abandonnée et le bruitage $B6 demandé. */
void voice_send(hd_machine *m)
{
    hd_w8(m, VOICE_COUNTER, hd_r8(m, VOICE_STATE) == 2 ? 0x99 : 0x98);
    hd_w8(m, COMMAND_SENT, 0);
    sound_command_send(m, hd_r8(m, VOICE_COUNTER));
    hd_w8(m, COMMAND_SENT, 0);
    int error = voice_part_send(m);
    if (error) {
        hd_w8(m, VOICE_ERROR, error);
        sound_effect_queue(m, 0xB6);
        hd_w8(m, VOICE_STATE, 0xFF);
        port_write(m, 3, 0);
        port_write(m, 1, 0);
    }
    port_write(m, 0, 0);
    hd_w8(m, EFFECT_RANK_SENT, 0);
}
