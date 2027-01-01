#include "driver.h"

enum { ORDER_SPEECH = 0x98, ORDER_SPEECH_STOP = 0x99, SPEECH_EFFECT = 0x36, SPEECH_TRACK = 10 };
enum { STAGE_TURN, STAGE_TRACKS, STAGE_TRACK_SPEECH, STAGE_SEND, STAGE_ORDERS, STAGE_ORDER_SPEECH, STAGE_BLOCKS };   /* hd_apu.stage ; 0 entre deux tours */
enum { TRANSFER_NONE, SPEECH_BYTES, SPEECH_END, BLOCKS_READY, BLOCK_START, BLOCK_BYTES };                            /* hd_apu.transfer */
enum { ORDER_TOGGLE_PAUSE = 0xF0, ORDER_TOGGLE_HALF = 0xF1, ORDER_CLEAR = 0xFD, ORDER_RESTART = 0xFE, ORDER_RECEIVE = 0xFF };

/* --- Départ et boucle */

/* $0800 — SPC700. Mémoire de travail à zéro, minuteur de 2 ms, volumes de sortie au plus fort. */
void driver_start(hd_apu *a)
{
    for (unsigned at = 0; at < 0x0800; at++) {
        if (at < 0xF0 || at > 0xFF)
            a->ram[at] = 0;
    }
    apu_spend(a, COST_RESET);
    a->ram[D_VOLUME + 1] = 0x90;
    for (uint8_t port = APU_PORT_0; port <= APU_PORT_3; port++)
        apu_out(a, port, 0);
    apu_out(a, APU_CONTROL, 0x30);
    apu_out(a, APU_TIMER, 0x10);
    apu_out(a, APU_CONTROL, 1);
    a->ram[D_CONTROL] = 1;
    dsp_write(a, 0x6C, 0xA0);
    dsp_write(a, 0x6C, 0x20);
    dsp_write(a, 0x0C, 0x7F);                      /* $100D */
    dsp_write(a, 0x1C, 0x7F);
    dsp_write(a, 0x5C, 0xFF);
    dsp_write(a, 0x3D, 0);
    dsp_write(a, 0x2D, 0);
    a->ram[D_DIRECTORY] = 0x1A;
    dsp_write(a, 0x5D, 0x1A);
    apu_w16(a, D_INSTRUMENTS, 0x1AA0);
    apu_w16(a, D_SONGS, 0x1B90);
    apu_w16(a, D_EFFECTS, 0x1B92);
    echo_off(a);
    a->ram[D_ECHO_BUFFER] = 0xFF;
}

/* Décompte jusqu'à zéro ; vrai au tour où il finit. */
static bool timer_ends(uint8_t *timer, uint8_t ticks)
{
    if (!*timer)
        return false;
    *timer = *timer > ticks ? *timer - ticks : 0;
    return !*timer;
}

/* L'écho se rallume en deux temps : écriture en mémoire et retour, puis volume. La seconde attente laisse le tampon se remplir. */
static void echo_timers(hd_apu *a, uint8_t ticks)
{
    if (timer_ends(&a->ram[D_ECHO_WAIT], ticks)) {
        dsp_write(a, 0x6C, dsp_read(a, 0x6C) & 0xDF);
        dsp_write(a, 0x0D, a->ram[D_ECHO_FEEDBACK]);
        dsp_write(a, 0x4D, ~a->ram[D_EFFECT_VOICES] & a->ram[D_ECHO_VOICES]);
        a->ram[D_ECHO_START] = (uint8_t)(dsp_read(a, 0x7D) << 4 | 1);
    }
    if (timer_ends(&a->ram[D_ECHO_START], ticks)) {
        dsp_write(a, 0x2C, a->ram[D_ECHO_VOLUME + 1]);
        dsp_write(a, 0x3C, a->ram[D_ECHO_VOLUME + 1]);
    }
}

/* $091C — SPC700. Une piste. La piste d'un effet arrivé au même tour qu'un nouveau motif attend le suivant : faux, et le port n'est pas lu. */
static bool track_tick(hd_apu *a, uint8_t x)
{
    apu_spend(a, COST_TRACK);
    uint8_t *state = &a->ram[T_STATE + x];
    for (uint8_t at = D_VOLUMES; at <= D_INSTRUMENTS_NEW; at += 2)
        apu_w16(a, at, apu_r16(a, at) << 1);
    for (uint8_t at = D_VOLUME_NEW; at <= D_KEY_OFF; at++)
        a->ram[at] = 0;
    if (x < MUSIC_TRACKS) {
        a->ram[T_TEMPO + x] = a->ram[D_TEMPO_USED];
        if (state[MUSIC_TRACKS])
            a->ram[T_BUSY + x] = state[MUSIC_TRACKS];
    }
    if (*state == TRACK_STARTS) {
        a->ram[D_KEY_OFF] = 1;
        *state = TRACK_PLAYS;
    } else if (*state == TRACK_STOPS) {
        a->ram[D_KEY_OFF] = 1;
        *state = TRACK_FREE;
        a->ram[T_NUMBER + x] = 0;
        if (x >= MUSIC_TRACKS)
            a->ram[D_EFFECT_VOICES] &= (uint8_t)~track_bit(x);
    } else if (*state && !(x < MUSIC_TRACKS && a->ram[D_PAUSED])) {
        if (x >= MUSIC_TRACKS && (a->ram[D_NEW_PATTERN] & track_bit(x)))
            return false;
        x = track_play(a, x);
        track_noise(a, x);
    }
    track_marks(a, x);
    return true;
}

/* $089D — SPC700. */
static void tick_begin(hd_apu *a, uint8_t ticks)
{
    apu_spend(a, COST_TICK);
    a->ram[D_TICKS] = ticks;
    echo_timers(a, ticks);
    a->ram[D_TRACK] = a->ram[D_VOICE] = a->ram[D_KEYS_ON] = a->ram[D_KEYS_OFF] = a->ram[D_NOISE] = a->ram[D_NOISE_VOICES] = 0;
    for (uint8_t at = D_VOLUMES; at < D_VOLUMES + 6; at++)
        a->ram[at] = 0;
    a->ram[D_TEMPO_USED] = (uint8_t)(a->ram[D_TEMPO_SHIFT] + a->ram[D_TEMPO]);
    a->ram[D_NEW_PATTERN] = 0;
}

/* --- Ports. Le S-CPU peut changer un port pendant sa lecture : deux lectures de suite doivent s'accorder. */

static uint8_t port_read(hd_apu *a, uint8_t port)
{
    uint8_t value;
    do
        value = apu_in(a, port);
    while (value != apu_in(a, port));
    return value;
}

/* $172D — SPC700. Le S-CPU y lit le morceau joué, le dernier effet et le dernier ordre. */
void answers_write(hd_apu *a)
{
    apu_out(a, APU_PORT_0, a->ram[T_NUMBER]);
    apu_out(a, APU_PORT_1, a->ram[D_EFFECT]);
    apu_out(a, APU_PORT_2, a->ram[D_ORDER]);
}

/* Le port 3 à 1 prévient le S-CPU que les ports 0 et 1 vont être effacés. */
static void ports_clear(hd_apu *a)
{
    apu_out(a, APU_CONTROL, a->ram[D_CONTROL] | 0x10);
    apu_out(a, APU_PORT_3, 0);
}

static void effect_order(hd_apu *a)
{
    uint8_t effect = a->ram[D_EFFECT_LATER] ? a->ram[D_EFFECT_LATER] : a->ram[D_PORTS + 1];
    if (effect) {
        a->ram[D_EFFECT_LATER] = 0;
        a->ram[D_EFFECT] = effect;
        if (effect != 0xFF) {                      /* $17C1 */
            if (effect == 0x80)
                effects_stop(a);
            else if (effect > 0x80)
                effect_stop(a);
            else
                effect_start(a, effect);
            answers_write(a);
        }
    }
    answers_write(a);
}

static void blocks_begin(hd_apu *a);
static void speech_begin(hd_apu *a, bool stop);
static bool speech_step(hd_apu *a);

/* $16A6 — SPC700. Ordre dans le port 0 (0 : aucun), effet dans le port 1, arguments dans les deux autres. Rend l'étape suivante : une
 * réception, ou 0. */
static uint8_t orders_begin(hd_apu *a)
{
    apu_spend(a, COST_ORDER);
    if (!a->ram[D_EFFECT_LATER] && !port_read(a, APU_PORT_0) && !port_read(a, APU_PORT_1)) {
        answers_write(a);
        return STAGE_TURN;
    }
    apu_out(a, APU_PORT_3, 1);
    a->ram[D_PORTS + 2] = apu_in(a, APU_PORT_2);
    a->ram[D_PORTS + 3] = apu_in(a, APU_PORT_3);
    a->ram[D_PORTS] = port_read(a, APU_PORT_0);
    a->ram[D_PORTS + 1] = port_read(a, APU_PORT_1);
    ports_clear(a);
    uint8_t order = a->ram[D_PORTS], last = a->ram[D_ORDER];
    if (order)
        a->ram[D_ORDER] = order;
    switch (order) {
    case 0: break;
    case ORDER_TOGGLE_PAUSE: order_run(a, a->ram[D_PAUSED] ? 0x82 : 0x81); return STAGE_TURN;
    case ORDER_TOGGLE_HALF: order_run(a, 0x91); return STAGE_TURN;
    case ORDER_CLEAR: memory_clear(a); return STAGE_TURN;
    case ORDER_RESTART:                            /* $179D : rend la main au programme de démarrage de la console, en $FFC0 */
        apu_out(a, APU_PORT_2, order);
        apu_out(a, APU_CONTROL, 0x80);
        return STAGE_TURN;
    case ORDER_RECEIVE:
        apu_out(a, APU_PORT_2, order);
        blocks_begin(a);
        return STAGE_BLOCKS;
    case ORDER_SPEECH:
    case ORDER_SPEECH_STOP:
        a->order_before = last;
        speech_begin(a, order == ORDER_SPEECH_STOP);
        return STAGE_ORDER_SPEECH;
    default:
        if (order < 0x20) {
            song_start(a, order);
        } else if (order < 0x40) {                 /* $1810 */
            song_start(a, order & 0x1F);
            order_run(a, 0x85);
        } else if (order < 0x80) {
            a->ram[D_TEMPO_SHIFT] = (uint8_t)(order - 0x60); /* $1818 */
        } else {
            order_run(a, order);
        }
    }
    effect_order(a);
    return STAGE_TURN;
}

/* Ce qui suit une réception ; vrai si elle n'est pas finie. */
static bool order_receives(hd_apu *a, uint8_t stage)
{
    if (stage == STAGE_BLOCKS) {
        if (blocks_step(a, COST_SETTLE))
            return true;
        apu_out(a, APU_PORT_3, 1);
        ports_clear(a);
    } else if (stage == STAGE_ORDER_SPEECH) {
        if (speech_step(a))
            return true;
        a->ram[D_ORDER] = a->order_before;
        effect_order(a);
    }
    return false;
}

void orders_read(hd_apu *a)
{
    uint8_t stage = orders_begin(a);
    while (order_receives(a, stage)) {
    }
}

/* $181F — SPC700. Ordres $80 à $97, table $182C. Au-delà, l'original sauterait à une adresse quelconque ; le jeu ne le demande jamais. */
void order_run(hd_apu *a, uint8_t order)
{
    uint8_t *ram = a->ram, first = ram[D_PORTS + 2], second = ram[D_PORTS + 3];
    switch (order) {
    case 0x80: song_stop(a); break;
    case 0x81: ram[D_PAUSED] = 1; ram[D_OFF_ALL] = 0xFF; break;
    case 0x82: ram[D_PAUSED] = ram[D_FADE_KIND] = ram[D_FADE] = 0; break;
    case 0x83: ram[D_FADE_KIND] = 2; ram[D_FADE] = 0xFF; break;
    case 0x84: ram[D_FADE_KIND] = 3; ram[D_FADE] = 0xFF; break;
    case 0x85:
        ram[T_NUMBER] = ram[T_NUMBER + 1];
        ram[D_FADE_KIND] = 1;
        ram[D_PAUSED] = 0;
        ram[D_FADE] = 1;
        break;
    case 0x86: ram[D_MONO] = 0; break;
    case 0x87: ram[D_MONO] = 1; break;
    case 0x8A: ram[D_DIRECTORY] = second; dsp_write(a, 0x5D, second); break;
    case 0x8B: ram[D_INSTRUMENTS] = first; ram[D_INSTRUMENTS + 1] = second; break;
    case 0x8C: ram[D_SONGS] = first; ram[D_SONGS + 1] = second; break;
    case 0x8D: ram[D_EFFECTS] = first; ram[D_EFFECTS + 1] = second; break;
    case 0x91: ram[D_HALF] ^= 1; break;
    case 0x92:                                     /* rend une piste muette, ou non ; 16 et plus : toutes audibles */
        if (first < TRACKS)
            ram[T_MUTED + first] ^= 1;
        for (uint8_t x = 0; first >= TRACKS && x < TRACKS; x++)
            ram[T_MUTED + x] = 0;
        break;
    case 0x93: ram[D_ECHO_VOICES] = first; ram[D_ECHO_VOLUME + 1] = second; echo_volume_set(a); break;
    case 0x94:
        ram[D_ECHO_DELAY] = first & 15;
        echo_prepare(a, first & 15);
        ram[D_ECHO_FEEDBACK] = second;
        echo_filter_send(a, ram[D_ECHO_FILTER]);
        break;
    case 0x95: ram[D_ECHO_FILTER] = first; echo_filter_send(a, first); break;
    case 0x96: echo_off(a); break;
    case 0x97: ram[T_TRANSPOSE] = first; ram[T_TUNING] = second; break;
    default: break;                                /* $88, $89, $8E, $8F, $90 : rien */
    }
}

/* $17A8 — SPC700. Met à zéro la mémoire à partir de la page donnée, jusqu'à $FEFF. */
void memory_clear(hd_apu *a)
{
    apu_out(a, APU_PORT_2, ORDER_CLEAR);
    unsigned page = a->ram[D_PORTS + 3];
    do {
        for (unsigned at = 0; at < 0x100; at++)
            a->ram[page << 8 | at] = 0;
        apu_spend(a, COST_CLEAR);
    } while (++page < 0xFF);
}

/* --- Réceptions */

/* $18C7 — SPC700. Le même échange qu'avec le programme de démarrage : annonce $AA $BB, départ par $CC, puis des blocs (adresse dans les ports
 * 2 et 3) dont chaque octet est numéroté dans le port 0. Un numéro en avance commence un bloc ; le port 1 nul finit l'envoi. */
static void blocks_begin(hd_apu *a)
{
    echo_off(a);
    blocks_wait(a);
}

void blocks_wait(hd_apu *a)
{
    apu_out(a, APU_PORT_0, 0xAA);
    apu_out(a, APU_PORT_1, 0xBB);
    a->transfer = BLOCKS_READY;
}

static bool block_address(hd_apu *a, uint32_t pause)
{
    apu_spend(a, pause);
    a->to = apu_in(a, APU_PORT_2);
    a->to |= (uint16_t)(apu_in(a, APU_PORT_3) << 8);
    uint8_t number = apu_in(a, APU_PORT_0), more = apu_in(a, APU_PORT_1);
    apu_out(a, APU_PORT_0, number);
    a->number = 0;
    a->transfer = more ? BLOCK_START : TRANSFER_NONE;
    return more;
}

/* `pause` : le pilote laisse passer 256 tours à vide, en $18F3, avant de lire une adresse. Le programme de démarrage ne le fait pas. */
bool blocks_step(hd_apu *a, uint32_t pause)
{
    uint8_t asked = apu_in(a, APU_PORT_0);
    switch (a->transfer) {
    case BLOCKS_READY:
        apu_spend(a, COST_RECEIVE);
        return asked == 0xCC ? block_address(a, pause) : true;
    case BLOCK_START:
        apu_spend(a, COST_RECEIVE);
        if (asked)
            return true;
        a->transfer = BLOCK_BYTES;
        asked = apu_in(a, APU_PORT_0);
        break;
    default: break;
    }
    if (asked == a->number) {
        uint8_t value = apu_in(a, APU_PORT_1);
        apu_out(a, APU_PORT_0, a->number++);
        a->ram[a->to++] = value;
        apu_spend(a, COST_STORE);
    } else if ((uint8_t)(a->number - apu_in(a, APU_PORT_0)) & 0x80) {
        return block_address(a, pause);
    } else {
        apu_spend(a, COST_IDLE);
    }
    return true;
}

bool blocks_expected(const hd_apu *a) { return a->transfer >= BLOCKS_READY; }
bool speech_expected(const hd_apu *a) { return a->transfer == SPEECH_BYTES; }

void blocks_receive(hd_apu *a)
{
    blocks_begin(a);
    while (blocks_step(a, COST_SETTLE)) {
    }
}

/* $19A7 — SPC700. */
static void speech_stop(hd_apu *a)
{
    if (a->ram[T_NUMBER + SPEECH_TRACK] < SPEECH_EFFECT)
        return;
    dsp_write(a, 0x5C, track_bit(SPEECH_TRACK));
    a->ram[T_STATE + SPEECH_TRACK] = TRACK_STOPS;
}

/* $1963 et, en arrêtant d'abord la voix en cours, $1996 — SPC700. Chaque octet arrive avec son adresse et un numéro. L'adresse $00xx finit
 * l'envoi. Tout le reste attend, musique comprise. */
static void speech_begin(hd_apu *a, bool stop)
{
    if (stop)
        speech_stop(a);
    a->number = stop ? ORDER_SPEECH_STOP : ORDER_SPEECH;
    apu_out(a, APU_PORT_2, a->number);
    apu_out(a, APU_PORT_0, a->number++);
    a->transfer = SPEECH_BYTES;
}

static bool speech_step(hd_apu *a)
{
    apu_spend(a, COST_RECEIVE);
    uint8_t asked = port_read(a, APU_PORT_0);
    if (a->transfer == SPEECH_END) {
        if (asked)
            return true;
        a->transfer = TRANSFER_NONE;
        return false;
    }
    if (asked != a->number)
        return true;
    uint8_t page = apu_in(a, APU_PORT_3);
    if (!page) {
        apu_out(a, APU_PORT_0, a->number);
        a->transfer = SPEECH_END;
        return true;
    }
    uint8_t value = apu_in(a, APU_PORT_1), low = apu_in(a, APU_PORT_2);
    a->ram[page << 8 | low] = value;
    apu_spend(a, COST_STORE);
    apu_out(a, APU_PORT_0, a->number++);
    return true;
}

void speech_receive(hd_apu *a, bool stop)
{
    speech_begin(a, stop);
    while (speech_step(a)) {
    }
}

/* $1675 — SPC700. Entre deux pistes : une voix n'attend pas la fin du tour. L'effet qui l'accompagne sera lancé ensuite. */
static bool speech_asked(hd_apu *a)
{
    uint8_t order = port_read(a, APU_PORT_0);
    if (order != ORDER_SPEECH && order != ORDER_SPEECH_STOP)
        return false;
    a->ram[D_EFFECT_LATER] = port_read(a, APU_PORT_1);
    speech_begin(a, order == ORDER_SPEECH_STOP);
    return true;
}

void speech_check(hd_apu *a)
{
    if (!speech_asked(a))
        return;
    while (speech_step(a)) {
    }
    apu_out(a, APU_PORT_2, a->ram[D_ORDER]);
}

/* --- Boucle */

static void track_end(hd_apu *a)
{
    a->ram[D_TRACK]++;
    a->ram[D_VOICE] = (a->ram[D_VOICE] + 0x10) & 0x7F;
    a->stage = a->ram[D_TRACK] < TRACKS ? STAGE_TRACKS : STAGE_SEND;
}

/* $0893 — SPC700. */
bool driver_step(hd_apu *a)
{
    switch (a->stage) {
    case STAGE_TURN: {
        apu_spend(a, COST_TURN);
        uint8_t ticks = apu_in(a, APU_TICKS);
        if (ticks)
            tick_begin(a, ticks);
        a->stage = ticks ? STAGE_TRACKS : STAGE_ORDERS;
        return true;
    }
    case STAGE_TRACKS:
        if (track_tick(a, a->ram[D_TRACK]) && speech_asked(a))
            a->stage = STAGE_TRACK_SPEECH;
        else
            track_end(a);
        return true;
    case STAGE_TRACK_SPEECH:
        if (!speech_step(a)) {
            apu_out(a, APU_PORT_2, a->ram[D_ORDER]);
            track_end(a);
        }
        return true;
    case STAGE_SEND:
        a->ram[D_NEW_PATTERN] = 0;
        voices_send(a);
        general_step(a);
        a->stage = STAGE_ORDERS;
        return true;
    case STAGE_ORDERS: a->stage = orders_begin(a); break;
    default:
        if (!order_receives(a, a->stage))
            a->stage = STAGE_TURN;
        break;
    }
    return a->stage != STAGE_TURN;
}

void driver_turn(hd_apu *a)
{
    while (driver_step(a)) {
    }
}
