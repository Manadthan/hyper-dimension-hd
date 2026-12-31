#include "commands.h"
#include "fighter.h"
#include "game.h"
#include "movement.h"

enum { HISTORY_SIZE = 0x1E0, BOTH_ATTACKS = 0xC000, ATTACKS = 0xC0C0, DIRECTIONS = 0x0F00 };

/* --- Manettes */

/* $0D:F610 — S-CPU. Octet bas : L et R (bits 5 et 4) échangés pour qui regarde à gauche. */
static int mirror_low(int pad, bool left)
{
    return left ? (pad & 0xCF) | (pad & 0x20) >> 1 | (pad & 0x10) << 1 : pad;
}

/* $0D:F638 — S-CPU. Octet haut : gauche et droite, sauf si les deux sont tenues. */
static int mirror_high(int pad, bool left)
{
    int side = pad & 3;
    return left && side && side != 3 ? pad ^ 3 : pad;
}

/* $0D:F5E3 — S-CPU. Copie une manette (0 ou 2) dans la structure, telle quelle et orientée. */
void fighter_input_pad(hd_machine *m, uint16_t fighter, uint16_t pad)
{
    static const uint8_t FROM[2] = { G_NEW_PADS, G_HELD_PADS }, TO[2] = { FT_NEW_RAW, FT_HELD_RAW };
    bool left = hd_r8(m, fighter + FT_FACING) & 0x40;
    for (int i = 0; i < 2; i++) {
        int low = hd_r8(m, FROM[i] + pad), high = hd_r8(m, FROM[i] + pad + 1u);
        hd_w8(m, fighter + TO[i], low);
        hd_w8(m, fighter + TO[i] + 1u, high);
        hd_w8(m, fighter + TO[i] + 2u, mirror_low(low, left));
        hd_w8(m, fighter + TO[i] + 3u, mirror_high(high, left));
    }
}

/* $0D:EDB2 et $0D:EDD5 — S-CPU. Ajoute les boutons orientés de la trame à l'historique circulaire du combattant. */
void input_history_push(hd_machine *m, uint16_t fighter)
{
    uint32_t place = fighter == PLAYER_1 ? G_HISTORY_1 : G_HISTORY_2, base = fighter == PLAYER_1 ? 0 : HISTORY_SIZE;
    uint16_t at = hd_r16(m, place);
    hd_w16(m, G_HISTORY_HELD + base + at, hd_r16(m, fighter + FT_HELD));
    hd_w16(m, G_HISTORY_NEW + base + at, hd_r16(m, fighter + FT_NEW));
    at = (uint16_t)(at + 2);
    hd_w16(m, place, at < HISTORY_SIZE ? at : 0);
}

static void input_clear(hd_machine *m, uint16_t fighter)
{
    for (uint32_t i = FT_NEW_RAW; i < FT_HELD + 2; i += 2)
        hd_w16(m, fighter + i, 0);
}

/* $0D:ED07 — S-CPU. Entrées des deux combattants, de la manette ou de l'ordinateur ; annulées pendant les étapes
 * automatiques ou quand un coup vient d'être échangé. Le round fini, seul un enchaînement commencé continue. */
void fighters_input(hd_machine *m)
{
    static const uint16_t FIGHTERS[2] = { PLAYER_1, PLAYER_2 };
    for (int i = 0; i < 2; i++) {
        uint16_t fighter = FIGHTERS[i];
        bool ignored = fight_step_scripted(m);
        if (!ignored) {
            if (hd_r8(m, fighter + FT_FLAGS_26) & 0x10) {
                hd_call call = { .x = fighter };
                m->hardware->original(m, 0x2AAA26, &call);  /* ai_update : PAS ENCORE RECONSTRUIT */
            } else {
                fighter_input_pad(m, fighter, (uint16_t)(2 * i));
            }
            ignored = (hd_r8(m, fighter + FT_FLAGS_25) & 1) || (hd_r8(m, fighter + FT_FLAGS_26) & 2);
        }
        if (ignored)
            input_clear(m, fighter);
    }
    if (!hd_r16(m, PLAYER_1 + FT_KI) || !hd_r16(m, PLAYER_2 + FT_KI)) {
        for (int i = 0; i < 2; i++) {
            if (!fighter_can_chain(m, FIGHTERS[i]))
                input_clear(m, FIGHTERS[i]);
        }
    }
    input_history_push(m, PLAYER_1);
    input_history_push(m, PLAYER_2);
}

/* --- Manipulations */

/* $0D:F2CC — S-CPU. Trame précédente. Les places du joueur 2 suivent celles du joueur 1, à partir de $1E0. */
uint16_t input_history_back(uint16_t fighter, uint16_t at)
{
    at = (uint16_t)(at - 2);
    if (fighter == PLAYER_2)
        return at >= HISTORY_SIZE ? at : 2 * HISTORY_SIZE - 2;
    return at & 0x8000 ? HISTORY_SIZE - 2 : at;
}

static uint16_t history_place(const hd_machine *m, uint16_t fighter)
{
    return (uint16_t)(fighter == PLAYER_1 ? hd_r16(m, G_HISTORY_1) : hd_r16(m, G_HISTORY_2) + HISTORY_SIZE);
}

static uint16_t history_next_place(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, G_HISTORY_FIGHTER, fighter);
    return history_place(m, fighter);
}

static int held_at(const hd_machine *m, uint16_t at) { return hd_r16(m, (uint16_t)(G_HISTORY_HELD + at)); }
static int new_at(const hd_machine *m, uint16_t at) { return hd_r16(m, (uint16_t)(G_HISTORY_NEW + at)); }

/* $0D:F588 — S-CPU. Liste des manipulations selon le personnage : au sol, en l'air ou en vol. Rend la place du numéro de la
 * dernière. Une entrée tient 8 octets : 3 de conditions, coût en ki, numéro, état, état de l'adversaire, inutilisé. */
uint16_t command_list_select(hd_machine *m, uint16_t fighter)
{
    int list = hd_r16(m, 0x0DF5CF + (hd_r8(m, fighter) & 15) * 2u) + 0x9EEF;
    uint16_t last = 0x8C;
    if (hd_r16(m, G_FLIGHT)) {
        last = 0x7C;
        list += 0xC8;
    } else if (hd_r16(m, fighter + FT_Y_INT) < 0xC8) {
        last = 0x3C;
        list += 0x88;
    }
    hd_w16(m, fighter + FT_COMMAND_LIST, list);
    hd_w8(m, fighter + FT_COMMAND_LIST + 2u, 0x3D);
    return last;
}

/* $0D:EF8D — S-CPU. Certaines manipulations attendent que les projectiles du combattant aient disparu : table $0D:EFE2. */
bool command_blocked_by_object(const hd_machine *m, uint16_t fighter, uint8_t command)
{
    uint32_t at = fighter == PLAYER_1 ? OBJECTS : OBJECTS + OBJECT_SIZE;
    while ((hd_r8(m, at) & 0xC0) != 0xC0) {
        at += 2 * OBJECT_SIZE;
        if (at >= OBJECTS_END)
            return false;
    }
    uint32_t list = 0x0D0000 | hd_r16(m, 0x0DEFE2 + hd_r8(m, fighter) * 2u);
    for (int c; (c = hd_r8(m, list)) != 0xFF; list++) {
        if (c == command)
            return true;
    }
    return false;
}

/* $0D:F1B4 — S-CPU. Pendant un enchaînement ou une garde, une manipulation qui exige une direction est refusée. */
static bool direction_refused(const hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    if (state >= 0x90)
        return (hd_r8(m, fighter + FT_FLAGS_26) & 0x20) && !(hd_r8(m, fighter + FT_FLAGS_25) & 0x80);
    return state == 0x0E || state == 0x10 || state == 0x12 || state == 0x73;
}

/* Remonte l'historique tant que `wanted` n'est pas trouvé ; faux si `window` trames ne suffisent pas. */
enum search { HELD_ANY, HELD_EXACTLY, NEW_ANY };
static bool history_search(const hd_machine *m, uint16_t fighter, uint16_t *at, enum search kind, int wanted, uint16_t window)
{
    for (;;) {
        bool found = kind == NEW_ANY ? new_at(m, *at) & wanted
                                     : kind == HELD_ANY ? held_at(m, *at) & wanted : held_at(m, *at) == wanted;
        if (found)
            return true;
        if (!--window)
            return false;
        *at = input_history_back(fighter, *at);
    }
}

/* $0D:F15F — S-CPU. Vérifie une manipulation en remontant l'historique, du bouton final au premier geste.
 *
 * Premier mot : bouton final (bits $C0C0) ; bit 3, avec exactement les directions ou L et R donnés ; bit 12, avec l'un au moins
 * d'entre eux. Dans ces deux cas la recherche repart de la trame la plus récente. Mots suivants, jusqu'à 0 : bit 0, direction
 * tenue $600A trames ; bit 13, direction tenue ; bit 2, bouton nouveau ; sinon, direction exacte et rien d'autre. Le bit 1 donne
 * le délai long. */
bool command_sequence_done(const hd_machine *m, uint16_t fighter, uint32_t sequence, uint16_t newest, uint16_t at)
{
    int first = hd_r16(m, sequence);
    if (first & 0x1008) {
        int held = held_at(m, at);
        if (first & 0x0008) {
            int mask = first & DIRECTIONS ? DIRECTIONS : 0x0030;
            if ((held & mask) != (first & mask))
                return false;
        } else if (!(held & first & 0x0F30)) {
            return false;
        }
        if (direction_refused(m, fighter))
            return false;
        at = newest;
    }
    for (int step; (step = hd_r16(m, sequence += 2)) != 0;) {
        uint16_t window = hd_r16(m, G_WINDOW), window_long = step & 2 ? hd_r16(m, G_WINDOW_WIDE) : window;
        int direction = step & DIRECTIONS;
        if (step & 0x0001) {
            if (!history_search(m, fighter, &at, HELD_ANY, direction, window))
                return false;
            if (hd_r8(m, fighter + FT_FLAGS_26) & 0x10)
                continue;                          /* l'ordinateur n'a pas à tenir la direction */
            for (uint16_t left = hd_r16(m, G_CHARGE_TIME);;) {
                if (!(held_at(m, at) & direction))
                    return false;
                if (!--left)
                    break;
                at = input_history_back(fighter, at);
            }
        } else if (step & 0x2000) {
            if (!history_search(m, fighter, &at, HELD_ANY, direction, window))
                return false;
        } else if (step & 0x0004) {
            if (!(step & ATTACKS))
                at = input_history_back(fighter, at);
            else if (!history_search(m, fighter, &at, NEW_ANY, step & ATTACKS, window_long))
                return false;
        } else if (!history_search(m, fighter, &at, HELD_EXACTLY, direction, window_long)) {
            return false;
        }
    }
    return true;
}

static uint32_t sequence_of(const hd_machine *m, int command)
{
    return 0x0D0000 | hd_r16(m, 0x0DF2E6 + (uint32_t)command * 2);
}

/* Les 24 bits de conditions d'une entrée, comparés à la situation. Dans une attaque (bits 13 et 14), l'entrée doit prévoir
 * un enchaînement. */
static bool conditions_met(const hd_machine *m, uint16_t fighter, uint32_t entry)
{
    int situation = hd_r16(m, fighter + FT_SITUATION), needed = hd_r16(m, entry);
    if ((situation & 0x6000) && !(needed & 0x6000))
        return false;
    int more = hd_r16(m, entry + 1);
    return (needed & situation) == needed && (more & hd_r16(m, fighter + FT_SITUATION + 1u)) == more;
}

/* $0D:F05C — S-CPU. La manipulation $0E du personnage 6 ne revient qu'après 480 trames. */
static bool command_cooling(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter) != 6 || hd_r8(m, fighter + FT_COMMAND) != 0x0E)
        return false;
    if (hd_r16(m, fighter + FT_COMMAND_DELAY))
        return true;
    hd_w16(m, fighter + FT_COMMAND_DELAY, 0x1E0);
    return false;
}

/* $0D:EF45 — S-CPU. Le personnage 5 a deux séries d'états qui se suivent, à 6 d'écart. */
static uint8_t command_state(const hd_machine *m, uint16_t fighter, uint8_t state)
{
    int now = hd_r8(m, fighter + FT_STATE);
    bool series = (now >= 0xA5 && now < 0xA8) || (now >= 0xAE && now < 0xB1);
    return hd_r8(m, fighter) == 5 && series ? (uint8_t)(now + 6) : state;
}

/* $0F:B420 — S-CPU. L'état $9D ramène dans le décor. */
static void keep_in_stage(hd_machine *m, uint16_t fighter)
{
    uint16_t x = hd_r16(m, fighter + FT_X_INT);
    if (hd_r8(m, fighter + FT_STATE) == 0x9D && (x < 0x18 || x >= 0x1E8))
        hd_w16(m, fighter + FT_X_INT, x < 0x18 ? 0x18 : 0x1E8);
}

static void opponent_caught(hd_machine *m, uint16_t other, uint8_t state)
{
    fighter_set_state(m, other, state);
    fighter_stop(m, other);
    fighter_combo_reset(m, other);
}

static void command_start(hd_machine *m, uint16_t fighter, uint32_t entry)
{
    fighter_set_state(m, fighter, command_state(m, fighter, hd_r8(m, entry + 5)));
    hd_w16(m, fighter + FT_COMMAND_SPEED_X, hd_r16(m, fighter + FT_SPEED_X));
    hd_w16(m, fighter + FT_COMMAND_SPEED_Y, hd_r16(m, fighter + FT_SPEED_Y));
    if (hd_r16(m, fighter + FT_STATE) != 0x09A9)
        fighter_attack_start(m, fighter);
    fighter_stop(m, fighter);
    keep_in_stage(m, fighter);
    int cost = hd_r8(m, entry + 3);
    if (cost && !hd_r8(m, G_DEMO) && hd_r8(m, G_GAME_TYPE) != 3) {
        int left = (int16_t)(hd_r16(m, fighter + FT_KI) - cost);
        hd_w16(m, fighter + FT_KI, left > 0 ? left : 1);       /* une technique ne peut pas tuer son auteur */
    }
    int caught = hd_r8(m, entry + 6);
    if (caught) {
        fighter_beam_end(m, fighter_opponent(fighter));
        opponent_caught(m, fighter_opponent(fighter), (uint8_t)caught);
    }
    if (hd_r8(m, fighter) != 6 || hd_r8(m, fighter + FT_COMMAND) != 0x0C)
        hd_w8(m, fighter + FT_LATE_COMMAND, 2);
}

/* $0D:EDF8 — S-CPU. Cherche, de la dernière à la première, une manipulation possible et terminée dans les 5 dernières
 * trames, et la lance. */
bool command_match(hd_machine *m, uint16_t fighter)
{
    uint16_t newest = input_history_back(fighter, history_next_place(m, fighter));
    int place = command_list_select(m, fighter);
    uint32_t list = hd_r24(m, fighter + FT_COMMAND_LIST);
    for (; place >= 0; place -= 8) {
        uint32_t entry = list + (uint32_t)place - 4;
        int command = hd_r8(m, entry + 4);
        if (command & 0x80)
            continue;
        hd_w8(m, fighter + FT_COMMAND, command);
        if (command_blocked_by_object(m, fighter, (uint8_t)command) || !conditions_met(m, fighter, entry))
            continue;
        uint32_t sequence = sequence_of(m, command);
        int buttons = hd_r16(m, sequence) & ATTACKS, tries = 5;
        uint16_t at = newest;
        while (tries && (new_at(m, at) & buttons) != buttons) {
            at = input_history_back(fighter, at);
            tries--;
        }
        if (!tries || !command_sequence_done(m, fighter, sequence, newest, at) || command_cooling(m, fighter))
            continue;
        command_start(m, fighter, entry);
        return true;
    }
    return false;
}

/* $0D:F085 — S-CPU. Au tout début d'une attaque, les prises $17 et $18 peuvent encore la remplacer : les boutons sont tenus,
 * et non plus nouveaux. */
bool command_follow_up(hd_machine *m, uint16_t fighter)
{
    uint16_t newest = input_history_back(fighter, history_next_place(m, fighter));
    int place = command_list_select(m, fighter);
    uint32_t list = hd_r24(m, fighter + FT_COMMAND_LIST);
    for (; place >= 0; place -= 8) {
        uint32_t entry = list + (uint32_t)place - 4;
        int command = hd_r8(m, entry + 4);
        if ((command != 0x17 && command != 0x18) || !conditions_met(m, fighter, entry))
            continue;
        uint32_t sequence = sequence_of(m, command);
        int buttons = hd_r16(m, sequence) & 0xC1C0;
        if ((held_at(m, newest) & buttons) != buttons || !command_sequence_done(m, fighter, sequence, newest, newest))
            continue;
        fighter_set_state(m, fighter, hd_r8(m, entry + 5));
        fighter_stop(m, fighter);
        fighter_attack_start(m, fighter);
        hd_w16(m, fighter + FT_LATE_CHARGE, 0);
        int caught = hd_r8(m, entry + 6);
        if (caught)
            opponent_caught(m, fighter_opponent(fighter), (uint8_t)caught);
        return true;
    }
    return false;
}

/* --- Double appui */

/* $0D:FE5D — S-CPU. Vrai si la direction tenue depuis 5 trames a été pressée deux fois. L'original remonte l'historique avec
 * G_HISTORY_FIGHTER sans l'avoir fixé : pour le joueur 2, la recherche peut alors passer à la fin de l'historique du
 * joueur 1. Jamais en vol. */
bool fighter_tapped_twice(const hd_machine *m, uint16_t fighter)
{
    int side = hd_r16(m, fighter + FT_HELD_RAW) & 0x0300;
    if (hd_r8(m, fighter + FT_FACING) & 0x40)
        side ^= 0x0300;
    uint16_t whose = hd_r16(m, G_HISTORY_FIGHTER), at = history_place(m, fighter);
    if (hd_r16(m, G_FLIGHT))
        return false;
    for (int i = 0; i < 5; i++) {
        at = input_history_back(whose, at);
        if (!(held_at(m, at) & side))
            return false;
    }
    int presses = 2;
    for (uint16_t left = hd_r16(m, G_WINDOW);;) {
        if ((new_at(m, at) & side) && !--presses)
            return true;
        if (!--left)
            return false;
        at = input_history_back(whose, at);
    }
}

/* --- Attaques simples */

/* $0D:F983 — S-CPU. Y et B tenus, au sol ou en vol : charge du ki, état $0C ou $71. */
bool fighter_try_charge(hd_machine *m, uint16_t fighter)
{
    bool flight = hd_r8(m, G_FLIGHT);
    if ((hd_r16(m, fighter + FT_HELD_RAW) & BOTH_ATTACKS) != BOTH_ATTACKS || (!flight && hd_r16(m, fighter + FT_Y_INT) != 0xC8))
        return false;
    fighter_set_state(m, fighter, flight ? 0x71 : 0x0C);
    hd_w16(m, fighter + FT_SPEED_X, 0);
    hd_w16(m, fighter + FT_SPEED_Y, 0);
    hd_w8(m, fighter + FT_WORK_0, 0);
    return true;
}

static bool attack_start(hd_machine *m, uint16_t fighter, int state, bool stop)
{
    if (stop) {
        hd_w16(m, fighter + FT_SPEED_X, 0);
        if (hd_r8(m, G_FLIGHT))
            hd_w16(m, fighter + FT_SPEED_Y, 0);
    }
    fighter_set_state(m, fighter, (uint8_t)state);
    fighter_attack_start(m, fighter);
    hd_w16(m, fighter + FT_LATE_CHARGE, 0x0202);
    return true;
}

/* $0D:FEC8 — S-CPU. Coups simples d'après les boutons nouveaux : Y (bit 6) et B (bit 7), puis X et A. De près ou de loin selon la
 * table $3D:9EDB, accroupi, sauté sur place ou en avançant, en vol. */
bool fighter_try_attack(hd_machine *m, uint16_t fighter)
{
    int high = hd_r8(m, fighter + FT_NEW_RAW + 1u), low = hd_r8(m, fighter + FT_NEW_RAW), pad = hd_r8(m, fighter + FT_HELD_RAW + 1u);
    bool flight = hd_r8(m, G_FLIGHT), ground = hd_r16(m, fighter + FT_Y_INT) == 0xC8;
    if (!(high & 0xC0)) {
        if (!(low & 0xC0) || (!flight && !ground))
            return false;
        bool first = low & 0x40;
        int state = first ? (flight ? 0xC4 : 0x9A) : !flight ? 0x9B : pad & 8 ? 0xC5 : pad & 4 ? 0xC7 : 0xC6;
        return attack_start(m, fighter, state, true);
    }
    int second = high & 0x40 ? 0 : 1;
    if (flight)
        return attack_start(m, fighter, ((pad & 15) == (second ? 4 : 8) ? 0xC2 : 0xC0) + second, true);
    if (!ground) {
        if (hd_r8(m, fighter + FT_JUMP_ATTACKS))
            return false;                          /* une seule attaque par saut */
        return attack_start(m, fighter, (hd_r8(m, fighter + FT_SPEED_X + 1u) ? 0x98 : 0x96) + second, false);
    }
    if (pad & 4)
        return attack_start(m, fighter, 0x94 + second, true);
    int reach = hd_r8(m, 0x3D9EDB + hd_r8(m, fighter) * 2u + (uint32_t)second), distance = fighters_distance(m, fighter);
    bool far = distance >= 0xFF || distance >= reach;
    return attack_start(m, fighter, (far ? 0x92 : 0x90) + second, true);
}

/* $0D:DCC2 — S-CPU. Pendant 2 trames après un coup simple, le second bouton transforme encore l'attaque en charge. */
void fighter_late_charge(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_LATE_CHARGE))
        return;
    hd_add8(m, fighter + FT_LATE_CHARGE, -1);
    if (hd_r8(m, G_FLIGHT) || hd_rs16(m, fighter + FT_Y_INT) >= 0xC8)
        fighter_try_charge(m, fighter);
}

/* $0D:DCDF — S-CPU. De même pour une prise. */
void fighter_late_command(hd_machine *m, uint16_t fighter)
{
    if (!hd_r8(m, fighter + FT_LATE_COMMAND))
        return;
    hd_add8(m, fighter + FT_LATE_COMMAND, -1);
    if (hd_r8(m, fighter + FT_STATE) >= 0x90 && hd_r16(m, fighter + FT_STATE_TIME) < 2)
        command_follow_up(m, fighter);
}

/* --- Arrêt sur image */

static bool pressed_lately(hd_machine *m, uint16_t fighter, int buttons)
{
    uint16_t at = history_next_place(m, fighter);
    for (uint16_t left = hd_r16(m, G_WINDOW); ; ) {
        at = input_history_back(fighter, at);
        if (new_at(m, at) & buttons)
            return true;
        if (!--left)
            return false;
    }
}

/* $0D:DDC8 — S-CPU. Coup simple qui suit un état de la liste $0D:DE30. Le masque cherché dans l'historique vient d'un temporaire
 * dont l'original n'a fixé que l'octet bas, à $0D : l'octet haut, en $03, est ce que la routine précédente y a laissé. C'est 0,
 * sauf pour le joueur 2 quand le joueur 1 vient de passer par fighter_freeze_step avec un bouton nouveau. */
static void freeze_attack(hd_machine *m, uint16_t fighter, int mask)
{
    uint32_t list = 0x0D0000 | hd_r16(m, 0x0DDE30 + hd_r8(m, fighter) * 2u);
    int state = hd_r8(m, fighter + FT_STATE), s;
    hd_w16(m, G_HISTORY_FIGHTER, fighter);
    while ((s = hd_r8(m, list)) != 0xFF && s != state)
        list++;
    if (s == 0xFF || pressed_lately(m, fighter, mask))
        return;
    if (fighter_try_attack(m, fighter))
        hd_w16(m, fighter + FT_LATE_CHARGE, 0);
}

/* $0D:DD39 — S-CPU. Pendant l'arrêt sur image : riposte après une garde, attaque à deux boutons ou enchaînement. Quand le
 * bouton a déjà été pressé, l'original rend dans X un index d'historique ; ses deux appelants rechargent X aussitôt. */
void fighter_freeze_step(hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    if (state == 0x0E || state == 0x10 || state == 0x12 || state == 0x73) {
        if (command_match(m, fighter)) {
            hd_w8(m, G_FIGHT_STEP, 0x11);
            hd_w8(m, I_FREEZE, 0x38);
        }
        return;
    }
    if (state >= 0x94) {
        if (hd_r8(m, fighter + FT_NEW_RAW + 1u) & 0xC0)
            freeze_attack(m, fighter, hd_r8(m, 0x03) << 8 | 0x0D);
        return;
    }
    if (state >= 0x0D && state < 0x90)
        return;
    int buttons = hd_r16(m, fighter + FT_NEW_RAW) & BOTH_ATTACKS;
    hd_w16(m, G_HISTORY_FIGHTER, fighter);
    if (hd_r16(m, fighter + FT_Y_INT) < 0xC8 || !buttons)
        return;
    if (buttons != BOTH_ATTACKS)
        hd_w8(m, 0x03, (buttons ^ BOTH_ATTACKS) >> 8);     /* relu par l'autre combattant, dans la même trame */
    if (buttons == BOTH_ATTACKS || pressed_lately(m, fighter, buttons ^ BOTH_ATTACKS)) {
        fighter_set_state(m, fighter, 0xA3);
        fighter_attack_start(m, fighter);
        return;
    }
    freeze_attack(m, fighter, (buttons ^ BOTH_ATTACKS) | 0x0D);
}
