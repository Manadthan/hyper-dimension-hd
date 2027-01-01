/* Partitions : morceaux, motifs, pistes et leurs commandes. Format : docs/audio.md. */
#include "driver.h"

enum { NOTE_FIRST = 0x80, NOTE_TIE = 0xC8, NOTE_REST = 0xC9, DRUM_FIRST = 0xCA, COMMAND_FIRST = 0xE0, COMMAND_LOOP = 0xEF, COMMAND_GLIDE = 0xF9 };
enum { VELOCITIES = 0x0F91, GATES = 0x0FA1, COMMAND_SIZES = 0x0F71 };        /* tables du pilote */

static uint16_t track_word(const hd_apu *a, unsigned at, uint8_t x) { return (uint16_t)(a->ram[at + x] | a->ram[at + HIGH + x] << 8); }

static void track_word_set(hd_apu *a, unsigned at, uint8_t x, int value)
{
    a->ram[at + x] = (uint8_t)value;
    a->ram[at + HIGH + x] = (uint8_t)(value >> 8);
}

/* $0FB7 — SPC700. */
uint8_t track_byte(hd_apu *a)
{
    apu_spend(a, COST_BYTE);
    uint16_t at = apu_r16(a, D_CURSOR);
    apu_w16(a, D_CURSOR, at + 1);
    return a->ram[at];
}

/* --- Morceaux et effets */

/* $15DC — SPC700. Un morceau commence : tempo, volume et transposition généraux, puis la piste. */
void music_defaults(hd_apu *a, uint8_t x)
{
    a->ram[D_PAUSED] = a->ram[D_TRANSPOSE] = a->ram[D_FADE_KIND] = a->ram[D_FADE] = 0;
    a->ram[D_VOLUME + 1] = 0xFF;
    a->ram[T_NUMBER + x] = a->ram[D_PORTS];
    a->ram[D_TEMPO_SHIFT] = 0;
    a->ram[D_TEMPO] = 0x20;
    a->ram[D_ECHO_TIME] = 0;
    a->ram[D_HALF] = 0;
    track_defaults(a, x);
}

static void track_rewind(hd_apu *a, uint8_t x) { a->ram[T_PHASE + x] = a->ram[T_LEFT + x] = a->ram[T_LOOPS + x] = 0; }

/* $1601 — SPC700. */
void track_defaults(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_DEFAULTS);
    static const uint16_t CLEARED[] = {
        T_TEMPO_LOW, T_PITCH_LOW, T_PITCH, T_TUNING, T_INSTRUMENT, T_SAMPLE, T_VOLUME_LOW, T_TRANSPOSE, T_UNUSED_1, T_PAN_LOW, T_TIED, T_SLUR,
        T_SLIDE, T_WAVE_KIND, T_DEPTH_TIME, T_VOLUME_TIME, T_PAN_TIME, T_TEMPO_TIME, T_UNUSED_2, T_NOISE, T_ENVELOPE, T_DIRECT, T_GLIDE_WAIT,
        T_GLIDE_TIME, T_GATE_LEFT, T_BUSY
    };
    a->ram[T_TEMPO + x] = 0x20;
    a->ram[T_LENGTH + x] = 6;
    a->ram[T_GATE + x] = a->ram[GATES + 7];
    a->ram[T_VELOCITY + x] = a->ram[T_VOLUME + x] = a->ram[VELOCITIES + 15];
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        a->ram[CLEARED[i] + x] = 0;
    a->ram[T_PAN + x] = 10;
    track_rewind(a, x);
}

/* $15BD — SPC700. Un nouveau motif du même morceau garde les réglages de la piste. */
void track_start(hd_apu *a, uint8_t x, uint16_t at)
{
    apu_spend(a, COST_START);
    a->ram[T_STATE + x] = TRACK_PLAYS;
    track_word_set(a, T_CURSOR, x, at);
    if (x >= MUSIC_TRACKS) {
        track_defaults(a, x);
    } else if (a->ram[D_STARTED]) {
        track_rewind(a, x);
    } else {
        a->ram[T_STATE + x] = TRACK_STARTS;
        music_defaults(a, x);
    }
}

/* $14DF — SPC700. Le numéro noté pour chaque piste est celui du port 0. */
void song_start(hd_apu *a, uint8_t song)
{
    apu_w16(a, D_PATTERN, apu_r16(a, (uint16_t)(apu_r16(a, D_SONGS) + (uint8_t)((song - 1) * 2))));
    a->ram[D_REPEATS] = 0;
    a->ram[D_STARTED] = 0;
    for (uint8_t x = 0; x < MUSIC_TRACKS; x++)
        music_defaults(a, x);
    pattern_next(a);
}

/* $1558 — SPC700. */
void song_stop(hd_apu *a)
{
    for (uint8_t x = 0; x < MUSIC_TRACKS; x++) {
        a->ram[T_STATE + x] = TRACK_STOPS;
        a->ram[T_NUMBER + x] = 0;
    }
}

/* $14FB — SPC700. Liste des motifs : une adresse, ou un petit nombre. 0 : fin du morceau. 1 à $FE : répéter ce nombre de fois à partir de
 * l'adresse qui suit ; $FF : sans fin. */
uint8_t pattern_next(hd_apu *a)
{
    for (;;) {
        uint16_t entry = apu_r16(a, apu_r16(a, D_PATTERN));
        apu_w16(a, D_PATTERN, apu_r16(a, D_PATTERN) + 2);
        if (entry >> 8) {
            for (uint8_t x = 0; x < MUSIC_TRACKS; x++) {
                uint16_t track = apu_r16(a, (uint16_t)(entry + x * 2));
                a->ram[T_STATE + x] = TRACK_STOPS;
                if (track)
                    track_start(a, x, track);
            }
            a->ram[D_STARTED] = 1;
            return MUSIC_TRACKS;
        }
        if (!entry) {
            song_stop(a);
            return MUSIC_TRACKS;
        }
        if (entry != 0xFF) {
            if (!a->ram[D_REPEATS]) {
                a->ram[D_REPEATS] = (uint8_t)entry;
            } else if (!--a->ram[D_REPEATS]) {
                apu_w16(a, D_PATTERN, apu_r16(a, D_PATTERN) + 2);
                continue;
            }
        }
        apu_w16(a, D_PATTERN, apu_r16(a, apu_r16(a, D_PATTERN)));
    }
}

/* $1578 — SPC700. Un effet donne ses pistes de la dernière à la première ; $00FF les finit plus tôt, 0 en laisse une. Le numéro noté est
 * celui du port 1, même pour l'effet qui accompagne une voix. */
void effect_start(hd_apu *a, uint8_t effect)
{
    uint16_t at = apu_r16(a, (uint16_t)(apu_r16(a, D_EFFECTS) + (uint8_t)((effect - 1) * 2)));
    for (uint8_t x = TRACKS - 1; x >= MUSIC_TRACKS; x--, at += 2) {
        uint16_t track = apu_r16(a, at);
        if (track == 0x00FF)
            break;
        if (!track)
            continue;
        a->ram[T_NUMBER + x] = a->ram[D_PORTS + 1] & 0x7F;
        track_start(a, x, track);
        a->ram[T_STATE + x] = TRACK_STARTS;
        a->ram[D_EFFECT_VOICES] |= track_bit(x);
    }
    echo_voices_send(a);
}

/* $17DF — SPC700. */
void effects_stop(hd_apu *a)
{
    for (uint8_t x = MUSIC_TRACKS; x < TRACKS; x++) {
        if (a->ram[T_STATE + x])
            a->ram[T_STATE + x] = TRACK_STOPS;
    }
}

/* $17F1 — SPC700. Arrête l'effet du port 1. */
void effect_stop(hd_apu *a)
{
    for (uint8_t x = MUSIC_TRACKS; x < TRACKS; x++) {
        if (a->ram[T_STATE + x] && a->ram[T_NUMBER + x] == (a->ram[D_PORTS + 1] & 0x7F))
            a->ram[T_STATE + x] = TRACK_STOPS;
    }
}

/* --- Avance */

/* $09B7 — SPC700. Le temps est compté en fractions de pas : la hauteur avance même entre deux pas. */
uint8_t track_play(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_PLAY);
    uint8_t tempo = a->ram[T_TEMPO + x];
    if (x < MUSIC_TRACKS && a->ram[D_HALF])
        tempo = (uint8_t)(tempo << 1);
    unsigned time = (unsigned)tempo * a->ram[D_TICKS] + a->ram[T_PHASE + x];
    uint8_t steps = (uint8_t)(time >> 8);
    a->ram[T_PHASE + x] = (uint8_t)time;
    if (steps) {
        a->ram[D_STEPS] = steps;
        x = track_steps(a, x);
        track_glides(a, x);
        if (!a->ram[T_GATE_LEFT + x])
            return x;
        if (a->ram[D_STEPS])                       /* nul après la lecture d'une note : ses effets partent au pas suivant */
            track_waves(a, x);
    }
    track_glide_between(a, x);
    return x;
}

static void note_off(hd_apu *a, uint8_t x)
{
    a->ram[T_PITCH + x] = NOTE_REST;
    a->ram[D_KEY_OFF] = 1;
}

/* $09F2 — SPC700. */
uint8_t track_steps(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_STEP);
    uint8_t *ram = a->ram, steps = ram[D_STEPS];
    bool over = ram[T_LEFT + x] <= steps;
    ram[T_LEFT + x] = ram[T_LEFT + x] ? (uint8_t)(ram[T_LEFT + x] - steps) : 0;
    if (over) {
        ram[D_STEPS] = 0;
        if (x < MUSIC_TRACKS && !ram[T_STATE + MUSIC_TRACKS + x])
            ram[T_BUSY + x] = 0;
        return track_read(a, x);
    }
    if (ram[T_TIED + x] || ram[T_SLUR + x])
        return x;
    if (ram[T_GATE_LEFT + x] > steps) {
        ram[T_GATE_LEFT + x] = (uint8_t)(ram[T_GATE_LEFT + x] - steps);
    } else if (ram[T_GATE_LEFT + x]) {
        note_off(a, x);
        ram[T_GATE_LEFT + x] = 0;
    }
    return x;
}

static void cursor_from(hd_apu *a, uint8_t x, unsigned at)
{
    uint16_t to = track_word(a, at, x);
    track_word_set(a, T_CURSOR, x, to);
    apu_w16(a, D_CURSOR, to);
}

/* $0B70 — SPC700. Cherche la note suivante sans rien jouer : une note tenue ($C8) prolonge celle-ci, une fin de piste ou un changement
 * d'instrument la fait relâcher un pas plus tôt. Aux deux tours d'un passage répété, l'original prend l'adresse de l'autre : au dernier il
 * continue au début du passage, aux autres à la suite. Reproduit tel quel. */
static void next_note_look(hd_apu *a, uint8_t x)
{
    uint8_t *ram = a->ram, y = 0;
    uint16_t at = apu_r16(a, D_CURSOR);
    ram[T_TIED + x] = 0;
    ram[D_LAST] = 0;
    ram[D_COUNT] = ram[T_LOOPS + x];
    for (;;) {
        apu_spend(a, COST_LOOK);
        uint8_t code = ram[(uint16_t)(at + y)];
        if (!code) {
            if (!ram[D_COUNT]) {
                ram[D_LAST]++;
                return;
            }
            at = track_word(a, --ram[D_COUNT] ? T_RETURN : T_LOOP, x);
            y = 0;
        } else if (code < NOTE_FIRST) {
            y++;
        } else if (code == NOTE_TIE) {
            ram[T_TIED + x] = 1;
            return;
        } else if (code == COMMAND_LOOP) {
            at = (uint16_t)(ram[(uint16_t)(at + (uint8_t)(y + 1))] | ram[(uint16_t)(at + (uint8_t)(y + 2))] << 8);
            y = 0;
        } else if (code < COMMAND_FIRST) {
            return;
        } else {
            if (code == COMMAND_FIRST)
                ram[D_LAST]++;
            y = (uint8_t)(y + ram[COMMAND_SIZES + code - COMMAND_FIRST]);
        }
    }
}

/* $0BD0 — SPC700. Durée, tenue, et attaque si l'octet lu est une note. */
static void note_time(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_NOTE);
    uint8_t *ram = a->ram, hold = high_of(ram[T_LENGTH + x], ram[T_GATE + x]);
    ram[T_LEFT + x] = ram[T_LENGTH + x];
    if (!hold)
        hold = 1;
    if (!(--ram[D_LAST] & 0x80) && !--hold)
        hold = 1;
    ram[T_GATE_LEFT + x] = hold;
    if (ram[D_CODE] != NOTE_REST && ram[D_CODE] != NOTE_TIE) {
        if (!(ram[T_SLUR + x] & 0x80)) {
            if (ram[T_SLUR + x])
                ram[T_SLUR + x] = 0xFF;            /* liaison : cette note est attaquée, pas les suivantes */
            ram[D_KEY_ON] = 1;
        }
        ram[D_VOLUME_NEW] = 1;
        ram[D_PITCH_NEW] = 1;
    }
    track_word_set(a, T_CURSOR, x, apu_r16(a, D_CURSOR));
}

/* $0AE4 — SPC700. */
static uint8_t note_start(hd_apu *a, uint8_t x, uint8_t note)
{
    uint8_t *ram = a->ram, slide = ram[T_SLIDE + x], time = ram[T_SLIDE_TIME + x];
    ram[T_PITCH + x] = ram[T_GLIDE + x] = note;
    ram[T_PITCH_LOW + x] = ram[T_GLIDE_LOW + x] = 0;
    ram[T_GLIDE_WAIT + x] = slide ? ram[T_SLIDE_WAIT + x] : 0;
    ram[T_GLIDE_TIME + x] = slide ? time : 0;
    if (slide) {
        uint8_t other = (uint8_t)(note + ram[T_SLIDE_BY + x]);
        if (slide != 1) {                          /* part d'une autre hauteur pour arriver à la note */
            ram[T_PITCH + x] = ram[T_GLIDE + x] = other;
        }
        x = glide_to(a, x, slide == 1 ? other : note, time);
    }
    ram[T_DEPTH_LOW + x] = 0;
    if (ram[T_DEPTH_TIME + x])
        ram[T_DEPTH_DONE + x] = ram[T_DEPTH + x] = 0;
    else
        ram[T_DEPTH + x] = ram[T_DEPTH_FULL + x];
    ram[T_WAVE + x] = ram[T_WAVE_WAITED + x] = ram[T_VIBRATO + x] = ram[T_TREMOLO + x] = 0;
    return x;
}

/* $0A31 — SPC700. Lit jusqu'à la prochaine note. À la fin d'une piste de musique, toutes passent au motif suivant, et la lecture reprend à la
 * piste 0 ; si le morceau est fini, X reste à 8 et la suite du tour agit sur la première piste des effets. */
uint8_t track_read(hd_apu *a, uint8_t x)
{
    uint8_t *ram = a->ram;
    apu_w16(a, D_CURSOR, track_word(a, T_CURSOR, x));
    for (;;) {
        uint8_t code = track_byte(a);
        ram[D_CODE] = code;
        if (!code) {
            uint8_t loops = ram[T_LOOPS + x];
            if (loops) {
                if (loops != 0xFF)
                    ram[T_LOOPS + x] = --loops;
                cursor_from(a, x, loops ? T_LOOP : T_RETURN); /* $1365 et $1357 */
                continue;
            }
            if (x >= MUSIC_TRACKS) {
                ram[T_STATE + x] = TRACK_STOPS;
                ram[D_KEY_OFF] = 1;
                return x;
            }
            ram[D_NEW_PATTERN] = 0xFF;             /* $156A */
            x = pattern_next(a);
            if (!ram[T_NUMBER])
                return x;
            x = 0;
            apu_w16(a, D_CURSOR, track_word(a, T_CURSOR, x));
            continue;
        }
        if (code < NOTE_FIRST) {
            ram[T_LENGTH + x] = code;
            code = track_byte(a);
            ram[D_CODE] = code;
            if (code < NOTE_FIRST) {
                ram[T_VELOCITY + x] = ram[VELOCITIES + (code & 15)];
                ram[T_GATE + x] = ram[GATES + (code >> 4)];
                continue;
            }
        }
        if (code >= COMMAND_FIRST) {
            x = track_command(a, x, code);
            continue;
        }
        if (code >= DRUM_FIRST) {
            ram[T_PITCH + x] = code;
            instrument_set(a, x, (uint8_t)(code - DRUM_FIRST + ram[D_DRUMS]));
        } else {
            instrument_set(a, x, ram[T_INSTRUMENT + x]);
            if (code == NOTE_REST && !ram[T_TIED + x]) {
                note_off(a, x);
                ram[T_SLUR + x] = 0;
                note_time(a, x);                   /* sans chercher la suite : D_LAST garde la valeur d'une autre piste */
                return x;
            }
            if (code == NOTE_REST)
                ram[D_CODE] = NOTE_TIE;
            else if (code != NOTE_TIE)
                x = note_start(a, x, code);
            if (ram[apu_r16(a, D_CURSOR)] == COMMAND_GLIDE) {
                apu_w16(a, D_CURSOR, apu_r16(a, D_CURSOR) + 1);
                x = track_command(a, x, COMMAND_GLIDE);
            }
        }
        next_note_look(a, x);
        note_time(a, x);
        return x;
    }
}

/* $11D9 — SPC700. Six octets : échantillon, enveloppe (3), hauteur (2). Trois commandes en remplacent une partie. */
void instrument_set(hd_apu *a, uint8_t x, uint8_t instrument)
{
    uint8_t *ram = a->ram;
    uint16_t at = (uint16_t)(apu_r16(a, D_INSTRUMENTS) + instrument * 6);
    bool direct = ram[T_DIRECT + x], noise = ram[T_NOISE + x], envelope = ram[T_ENVELOPE + x];
    ram[T_PLAYED + x] = instrument;
    if (!direct)
        ram[T_SAMPLE + x] = ram[at];
    ram[T_ADSR_1 + x] = envelope ? ram[T_ENVELOPE + x] : ram[(uint16_t)(at + 1)];
    ram[T_ADSR_2 + x] = envelope ? ram[T_ENVELOPE_2 + x] : ram[(uint16_t)(at + 2)];
    ram[T_GAIN + x] = ram[(uint16_t)(at + 3)];
    if (noise) {
        ram[T_SCALE + x] = ram[T_SCALE_LOW + x] = 0;
    } else if (!direct) {
        ram[T_SCALE + x] = ram[(uint16_t)(at + 4)];
        ram[T_SCALE_LOW + x] = ram[(uint16_t)(at + 5)];
    }
}

/* --- Commandes $E0 à $FF */

/* DIV du SPC700, débordements compris : une durée nulle dans une partition donnerait ce que donne la puce. */
static uint8_t divide(uint16_t value, uint8_t by, uint8_t *rest)
{
    if (value >> 8 < by * 2) {                     /* jamais pour une durée nulle */
        *rest = (uint8_t)(value % by);
        return (uint8_t)(value / by);
    }
    int over = value - by * 512;
    *rest = (uint8_t)(by + over % (256 - by));
    return (uint8_t)(255 - over / (256 - by));
}

/* $0FBE — SPC700. Pas pour aller d'une valeur à l'autre en `time` pas, 8 bits après la virgule, signé. */
uint16_t step_to(uint8_t from, uint8_t to, uint8_t time)
{
    uint8_t rest, whole = divide(to >= from ? to - from : from - to, time, &rest);
    uint16_t step = (uint16_t)(whole << 8 | divide((uint16_t)(rest << 8), time, &rest));
    return to >= from ? step : (uint16_t)-step;
}

/* $1492 — SPC700. */
uint8_t glide_to(hd_apu *a, uint8_t x, uint8_t note, uint8_t time)
{
    apu_spend(a, COST_DIVIDE);
    uint16_t step = step_to(a->ram[T_PITCH + x], note, time);
    a->ram[T_GLIDE_TO + x] = note;
    x = a->ram[D_TRACK];
    track_word_set(a, T_GLIDE_STEP, x, step);
    return x;
}

/* Durée et valeur visée, puis pas à partir de la valeur actuelle. */
static uint8_t slope_set(hd_apu *a, uint8_t x, unsigned time_at, unsigned to_at, unsigned step_at, unsigned now_at)
{
    apu_spend(a, COST_DIVIDE);
    uint8_t time = track_byte(a), to = track_byte(a), now = a->ram[now_at + x];
    a->ram[time_at + x] = time;
    a->ram[to_at + x] = to;
    x = a->ram[D_TRACK];
    track_word_set(a, step_at, x, step_to(now, to, time));
    return x;
}

static void wave_set(hd_apu *a, uint8_t x, uint8_t kind)
{
    a->ram[T_WAVE_WAIT + x] = track_byte(a);
    a->ram[T_WAVE_SPEED + x] = track_byte(a);
    a->ram[T_DEPTH_FULL + x] = track_byte(a);
    a->ram[T_WAVE_KIND + x] = kind;
    a->ram[T_DEPTH_TIME + x] = 0;
}

static void slide_set(hd_apu *a, uint8_t x, uint8_t kind)
{
    a->ram[T_SLIDE + x] = kind;
    a->ram[T_SLIDE_WAIT + x] = track_byte(a);
    a->ram[T_SLIDE_TIME + x] = track_byte(a);
    a->ram[T_SLIDE_BY + x] = track_byte(a);
}

/* $117A — SPC700. Table $1187. Toutes les divisions de l'original se finissent par « mov x,$28 » : après un changement de motif lu depuis une
 * autre piste que la première, la suite revient donc à cette autre piste. */
uint8_t track_command(hd_apu *a, uint8_t x, uint8_t code)
{
    uint8_t *ram = a->ram, time, to;
    uint16_t step;
    switch (code) {
    case 0xE0:
        ram[T_INSTRUMENT + x] = track_byte(a);
        ram[T_NOISE + x] = ram[T_ENVELOPE + x] = ram[T_DIRECT + x] = 0;
        break;
    case 0xE1: ram[T_PAN + x] = track_byte(a); ram[T_PAN_LOW + x] = ram[T_PAN_TIME + x] = 0; break;
    case 0xE2: return slope_set(a, x, T_PAN_TIME, T_PAN_TO, T_PAN_STEP, T_PAN);
    case 0xE3: wave_set(a, x, 1); break;
    case 0xE4:
    case 0xEC: ram[T_WAVE_KIND + x] = 0; break;
    case 0xE5:
        ram[D_VOLUME + 1] = track_byte(a);
        ram[D_VOLUME] = ram[D_VOLUME_TIME] = 0;
        ram[D_VOLUME_ALL] = 0xFF;
        break;
    case 0xE6:
        time = ram[D_VOLUME_TIME] = track_byte(a);
        to = ram[D_VOLUME_TO] = track_byte(a);
        apu_w16(a, D_VOLUME_STEP, step_to(ram[D_VOLUME + 1], to, time));
        return ram[D_TRACK];
    case 0xE7:
        ram[T_TEMPO_LOW + x] = ram[T_TEMPO_TIME + x] = 0;
        ram[T_TEMPO + x] = track_byte(a);
        if (x < MUSIC_TRACKS)
            ram[D_TEMPO] = ram[T_TEMPO + x];
        break;
    case 0xE8: return slope_set(a, x, T_TEMPO_TIME, T_TEMPO_TO, T_TEMPO_STEP, T_TEMPO);
    case 0xE9: ram[D_TRANSPOSE] = track_byte(a); break;
    case 0xEA: ram[T_TRANSPOSE + x] = track_byte(a); break;
    case 0xEB: wave_set(a, x, 2); break;
    case 0xED: ram[T_VOLUME + x] = track_byte(a); ram[T_VOLUME_TIME + x] = ram[T_VOLUME_LOW + x] = 0; break;
    case 0xEE: return slope_set(a, x, T_VOLUME_TIME, T_VOLUME_TO, T_VOLUME_STEP, T_VOLUME);
    case 0xEF:
        for (unsigned at = T_LOOP; at <= T_LOOP + HIGH; at += HIGH)
            ram[at + x] = track_byte(a);
        ram[T_LOOPS + x] = track_byte(a);
        track_word_set(a, T_RETURN, x, apu_r16(a, D_CURSOR));
        cursor_from(a, x, T_LOOP);
        break;
    case 0xF0:
        time = ram[T_DEPTH_TIME + x] = track_byte(a);
        step = step_to(0, ram[T_DEPTH_FULL + x], time);
        x = ram[D_TRACK];
        track_word_set(a, T_DEPTH_STEP, x, step);
        break;
    case 0xF1: slide_set(a, x, 1); break;
    case 0xF2: slide_set(a, x, 2); break;
    case 0xF3: ram[T_SLIDE + x] = ram[T_GLIDE_WAIT + x] = ram[T_GLIDE_TIME + x] = 0; break;
    case 0xF4: ram[T_TUNING + x] = track_byte(a); break;
    case 0xF5: ram[D_ECHO_VOICES] = track_byte(a); ram[D_ECHO_VOLUME + 1] = track_byte(a); echo_volume_set(a); break;
    case 0xF6: echo_off(a); return ram[D_TRACK];
    case 0xF7:
        ram[D_ECHO_DELAY] = track_byte(a);
        echo_prepare(a, ram[D_ECHO_DELAY]);
        ram[D_ECHO_FEEDBACK] = track_byte(a);
        ram[D_ECHO_FILTER] = track_byte(a);
        echo_filter_send(a, ram[D_ECHO_FILTER]);
        return ram[D_TRACK];
    case 0xF8:                                     /* le dernier octet ne sert pas : il visait l'autre côté du volume d'écho */
        time = ram[D_ECHO_TIME] = track_byte(a);
        to = ram[D_ECHO_TO] = track_byte(a);
        apu_w16(a, D_ECHO_STEP, step_to(ram[D_ECHO_VOLUME + 1], to, time));
        track_byte(a);
        return ram[D_TRACK];
    case 0xF9:
        ram[T_GLIDE_WAIT + x] = track_byte(a);
        time = ram[T_GLIDE_TIME + x] = track_byte(a);
        return glide_to(a, x, track_byte(a), time);
    case 0xFA: ram[D_DRUMS] = track_byte(a); break;
    case 0xFB: ram[T_SLUR + x] = 1; break;
    case 0xFC: ram[T_NOISE + x] = track_byte(a); break;
    case 0xFD: ram[T_ENVELOPE + x] = track_byte(a); ram[T_ENVELOPE_2 + x] = track_byte(a); break;
    case 0xFE:
        ram[T_DIRECT + x] = 1;
        ram[T_SAMPLE + x] = track_byte(a);
        ram[T_SCALE + x] = track_byte(a);
        ram[T_SCALE_LOW + x] = track_byte(a);
        break;
    default: break;                                /* $FF : rien */
    }
    return x;
}
