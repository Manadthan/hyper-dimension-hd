/* Du réglage des pistes aux registres du générateur : glissements, vibrato, hauteurs, volumes, fondus et écho. */
#include "driver.h"

enum { PITCHES = 0x0F3F, PITCH_STEPS = 0x0F59, PANS = 0x1101, FILTERS = 0x1443 };

static uint16_t word(const hd_apu *a, unsigned at, uint8_t x) { return (uint16_t)(a->ram[at + x] | a->ram[at + HIGH + x] << 8); }

static void word_set(hd_apu *a, unsigned at, uint8_t x, int value)
{
    a->ram[at + x] = (uint8_t)value;
    a->ram[at + HIGH + x] = (uint8_t)(value >> 8);
}

/* Un pas vers la valeur visée ; exactement elle au dernier. `now` : tableau de mots, octets bas d'abord. */
static void slope_step(hd_apu *a, uint8_t x, unsigned time, unsigned now, unsigned to, unsigned step)
{
    apu_spend(a, COST_SLOPE);
    word_set(a, now, x, --a->ram[time + x] ? word(a, now, x) + word(a, step, x) : a->ram[to + x] << 8);
}

/* $0C12 — SPC700. Volume, panoramique et tempo de la piste. */
void track_glides(hd_apu *a, uint8_t x)
{
    uint8_t *ram = a->ram;
    if (ram[T_VOLUME_TIME + x]) {
        ram[D_VOLUME_NEW] = 1;
        slope_step(a, x, T_VOLUME_TIME, T_VOLUME_LOW, T_VOLUME_TO, T_VOLUME_STEP);
    }
    if (ram[T_PAN_TIME + x]) {
        ram[D_VOLUME_NEW] = 1;
        slope_step(a, x, T_PAN_TIME, T_PAN_LOW, T_PAN_TO, T_PAN_STEP);
    }
    if (ram[T_TEMPO_TIME + x]) {                   /* rangé dans l'autre sens : octet haut d'abord */
        unsigned tempo = (unsigned)ram[T_TEMPO + x] << 8 | ram[T_TEMPO_LOW + x];
        tempo = --ram[T_TEMPO_TIME + x] ? tempo + word(a, T_TEMPO_STEP, x) : (unsigned)ram[T_TEMPO_TO + x] << 8;
        ram[T_TEMPO_LOW + x] = (uint8_t)tempo;
        ram[T_TEMPO + x] = (uint8_t)(tempo >> 8);
        if (x < MUSIC_TRACKS)
            ram[D_TEMPO] = ram[T_TEMPO + x];
    }
}

/* $0CA1 — SPC700. Glissement de hauteur, puis vibrato (1) ou trémolo (2), en triangle, dont la profondeur peut croître. */
void track_waves(hd_apu *a, uint8_t x)
{
    uint8_t *ram = a->ram;
    if (ram[T_GLIDE_WAIT + x]) {
        ram[T_GLIDE_WAIT + x]--;
    } else if (ram[T_GLIDE_TIME + x]) {
        ram[D_PITCH_NEW] = 1;
        if (--ram[T_GLIDE_TIME + x])
            word_set(a, T_GLIDE_LOW, x, word(a, T_GLIDE_LOW, x) + word(a, T_GLIDE_STEP, x));
        else
            word_set(a, T_PITCH_LOW, x, ram[T_GLIDE_TO + x] << 8);
    }
    if (!ram[T_WAVE_KIND + x])
        return;
    apu_spend(a, COST_WAVE);
    if (ram[T_WAVE_WAITED + x] < ram[T_WAVE_WAIT + x]) {
        ram[T_WAVE_WAITED + x]++;
        return;
    }
    if (ram[T_DEPTH_DONE + x] < ram[T_DEPTH_TIME + x]) {
        ram[T_DEPTH_DONE + x]++;
        word_set(a, T_DEPTH_LOW, x, word(a, T_DEPTH_LOW, x) + word(a, T_DEPTH_STEP, x));
    }
    uint8_t phase = ram[T_WAVE + x] = (uint8_t)(ram[T_WAVE + x] + ram[T_WAVE_SPEED + x]);
    if (ram[T_WAVE_KIND + x] == 1) {               /* le bit 7 donnera le signe */
        uint8_t height = (uint8_t)(phase << 2 ^ (phase & 0x40 ? 0xFF : 0));
        ram[T_VIBRATO + x] = high_of(height, ram[T_DEPTH + x]);
        ram[D_PITCH_NEW] = 1;
    } else {
        uint8_t height = (uint8_t)(phase << 1 ^ (phase & 0x80 ? 0xFF : 0));
        ram[T_TREMOLO + x] = (uint8_t)-high_of(height, ram[T_DEPTH + x]);
        ram[D_VOLUME_NEW] = 1;
    }
}

/* $0FE5 — SPC700. Part d'un pas signé, pour la fraction de temps écoulée. */
uint16_t part_of(uint16_t step, uint8_t phase)
{
    uint16_t size = step & 0x8000 ? (uint16_t)-step : step;
    uint16_t part = (uint16_t)(size * phase >> 8);
    return step & 0x8000 ? (uint16_t)-part : part;
}

/* $0D42 — SPC700. Hauteur entre deux pas d'un glissement. */
void track_glide_between(hd_apu *a, uint8_t x)
{
    if (a->ram[T_GLIDE_WAIT + x] || !a->ram[T_GLIDE_TIME + x])
        return;
    apu_spend(a, COST_BETWEEN);
    a->ram[D_PITCH_NEW] = 1;
    word_set(a, T_PITCH_LOW, x, word(a, T_GLIDE_LOW, x) + part_of(word(a, T_GLIDE_STEP, x), a->ram[T_PHASE + x]));
}

/* --- Réglages généraux */

/* $0D66 — SPC700. Un pas tous les huit tours. */
void general_step(hd_apu *a)
{
    unsigned clock = 0x20u * a->ram[D_TICKS] + a->ram[D_CLOCK];
    a->ram[D_CLOCK] = (uint8_t)clock;
    if (!(clock >> 8 & 0xFF) || a->ram[D_PAUSED])
        return;
    general_glides(a);
    fade_step(a);
}

/* $0D85 — SPC700. Volumes de l'écho et général. */
void general_glides(hd_apu *a)
{
    uint8_t *ram = a->ram;
    if (ram[D_ECHO_TIME]) {
        uint8_t waits = ram[D_ECHO_WAIT] | ram[D_ECHO_START];
        if (!waits)
            ram[D_ECHO_START]++;                   /* envoie le volume au prochain tour */
        apu_w16(a, D_ECHO_VOLUME, --ram[D_ECHO_TIME] ? apu_r16(a, D_ECHO_VOLUME) + apu_r16(a, D_ECHO_STEP) : ram[D_ECHO_TO] << 8 | waits);
    }
    if (ram[D_VOLUME_TIME]) {
        ram[D_VOLUME_ALL] = 0xFF;
        apu_w16(a, D_VOLUME, --ram[D_VOLUME_TIME] ? apu_r16(a, D_VOLUME) + apu_r16(a, D_VOLUME_STEP) : ram[D_VOLUME_TO] << 8);
    }
}

/* $0DBB — SPC700. Fondu de la musique. La montée (1) n'ajoute rien : l'original additionne zéro. */
void fade_step(hd_apu *a)
{
    uint8_t *ram = a->ram, kind = ram[D_FADE_KIND];
    if (!kind)
        return;
    ram[D_VOLUME_ALL] = 0xFF;
    if (kind == 1)
        return;
    bool over = ram[D_FADE] <= 2;
    ram[D_FADE] -= 2;
    if (!over)
        return;
    ram[D_FADE] = 1;
    ram[D_FADE_KIND] = 0;
    ram[T_NUMBER] = 0x80;
    if (kind == 2)
        order_run(a, 0x81);
}

/* --- Envoi */

/* $0DF2 — SPC700. */
void track_noise(hd_apu *a, uint8_t x)
{
    if (!a->ram[T_NOISE + x] || a->ram[T_BUSY + x])
        return;
    a->ram[D_NOISE] = a->ram[T_NOISE + x] & 0x1F;
    a->ram[D_NOISE_VOICES] = track_bit(x);
}

/* Une demande générale compte pour la piste, une fois. */
static bool asked(hd_apu *a, uint8_t x, uint8_t all, uint8_t own)
{
    if (x < MUSIC_TRACKS && (a->ram[all] & track_bit(x))) {
        a->ram[all] &= (uint8_t)~track_bit(x);
        return true;
    }
    return a->ram[own];
}

/* $0ED1 — SPC700. Note ce qu'il faudra envoyer pour la piste, sauf si un effet a pris sa voix. */
void track_marks(hd_apu *a, uint8_t x)
{
    uint8_t *ram = a->ram;
    bool off = asked(a, x, D_OFF_ALL, D_KEY_OFF), volume = asked(a, x, D_VOLUME_ALL, D_VOLUME_NEW);
    if (ram[T_BUSY + x])
        return;
    if (off)
        ram[D_KEYS_OFF] |= track_bit(x);
    ram[D_VOLUMES] |= volume;
    ram[D_PITCHES] |= ram[D_PITCH_NEW] != 0;
    if (ram[D_KEY_ON]) {
        ram[D_INSTRUMENTS_NEW] |= 1;
        ram[D_KEYS_ON] |= track_bit(x);
        echo_voices_send(a);
    }
}

/* Sort le bit de la piste, la première d'abord. */
static bool mark_take(hd_apu *a, uint8_t marks)
{
    bool marked = a->ram[marks + 1] & 0x80;
    apu_w16(a, marks, apu_r16(a, marks) << 1);
    return marked;
}

/* $0E3B — SPC700. Note, accord fin, vibrato et transpositions. */
static void pitch_gather(hd_apu *a, uint8_t x)
{
    uint8_t *ram = a->ram;
    if (ram[T_PITCH + x] >= 0xCA) {                /* percussion : toujours la même note */
        ram[D_COUNT] = 0;
        ram[D_LAST] = 0xA4;
        return;
    }
    int pitch = (uint16_t)(word(a, T_PITCH_LOW, x) + ram[T_TUNING + x]);
    pitch += ram[T_WAVE + x] & 0x80 ? -ram[T_VIBRATO + x] : ram[T_VIBRATO + x];
    ram[D_COUNT] = (uint8_t)pitch;
    ram[D_LAST] = (uint8_t)((pitch >> 8) + (x < MUSIC_TRACKS ? ram[D_TRANSPOSE] : 0) + ram[T_TRANSPOSE + x]);
}

/* $0E05 — SPC700. Extinctions, bruit, puis chaque voix, et les attaques en dernier. Un effet passe après la musique : il l'emporte. */
void voices_send(hd_apu *a)
{
    apu_spend(a, COST_SEND);
    uint8_t *ram = a->ram;
    dsp_write(a, 0x5C, ram[D_KEYS_OFF]);
    dsp_write(a, 0x3D, ram[D_NOISE_VOICES]);
    if (ram[D_NOISE])
        dsp_write(a, 0x6C, (dsp_read(a, 0x6C) & 0xE0) | ram[D_NOISE]);
    ram[D_VOICE] = 0;
    for (uint8_t x = 0; x < TRACKS; x++) {
        uint8_t voice = ram[D_VOICE];
        if (mark_take(a, D_PITCHES)) {
            pitch_gather(a, x);
            pitch_compute(a, x);
            dsp_write(a, voice | 2, ram[T_RATE + x]);
            dsp_write(a, voice | 3, ram[T_RATE + HIGH + x]);
        }
        if (mark_take(a, D_VOLUMES))
            volume_send(a, x);
        if (mark_take(a, D_INSTRUMENTS_NEW)) {
            for (uint8_t i = 0; i < 4; i++)
                dsp_write(a, voice | (4 + i), ram[T_SAMPLE + i * HIGH + x]);
        }
        ram[D_VOICE] = (voice + 0x10) & 0x7F;
    }
    dsp_write(a, 0x4C, ram[D_KEYS_ON]);
}

/* $1019 — SPC700. Fréquence de la note (une octave de table, décalée), interpolée, puis multipliée par la hauteur de l'instrument. */
void pitch_compute(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_PITCH);
    unsigned note = a->ram[D_LAST] & 0x7F, tone = note % 12 * 2;
    unsigned step = apu_r16(a, (uint16_t)(PITCH_STEPS + tone));
    uint16_t rate = (uint16_t)(apu_r16(a, (uint16_t)(PITCHES + tone)) + (step * a->ram[D_COUNT] >> 8));
    if (note / 12 < 5)
        rate = (uint16_t)(rate >> (5 - note / 12));
    word_set(a, T_RATE, x, (int)((uint32_t)rate * word(a, T_SCALE_LOW, x) >> 8));
}

/* $1086 — SPC700. Volume : piste, demi-volume, muet, force de la note, trémolo, général, fondu ; au carré ; puis panoramique. Au milieu ($0A),
 * les deux côtés sont égaux. */
void volume_send(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_VOLUME);
    uint8_t *ram = a->ram, volume = ram[T_VOLUME + x];
    if (ram[D_HALF])
        volume = high_of(volume, 0x80);
    if (ram[T_MUTED + x])
        volume = high_of(volume, ram[T_MUTED + x]);
    volume = high_of(volume, ram[T_VELOCITY + x]);
    if (ram[T_TREMOLO + x])
        volume = high_of(volume, ram[T_TREMOLO + x]);
    if (x < MUSIC_TRACKS) {
        volume = high_of(volume, ram[D_VOLUME + 1]);
        volume = high_of(volume, 0x90);
        if (ram[D_FADE])
            volume = high_of(volume, ram[D_FADE]);
    } else {
        volume = high_of(volume, 0xFF);
    }
    volume = high_of(volume, volume);
    uint16_t pan = ram[D_MONO] ? 0x0A00 : word(a, T_PAN_LOW, x);
    for (uint8_t side = 0; side < 2; side++) {
        const uint8_t *at = &ram[PANS + (pan >> 8)];
        uint8_t part = (uint8_t)(at[0] + high_of((uint8_t)(at[1] - at[0]), pan & 0xFF));
        dsp_write(a, ram[D_VOICE] | side, high_of(volume, part));
        pan = (uint16_t)(0x1400 - pan);
    }
}

/* --- Écho */

/* $1117 — SPC700. Change la longueur de l'écho : volume et retour à zéro, écriture arrêtée, le temps que l'ancien tampon se vide. Le tampon
 * est rangé juste sous l'adresse $FF00. */
void echo_prepare(hd_apu *a, uint8_t delay)
{
    static const uint8_t SILENCED[] = { 0x4D, 0x0D, 0x3C, 0x2C };
    uint8_t old = dsp_read(a, 0x7D) & 15;
    if (old != delay)
        a->ram[D_ECHO_WAIT] = (uint8_t)(old << 3);
    a->ram[D_ECHO_START] = 0;
    a->ram[D_ECHO_WAIT]++;
    for (unsigned i = 0; i < sizeof SILENCED; i++)
        dsp_write(a, SILENCED[i], 0);
    dsp_write(a, 0x6C, dsp_read(a, 0x6C) | 0x20);
    dsp_write(a, 0x7D, delay);
    uint8_t buffer = (uint8_t)~(delay << 3);
    dsp_write(a, 0x6D, buffer);
    if (buffer < a->ram[D_ECHO_BUFFER])
        a->ram[D_ECHO_BUFFER] = buffer;
}

/* $116A — SPC700. Voix qui ont de l'écho : jamais celles des effets. */
void echo_voices_send(hd_apu *a)
{
    if (!a->ram[D_ECHO_WAIT])
        dsp_write(a, 0x4D, ~a->ram[D_EFFECT_VOICES] & a->ram[D_ECHO_VOICES]);
}

/* $1426 — SPC700. Huit coefficients, parmi cinq filtres. */
void echo_filter_send(hd_apu *a, uint8_t filter)
{
    if (filter >= 5)
        filter = 0;
    for (uint8_t i = 0; i < 8; i++)
        dsp_write(a, (uint8_t)(i << 4 | 15), a->ram[FILTERS + filter * 8 + i]);
}

/* $13FA — SPC700. */
void echo_off(hd_apu *a)
{
    a->ram[D_ECHO_VOICES] = a->ram[D_ECHO_VOLUME + 1] = a->ram[D_ECHO_VOLUME + 2] = a->ram[D_ECHO_TIME] = a->ram[D_ECHO_DELAY] = 0;
    echo_prepare(a, 0);
    a->ram[D_ECHO_WAIT] = a->ram[D_ECHO_START] = 0;
}

/* $13E0 — SPC700. Suite commune à la commande $F5 et à l'ordre $93, qui lit donc lui aussi un octet
 * de la dernière piste, sans conséquence pour elle : chaque piste garde sa propre position. */
void echo_volume_set(hd_apu *a)
{
    a->ram[D_ECHO_VOLUME] = a->ram[D_ECHO_TIME] = 0;
    a->ram[D_ECHO_VOLUME + 2] = track_byte(a);
    echo_voices_send(a);
    if (a->ram[D_ECHO_BUFFER] != 0xFF && !a->ram[D_ECHO_START])
        a->ram[D_ECHO_START]++;
}
