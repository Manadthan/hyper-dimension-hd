/* Pilote sonore du jeu, exécuté par le SPC700 : reconstruction du programme que le S-CPU envoie en $0800-$19BB. Seize pistes : 0 à 7 pour
 * la musique, 8 à 15 pour les effets ; la piste n + 8 prend la voix n du générateur à la piste n. Les noms sont des noms de travail. */
#ifndef HD_DRIVER_H
#define HD_DRIVER_H

#include "apu.h"

enum { MUSIC_TRACKS = 8, TRACKS = 16 };

/* Variables communes (page 0). */
enum {
    D_COUNT = 0x0C,            /* passages restants, pendant la recherche de la note suivante ; puis partie basse d'une hauteur */
    D_LAST = 0x0D,             /* la note suivante est loin : relâcher plus tôt ; puis partie haute d'une hauteur */
    D_PORTS = 0x10,            /* quatre octets reçus */
    D_ORDER = 0x14, D_EFFECT = 0x15,               /* derniers ordre et effet, rendus au S-CPU */
    D_EFFECT_LATER = 0x18,     /* effet arrivé avec une voix */
    D_CONTROL = 0x19,
    D_CODE = 0x1A,             /* dernier octet lu dans la piste */
    D_TICKS = 0x1B,            /* périodes de 2 ms écoulées */
    D_CLOCK = 0x1E,            /* fraction de pas des réglages généraux */
    D_STEPS = 0x20,            /* pas de musique à avancer */
    D_DIRECTORY = 0x21, D_INSTRUMENTS = 0x22, D_SONGS = 0x24, D_EFFECTS = 0x26,
    D_TRACK = 0x28, D_VOICE = 0x29,                /* piste en cours, et numéro de voix × 16 */
    D_CURSOR = 0x2A,           /* lecture de la piste */
    D_KEYS_ON = 0x2D, D_KEYS_OFF = 0x2E,
    D_VOLUME_NEW = 0x2F, D_PITCH_NEW, D_KEY_ON, D_KEY_OFF,                       /* à envoyer pour la piste en cours */
    D_OFF_ALL = 0x33, D_VOLUME_ALL = 0x34,         /* voix de la musique à éteindre, dont le volume est à refaire */
    D_VOLUMES = 0x35, D_PITCHES = 0x37, D_INSTRUMENTS_NEW = 0x39,                /* mots : un bit par piste, la première en haut */
    D_NEW_PATTERN = 0x3B, D_EFFECT_VOICES = 0x3C,
    D_PATTERN = 0x3D, D_REPEATS = 0x3F, D_STARTED = 0x40, D_DRUMS = 0x41,
    D_VOLUME = 0x42,           /* volume général : fraction, valeur */
    D_TRANSPOSE = 0x44, D_TEMPO = 0x47, D_TEMPO_USED = 0x48, D_MONO = 0x49, D_PAUSED = 0x4A,
    D_NOISE_VOICES = 0x4B, D_NOISE = 0x4C,
    D_VOLUME_TIME = 0x4D, D_VOLUME_TO, D_VOLUME_STEP,
    D_FADE = 0x51, D_FADE_KIND = 0x52,             /* 0 : aucun ; 1 : montée ; 2 : descente puis pause ; 3 : descente */
    D_ECHO_WAIT = 0x55, D_ECHO_START = 0x56,       /* attentes avant de rallumer l'écho, puis son volume */
    D_ECHO_VOLUME = 0x57, D_ECHO_DELAY = 0x5A, D_ECHO_FEEDBACK, D_ECHO_FILTER, D_ECHO_VOICES, D_ECHO_BUFFER,
    D_ECHO_TIME = 0x5F, D_ECHO_TO = 0x60, D_ECHO_STEP = 0x61,
    D_HALF = 0x0180,           /* double tempo et demi-volume, ordre $91 */
    D_TEMPO_SHIFT = 0x06A0
};

/* Variables par piste : adresse + numéro de la piste. */
enum {
    T_BUSY = 0x63,             /* piste de musique dont la voix sert à un effet */
    T_PHASE = 0x73, T_LEFT = 0x83, T_GATE_LEFT = 0x93, T_GLIDE_WAIT = 0xA3, T_GLIDE_TIME = 0xB3, T_VOLUME_TIME = 0xC3, T_WAVE = 0xD3,
    T_STATE = 0x0200,          /* 0 : libre ; 1 : joue ; 2 : à arrêter ; 3 : commence */
    T_NUMBER = 0x0210,         /* morceau ou effet joué */
    T_CURSOR = 0x0220, T_RETURN = 0x0240, T_LOOP = 0x0260,                       /* octets bas ; octets hauts $10 plus loin */
    T_LOOPS = 0x0280, T_TIED = 0x0290, T_SLUR = 0x02A0, T_TEMPO = 0x02B0, T_TEMPO_LOW = 0x02C0,
    T_LENGTH = 0x02D0, T_GATE = 0x02E0, T_VELOCITY = 0x02F0,
    T_PITCH_LOW = 0x0300, T_PITCH = 0x0310, T_GLIDE_LOW = 0x0320, T_GLIDE = 0x0330, T_TUNING = 0x0340, T_RATE = 0x0350,
    T_INSTRUMENT = 0x0370, T_SAMPLE = 0x0380, T_ADSR_1 = 0x0390, T_ADSR_2 = 0x03A0, T_GAIN = 0x03B0,
    T_SCALE_LOW = 0x03C0, T_SCALE = 0x03D0, T_VOLUME_LOW = 0x03E0, T_VOLUME = 0x03F0,
    T_TRANSPOSE = 0x0400, T_UNUSED_1 = 0x0410, T_PAN_LOW = 0x0420, T_PAN = 0x0430,
    T_GLIDE_TO = 0x0440, T_GLIDE_STEP = 0x0450, T_VOLUME_TO = 0x0470, T_VOLUME_STEP = 0x0480,
    T_SLIDE = 0x04A0, T_SLIDE_WAIT = 0x04B0, T_SLIDE_TIME = 0x04C0, T_SLIDE_BY = 0x04D0,
    T_WAVE_KIND = 0x04E0, T_WAVE_WAIT = 0x04F0, T_WAVE_WAITED = 0x0500, T_WAVE_SPEED = 0x0510,
    T_DEPTH_LOW = 0x0520, T_DEPTH = 0x0530, T_DEPTH_FULL = 0x0540, T_DEPTH_TIME = 0x0550, T_DEPTH_DONE = 0x0560, T_DEPTH_STEP = 0x0570,
    T_VIBRATO = 0x0590, T_TREMOLO = 0x05A0,
    T_PAN_TIME = 0x05B0, T_PAN_TO = 0x05C0, T_PAN_STEP = 0x05D0, T_TEMPO_TIME = 0x05F0, T_TEMPO_TO = 0x0600, T_TEMPO_STEP = 0x0610,
    T_MUTED = 0x0630, T_PLAYED = 0x0640, T_UNUSED_2 = 0x0650, T_NOISE = 0x0660, T_ENVELOPE = 0x0670, T_ENVELOPE_2 = 0x0680, T_DIRECT = 0x0690
};
enum { HIGH = 0x10 };          /* des tableaux de mots, dont les octets hauts suivent les seize octets bas */
enum { TRACK_FREE, TRACK_PLAYS, TRACK_STOPS, TRACK_STARTS };

static inline uint8_t track_bit(uint8_t x) { return (uint8_t)(1 << (x & 7)); } /* table $0F2F */
static inline uint8_t high_of(int a, int b) { return (uint8_t)(a * b >> 8); }

/* driver.c : départ, boucle, ordres et réceptions */
void driver_start(hd_apu *a);
void driver_turn(hd_apu *a);               /* un tour de la boucle, sans fin dans l'original */

/* Le même tour, coupé là où le pilote regarde les ports : entre deux pistes, et à chaque octet qu'il attend. Rend la main après chaque
 * morceau ; faux quand le tour est fini. Le S-CPU, qui appelle, peut ainsi avancer pendant une attente. */
bool driver_step(hd_apu *a);

void orders_read(hd_apu *a);
void answers_write(hd_apu *a);
void order_run(hd_apu *a, uint8_t order);
void speech_check(hd_apu *a);
void memory_clear(hd_apu *a);

/* Réceptions. _begin annonce, puis _step fait un essai ; faux quand tout est reçu. _wait : sans l'annonce, pour le programme de démarrage. */
void blocks_receive(hd_apu *a);
void blocks_wait(hd_apu *a);
bool blocks_step(hd_apu *a, uint32_t pause);
bool blocks_expected(const hd_apu *a);     /* un envoi est en cours, ou annoncé */
bool speech_expected(const hd_apu *a);     /* de même pour une voix */
void speech_receive(hd_apu *a, bool stop); /* un morceau de voix */

/* tracks.c : partitions. Certaines routines changent de piste : elles rendent celle que l'original laisse dans X. */
uint8_t track_byte(hd_apu *a);
void song_start(hd_apu *a, uint8_t song);
uint8_t pattern_next(hd_apu *a);
void song_stop(hd_apu *a);
void effect_start(hd_apu *a, uint8_t effect);
void effects_stop(hd_apu *a);
void effect_stop(hd_apu *a);
void track_start(hd_apu *a, uint8_t x, uint16_t at);
void track_defaults(hd_apu *a, uint8_t x);
void music_defaults(hd_apu *a, uint8_t x);
uint8_t track_play(hd_apu *a, uint8_t x);
uint8_t track_steps(hd_apu *a, uint8_t x);
uint8_t track_read(hd_apu *a, uint8_t x);
uint8_t track_command(hd_apu *a, uint8_t x, uint8_t code);
void instrument_set(hd_apu *a, uint8_t x, uint8_t instrument);
uint16_t step_to(uint8_t from, uint8_t to, uint8_t time);
uint8_t glide_to(hd_apu *a, uint8_t x, uint8_t note, uint8_t time);

/* channels.c : hauteurs, volumes, écho */
void track_glides(hd_apu *a, uint8_t x);
void track_waves(hd_apu *a, uint8_t x);
void track_glide_between(hd_apu *a, uint8_t x);
uint16_t part_of(uint16_t step, uint8_t phase);
void general_step(hd_apu *a);
void general_glides(hd_apu *a);
void fade_step(hd_apu *a);
void track_noise(hd_apu *a, uint8_t x);
void track_marks(hd_apu *a, uint8_t x);
void voices_send(hd_apu *a);
void pitch_compute(hd_apu *a, uint8_t x);
void volume_send(hd_apu *a, uint8_t x);
void echo_prepare(hd_apu *a, uint8_t delay);
void echo_voices_send(hd_apu *a);
void echo_filter_send(hd_apu *a, uint8_t filter);
void echo_off(hd_apu *a);
void echo_volume_set(hd_apu *a);

#endif
