#include "commands.h"
#include "computer.h"
#include "fighter.h"
#include "game.h"
#include "object_tools.h"

enum { HELD_LOW = FT_HELD_RAW, HELD_HIGH = FT_HELD_RAW + 1, NEW_LOW = FT_NEW_RAW, NEW_HIGH = FT_NEW_RAW + 1 };

/* --- Outils des étapes */

/* Une direction est écrite pour quelqu'un qui regarde à droite. */
static int mirrored(int buttons, bool left)
{
    return left ? buttons ^ (PAD_LEFT | PAD_RIGHT) : buttons;
}

/* $2A:BBB0 — S-CPU. Tient une direction, selon le côté regardé. */
void ai_hold_ahead(hd_machine *m, uint16_t fighter, uint8_t buttons)
{
    hd_w8(m, fighter + HELD_HIGH, mirrored(buttons, hd_r8(m, fighter + FT_FACING) & 0x40));
}

/* $2A:BEFC — S-CPU. Tient une direction, selon le côté où est l'adversaire. */
void ai_hold_toward(hd_machine *m, uint16_t fighter, uint8_t buttons)
{
    int away = hd_r16(m, fighter_opponent(fighter) + (uint32_t)FT_X_INT) - hd_r16(m, fighter + FT_X_INT);
    hd_w8(m, fighter + HELD_HIGH, mirrored(buttons, away & 0x8000));
}

/* $2A:BBC4 — S-CPU. Joue d'un coup toute une manipulation : chaque mot de la suite $2A:BC2E entre dans l'historique comme une trame.
 * Bits 0 et 1 : boutons nouveaux, ou nouveaux et tenus ; sinon seulement tenus. */
void ai_play_sequence(hd_machine *m, uint16_t fighter, uint8_t sequence)
{
    uint32_t at = 0x2A0000 | hd_r16(m, 0x2ABC2E + sequence * 2u);
    for (int word; (word = hd_r16(m, at)) != 0xFFFF; at += 2) {
        if (hd_r8(m, fighter + FT_FACING) & 0x40)
            word ^= (PAD_LEFT | PAD_RIGHT) << 8;
        int buttons = word & 0xFFF0;
        if (word & 3) {
            hd_w16(m, fighter + FT_NEW_RAW, buttons);
            hd_w16(m, fighter + FT_NEW, buttons);
        }
        if (!(word & 1)) {
            hd_w16(m, fighter + FT_HELD_RAW, buttons);
            hd_w16(m, fighter + FT_HELD, buttons);
        }
        input_history_push(m, fighter);
    }
}

/* $2A:C00E — S-CPU. Étape suivante. Le niveau et le hasard peuvent aussi faire abandonner l'action pour une autre. */
void ai_next_step(hd_machine *m, uint16_t fighter)
{
    hd_add8(m, fighter + FT_STATE_COUNT, 1);
    if (ai_answer_object(m, fighter) || ai_ignores_opponent(m, fighter))
        return;
    int level = hd_r8(m, fighter + FT_LEVEL);
    random_step(m);
    if ((hd_r8(m, G_RANDOM) & 15) < (level == 0 ? 2 : level == 1 ? 4 : level == 2 ? 8 : 14)) {
        fighter_combo_reset(m, fighter);
        ai_choose(m, fighter);
    }
}

/* $2A:BF4B — S-CPU. Pendant l'arrêt sur image d'un coup porté, enchaîne si le niveau l'ose. */
void ai_next_step_if_frozen(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, I_FREEZE) == 6 && ai_dares(m, fighter))
        hd_add8(m, fighter + FT_STATE_COUNT, 1);
}

/* $2A:BB8A — S-CPU. Commence une action. */
void ai_action_set(hd_machine *m, uint16_t fighter, uint8_t action)
{
    hd_w8(m, fighter + FT_AI_ACTION, action);
    hd_w8(m, fighter + FT_STATE_COUNT, 0);
    hd_w16(m, fighter + FT_AI_STEP_TIME, 0);
    hd_w8(m, fighter + FT_AI_FLAGS, 0x80);
}

/* --- Étapes */

typedef struct step step;
typedef void step_function(hd_machine *m, uint16_t fighter, const step *s);
struct step {
    uint16_t at;               /* adresse dans la banque $2A */
    step_function *run;
    uint8_t limit;             /* durée en trames de l'action ; ou phase notée en FT_AI_WAITED */
    uint8_t high, low;         /* boutons des deux octets, ou numéro de suite */
    uint16_t table;            /* une valeur par personnage */
};

static bool time_left(const hd_machine *m, uint16_t fighter, int limit)
{
    return limit >= hd_r8(m, fighter + FT_AI_STEP_TIME);
}

static uint8_t by_character(const hd_machine *m, uint16_t fighter, uint16_t table)
{
    return hd_r8(m, (0x2A0000u | table) + hd_r8(m, fighter));
}

static bool at_rest(const hd_machine *m, uint16_t fighter)
{
    return hd_r8(m, fighter + FT_STATE) == (hd_r8(m, G_FLIGHT) ? 0x60 : 0);
}

/* Boutons frappés : nouveaux et tenus à la fois. */
static void hit_high(hd_machine *m, uint16_t fighter, int buttons)
{
    hd_w8(m, fighter + HELD_HIGH, buttons);
    hd_w8(m, fighter + NEW_HIGH, buttons);
}

static void wait_for(hd_machine *m, uint16_t fighter, const step *s)
{
    if (!time_left(m, fighter, s->limit))
        ai_next_step(m, fighter);
}

/* La comparaison de l'original est à l'envers : l'étape passe aussitôt, au lieu de tenir « bas » 90 trames. */
static void crouch_late(hd_machine *m, uint16_t fighter, const step *s)
{
    if (time_left(m, fighter, s->limit))
        ai_next_step(m, fighter);
    else
        hd_w8(m, fighter + HELD_HIGH, s->high);
}

static void recharge(hd_machine *m, uint16_t fighter, const step *s)
{
    if (time_left(m, fighter, s->limit))
        hd_w16(m, fighter + FT_HELD_RAW, (PAD_B | PAD_Y) << 8);
    else
        ai_next_step(m, fighter);
}

static void walk(hd_machine *m, uint16_t fighter, const step *s)
{
    if (time_left(m, fighter, s->limit))
        ai_hold_toward(m, fighter, s->high);
    else
        ai_next_step(m, fighter);
}

/* Recule, donc garde ; accroupi contre une attaque basse, au sol seulement. */
static void guard(hd_machine *m, uint16_t fighter, const step *s)
{
    if (!time_left(m, fighter, s->limit))
        ai_next_step(m, fighter);
    else if (!hd_r8(m, G_FLIGHT) && ai_opponent_doing(m, fighter_opponent(fighter)) == DOING_LOW_ATTACK)
        ai_hold_toward(m, fighter, PAD_LEFT | PAD_DOWN);
    else
        ai_hold_toward(m, fighter, PAD_LEFT);
}

/* Garde accroupi, sauf contre un genre d'action qu'aucun état ne porte. */
static void guard_low(hd_machine *m, uint16_t fighter, const step *s)
{
    if (!time_left(m, fighter, s->limit))
        ai_next_step(m, fighter);
    else if (ai_opponent_doing(m, fighter_opponent(fighter)) == DOING_0B)
        ai_hold_toward(m, fighter, PAD_LEFT);
    else
        ai_hold_toward(m, fighter, PAD_LEFT | PAD_DOWN);
}

/* Se déplace dans une direction ; le temps écoulé, l'action entière est finie. */
static void travel(hd_machine *m, uint16_t fighter, const step *s)
{
    if (!time_left(m, fighter, s->limit)) {
        fighter_combo_reset(m, fighter);
        return;
    }
    ai_hold_ahead(m, fighter, s->high);
    if (s->low)
        hd_w8(m, fighter + HELD_LOW, s->low);
}

static void until_rest(hd_machine *m, uint16_t fighter, const step *s)
{
    (void)s;
    if (at_rest(m, fighter))
        ai_next_step(m, fighter);
}

static void finish(hd_machine *m, uint16_t fighter, const step *s)
{
    (void)s;
    fighter_combo_reset(m, fighter);
}

static void jump(hd_machine *m, uint16_t fighter, const step *s)
{
    if (s->high == PAD_UP)
        hd_w8(m, fighter + HELD_HIGH, PAD_UP);
    else
        ai_hold_ahead(m, fighter, s->high);
}

/* Dos au mur, à moins de 64 points du bord : l'étape saute ou bondit vers l'avant plutôt que vers l'arrière. */
static bool cornered(const hd_machine *m, uint16_t fighter)
{
    int x = hd_r16(m, fighter + FT_X_INT);
    return hd_r8(m, fighter + FT_FACING) & 0x40 ? x >= 0x1C0 : x < 0x40;
}

static void jump_away(hd_machine *m, uint16_t fighter, const step *s)
{
    ai_step(m, fighter, cornered(m, fighter) ? 0xE633 : s->table);
}

static void play(hd_machine *m, uint16_t fighter, const step *s)
{
    ai_play_sequence(m, fighter, s->low);
}

static void play_own(hd_machine *m, uint16_t fighter, const step *s)
{
    ai_play_sequence(m, fighter, by_character(m, fighter, s->table));
}

static void leap_away(hd_machine *m, uint16_t fighter, const step *s)
{
    ai_step(m, fighter, cornered(m, fighter) ? 0xE668 : s->table);
}

/* Un bouton, et l'autre avec lui quand le hasard donne zéro sur trois bits. */
static void hit_one_or_two(hd_machine *m, uint16_t fighter, const step *s)
{
    hit_high(m, fighter, hd_r8(m, G_RANDOM) & 0x54 ? s->high : PAD_B | PAD_Y);
}

/* Frappe un bouton une fois passé un délai, commun ou propre au personnage. */
static void hit_after(hd_machine *m, uint16_t fighter, const step *s)
{
    if (!time_left(m, fighter, s->table ? by_character(m, fighter, s->table) : s->limit))
        hit_high(m, fighter, s->high);
}

/* Frappe un bouton en tenant une direction. */
static void hit_with(hd_machine *m, uint16_t fighter, const step *s)
{
    hd_w8(m, fighter + HELD_HIGH, s->high);
    hd_w8(m, fighter + NEW_HIGH, s->high & (PAD_B | PAD_Y));
}

static void hit_x(hd_machine *m, uint16_t fighter, const step *s)
{
    hd_w8(m, fighter + HELD_LOW, s->low);
    hd_w8(m, fighter + NEW_LOW, s->low);
}

static void hit_a(hd_machine *m, uint16_t fighter, const step *s)
{
    if (s->high)
        hd_w8(m, fighter + HELD_HIGH, s->high);
    hd_w8(m, fighter + NEW_LOW, PAD_A);
}

/* Coup qui projette dans un autre décor : une des trois directions au hasard. */
static void play_launcher(hd_machine *m, uint16_t fighter, const step *s)
{
    int random = hd_r8(m, G_RANDOM);
    (void)s;
    ai_play_sequence(m, fighter, random < 0x55 ? 0x24 : random < 0xAA ? 0x20 : 0x1C);
}

/* Attend la fin d'une attaque, ou qu'elle porte, pour enchaîner. */
static void follow(hd_machine *m, uint16_t fighter, const step *s)
{
    (void)s;
    if (ai_long_attack(m, fighter))
        return;
    if (at_rest(m, fighter))
        ai_next_step(m, fighter);
    else
        ai_next_step_if_frozen(m, fighter);
}

/* La technique suit dans la table le délai de chaque personnage. */
static void play_own_after(hd_machine *m, uint16_t fighter, const step *s)
{
    if (!time_left(m, fighter, by_character(m, fighter, s->table)))
        ai_play_sequence(m, fighter, by_character(m, fighter, (uint16_t)(s->table + 10)));
}

/* Adresse, comportement, durée ou valeur notée, boutons, table. */
static const step STEPS[] = {
    { 0xE33E, wait_for, 0x78, 0, 0, 0 }, { 0xE34B, crouch_late, 0x5A, PAD_DOWN, 0, 0 },
    { 0xE35E, recharge, 0xF0, 0, 0, 0 }, { 0xE362, recharge, 0x78, 0, 0, 0 },
    { 0xE37A, guard, 0x96, 0, 0, 0 }, { 0xE37E, guard, 0x3C, 0, 0, 0 },
    { 0xE3AC, guard_low, 0x96, 0, 0, 0 }, { 0xE3B0, guard_low, 0x3C, 0, 0, 0 },
    { 0xE3D9, walk, 0x1E, PAD_RIGHT, 0, 0 }, { 0xE3DD, walk, 0x3C, PAD_RIGHT, 0, 0 },
    { 0xE3E1, walk, 0x5A, PAD_RIGHT, 0, 0 }, { 0xE3E5, walk, 0x78, PAD_RIGHT, 0, 0 },
    { 0xE3FA, walk, 0x1E, PAD_LEFT, 0, 0 }, { 0xE3FE, walk, 0x3C, PAD_LEFT, 0, 0 },
    { 0xE402, walk, 0x5A, PAD_LEFT, 0, 0 }, { 0xE406, walk, 0x78, PAD_LEFT, 0, 0 },
    { 0xE41B, travel, 0x1E, PAD_RIGHT, PAD_R, 0 }, { 0xE41F, travel, 0x3C, PAD_RIGHT, PAD_R, 0 },
    { 0xE423, travel, 0x5A, PAD_RIGHT, PAD_R, 0 }, { 0xE427, travel, 0x78, PAD_RIGHT, PAD_R, 0 },
    { 0xE440, travel, 0x1E, PAD_LEFT, PAD_L, 0 }, { 0xE444, travel, 0x3C, PAD_LEFT, PAD_L, 0 },
    { 0xE448, travel, 0x5A, PAD_LEFT, PAD_L, 0 }, { 0xE44C, travel, 0x78, PAD_LEFT, PAD_L, 0 },
    { 0xE465, travel, 0x3C, PAD_UP, 0, 0 }, { 0xE469, travel, 0x1E, PAD_UP, 0, 0 },
    { 0xE47E, travel, 0x3C, PAD_UP | PAD_RIGHT, 0, 0 }, { 0xE482, travel, 0x1E, PAD_UP | PAD_RIGHT, 0, 0 },
    { 0xE497, travel, 0x3C, PAD_RIGHT, 0, 0 }, { 0xE49B, travel, 0x1E, PAD_RIGHT, 0, 0 },
    { 0xE4B0, travel, 0x3C, PAD_DOWN | PAD_RIGHT, 0, 0 }, { 0xE4B4, travel, 0x1E, PAD_DOWN | PAD_RIGHT, 0, 0 },
    { 0xE4C9, travel, 0x3C, PAD_DOWN, 0, 0 }, { 0xE4CD, travel, 0x1E, PAD_DOWN, 0, 0 },
    { 0xE4E2, travel, 0x3C, PAD_DOWN | PAD_LEFT, 0, 0 }, { 0xE4E6, travel, 0x1E, PAD_DOWN | PAD_LEFT, 0, 0 },
    { 0xE4FB, travel, 0x3C, PAD_LEFT, 0, 0 }, { 0xE4FF, travel, 0x1E, PAD_LEFT, 0, 0 },
    { 0xE514, travel, 0x3C, PAD_UP | PAD_LEFT, 0, 0 }, { 0xE518, travel, 0x1E, PAD_UP | PAD_LEFT, 0, 0 },
    { 0xE52D, travel, 0x3C, PAD_UP, PAD_L, 0 }, { 0xE531, travel, 0x1E, PAD_UP, PAD_L, 0 },
    { 0xE54A, travel, 0x3C, PAD_UP | PAD_RIGHT, PAD_L, 0 }, { 0xE54E, travel, 0x1E, PAD_UP | PAD_RIGHT, PAD_L, 0 },
    { 0xE567, travel, 0x3C, PAD_RIGHT, PAD_L, 0 }, { 0xE56B, travel, 0x1E, PAD_RIGHT, PAD_L, 0 },
    { 0xE584, travel, 0x3C, PAD_DOWN | PAD_RIGHT, PAD_L, 0 }, { 0xE588, travel, 0x1E, PAD_DOWN | PAD_RIGHT, PAD_L, 0 },
    { 0xE5A1, travel, 0x3C, PAD_DOWN, PAD_L, 0 }, { 0xE5A5, travel, 0x1E, PAD_DOWN, PAD_L, 0 },
    { 0xE5BE, travel, 0x3C, PAD_DOWN | PAD_LEFT, PAD_L, 0 }, { 0xE5C2, travel, 0x1E, PAD_DOWN | PAD_LEFT, PAD_L, 0 },
    { 0xE5DB, travel, 0x3C, PAD_LEFT, PAD_L, 0 }, { 0xE5DF, travel, 0x1E, PAD_LEFT, PAD_L, 0 },
    { 0xE5F8, travel, 0x3C, PAD_UP | PAD_LEFT, PAD_L, 0 }, { 0xE5FC, travel, 0x1E, PAD_UP | PAD_LEFT, PAD_L, 0 },
    { 0xE615, until_rest, 0, 0, 0, 0 }, { 0xE62C, finish, 0, 0, 0, 0 },
    { 0xE633, jump, 6, PAD_UP | PAD_RIGHT, 0, 0 }, { 0xE63E, jump, 5, PAD_UP, 0, 0 },
    { 0xE647, jump_away, 0, 0, 0, 0xE65D }, { 0xE65D, jump, 7, PAD_UP | PAD_LEFT, 0, 0 },
    { 0xE668, play, 8, 0, 0x40, 0 }, { 0xE673, leap_away, 0, 0, 0, 0xE689 }, { 0xE689, play, 9, 0, 0x41, 0 },
    { 0xE694, hit_one_or_two, 0, PAD_Y, 0, 0 }, { 0xE6AB, hit_after, 4, PAD_Y, 0, 0 }, { 0xE6AF, hit_after, 0, PAD_Y, 0, 0xE6BB },
    { 0xE6C5, hit_after, 0, PAD_Y, 0, 0xE6D1 }, { 0xE6DB, hit_after, 0, PAD_Y, 0, 0xE6E7 },
    { 0xE6FE, hit_one_or_two, 0, PAD_B, 0, 0 }, { 0xE715, hit_after, 4, PAD_B, 0, 0 }, { 0xE719, hit_after, 0, PAD_B, 0, 0xE725 },
    { 0xE72F, hit_after, 0, PAD_B, 0, 0xE73B }, { 0xE745, hit_after, 0, PAD_B, 0, 0xE751 },
    { 0xE768, hit_with, 0, PAD_Y | PAD_DOWN, 0, 0 }, { 0xE773, hit_with, 0, PAD_Y | PAD_UP, 0, 0 },
    { 0xE77E, hit_with, 0, PAD_B | PAD_DOWN, 0, 0 }, { 0xE789, hit_x, 0, 0, PAD_X, 0 }, { 0xE792, play_launcher, 0, 0, 0, 0 },
    { 0xE7B5, hit_a, 0, 0, 0, 0 }, { 0xE7BC, hit_a, 0, PAD_UP, 0, 0 }, { 0xE7C7, hit_a, 0, PAD_DOWN, 0, 0 },
    { 0xE7D2, play, 0, 0, 0x2E, 0 }, { 0xE7DB, follow, 0, 0, 0, 0 }, { 0xE7FE, play, 0, 0, 0x1B, 0 },
    { 0xE807, play_own, 0, 0, 0, 0xE818 }, { 0xE822, play_own_after, 0, 0, 0, 0xE83F }, { 0xE853, play_own_after, 0, 0, 0, 0xE870 },
    { 0xE884, play_own, 0x96, 0, 0, 0xE897 }, { 0xE8A1, play_own, 0x96, 0, 0, 0xE8B4 }, { 0xE8BE, play_own, 0x96, 0, 0, 0xE8D1 },
    { 0xE8DB, play_own, 0x96, 0, 0, 0xE8EE }, { 0xE8F8, play_own, 0x96, 0, 0, 0xE90B }, { 0xE915, play_own, 0x96, 0, 0, 0xE928 },
    { 0xE932, play_own, 0x96, 0, 0, 0xE945 }, { 0xE94F, play_own, 0x96, 0, 0, 0xE962 }, { 0xE96C, play_own, 0x96, 0, 0, 0xE97F },
    { 0xE989, play_own, 0x96, 0, 0, 0xE99C }, { 0xE9A6, play_own, 0x96, 0, 0, 0xE9B9 }, { 0xE9C3, play_own, 0x96, 0, 0, 0xE9D6 },
    { 0xE9E0, play_own, 0x96, 0, 0, 0xE9F3 }, { 0xE9FD, play_own, 0x96, 0, 0, 0xEA10 }, { 0xEA1A, play_own, 0x96, 0, 0, 0xEA2D },
    { 0xEA37, play_own, 0x96, 0, 0, 0xEA4A }, { 0xEA54, play_own, 0x96, 0, 0, 0xEA67 },
};

static bool notes_wait(const step *s)
{
    return s->run == jump || s->run == play || s->run == play_own;
}

/* $2A:E33E à $2A:EA7D — S-CPU. Une trame d'une étape, désignée par son adresse. */
void ai_step(hd_machine *m, uint16_t fighter, uint16_t at)
{
    for (unsigned i = 0; i < sizeof STEPS / sizeof *STEPS; i++) {
        if (STEPS[i].at == at) {
            STEPS[i].run(m, fighter, &STEPS[i]);
            if (STEPS[i].run != jump_away && STEPS[i].run != leap_away)
                hd_w8(m, fighter + FT_AI_WAITED, notes_wait(&STEPS[i]) ? STEPS[i].limit : 0);
            return;
        }
    }
}

/* $2A:C07A à $2A:E338 — S-CPU. Les 207 actions. 206 sont le même fragment, suivi de la table de ses étapes ; leur nombre est dans son
 * instruction `cmp`. Après la dernière étape, l'action est finie. La dernière action, $2A:E338, ne fait rien d'autre que finir. */
void ai_action(hd_machine *m, uint16_t fighter, uint32_t action)
{
    int rank = hd_r8(m, fighter + FT_STATE_COUNT);
    if (action == 0x2AE338 || rank >= hd_r16(m, action + 8))
        fighter_combo_reset(m, fighter);
    else
        ai_step(m, fighter, hd_r16(m, action + 0x21 + (uint32_t)rank * 2));
}

/* $2A:AE3C — S-CPU. Une trame de l'action en cours, table $2A:AE91 : 256 actions au sol, puis 256 en vol. */
void ai_action_run(hd_machine *m, uint16_t fighter)
{
    if (!(hd_r8(m, fighter + FT_AI_FLAGS) & 0xC0))
        return;
    if (!hd_r16(m, fighter + FT_AI_STEP_TIME) && (hd_r8(m, G_FRAME) & 15) < 6) {       /* change peut-être déjà d'avis */
        hd_add8(m, fighter + FT_STATE_COUNT, -1);
        ai_next_step(m, fighter);
    }
    hd_add16(m, fighter + FT_AI_STEP_TIME, 1);
    for (uint32_t i = FT_NEW_RAW; i < FT_HELD + 2; i += 2)
        hd_w16(m, fighter + i, 0);
    uint32_t number = hd_r8(m, fighter + FT_AI_ACTION) | (hd_r8(m, G_FLIGHT) ? 0x100u : 0);
    ai_action(m, fighter, 0x2A0000 | hd_r16(m, 0x2AAE91 + number * 2));
}
