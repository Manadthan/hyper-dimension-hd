#include "computer.h"
#include "fighter.h"
#include "game.h"
#include "object_tools.h"
#include "objects.h"

static int by_level(const hd_machine *m, uint16_t fighter, int level_0, int level_1, int level_2, int level_3)
{
    int level = hd_r8(m, fighter + FT_LEVEL);
    return level == 0 ? level_0 : level == 1 ? level_1 : level == 2 ? level_2 : level_3;
}

static int chance(hd_machine *m)
{
    random_step(m);
    return hd_r8(m, G_RANDOM);
}

static bool on_the_ground_again(int state)
{
    return state == 0x40 || state == 0x84;
}

static void push_a(hd_machine *m, uint16_t fighter) { hd_w8(m, fighter + FT_NEW_RAW, PAD_A); }

/* --- Ce que l'ordinateur observe */

/* $2A:B62D (adversaire) et $2A:B65F (projectile) — S-CPU. Éloignement horizontal de 0 à 3, `x` étant l'adresse de la position. */
int ai_distance(const hd_machine *m, uint16_t fighter, uint32_t x)
{
    int far = (int16_t)(hd_r16(m, x) - hd_r16(m, fighter + FT_X_INT));
    far = far < 0 ? -far : far;
    return far < 0x3F ? 0 : far < 0x7F ? 1 : far < 0xBF ? 2 : 3;
}

/* $2A:B9A5 (adversaire) et $2A:BA17 (projectile) — S-CPU. En vol, place par rapport à soi : 0 à 2 au-dessus, 3 et 4 à la même
 * hauteur, 5 à 7 au-dessous, du plus près au plus loin. */
int ai_position(hd_machine *m, uint16_t fighter, uint32_t x, uint32_t y)
{
    int far = (int16_t)(hd_r16(m, x) - hd_r16(m, fighter + FT_X_INT));
    far = far < 0 ? -far : far;
    int own = hd_r16(m, fighter + FT_Y_INT), other = hd_r16(m, y);
    if ((other < own ? own - other : other - own) < 0x20)
        return far >= 0x60 ? 4 : 3;
    return (other < own ? 0 : 5) + (far >= 0x80 ? 2 : far >= 0x30 ? 1 : 0);
}

/* $2A:B691 — S-CPU. */
bool ai_much_ki(const hd_machine *m, uint16_t fighter)
{
    return hd_r16(m, fighter + FT_KI) >= 0x51;
}

static int half_byte(int pair, int state)
{
    return state & 1 ? pair >> 4 & 15 : pair & 15;
}

/* $2A:B6A5 — S-CPU. Ce que fait l'adversaire : un demi-octet par état, table commune $2A:B719 puis, à partir de l'état $90, une
 * par personnage ($2A:B761). */
int ai_opponent_doing(hd_machine *m, uint16_t opponent)
{
    int state = hd_r8(m, opponent + FT_STATE);
    if (state < 0x90) {
        int doing = half_byte(hd_r8(m, 0x2AB719 + (uint32_t)state / 2), state);
        return doing == DOING_KNOCKED_UP && hd_r16(m, opponent + FT_Y_INT) >= 0xB0 ? DOING_DOWN : doing;
    }
    uint32_t table = 0x2A0000 | hd_r16(m, 0x2AB761 + (hd_r8(m, opponent) & 15) * 2u);
    int doing = half_byte(hd_r8(m, table + (uint32_t)(state - 0x90) / 2), state);
    return doing == DOING_AIR_RISING && hd_rs16(m, opponent + FT_SPEED_Y) >= 0 ? DOING_AIR_FALLING : doing;
}

/* $2A:BA89 — S-CPU. Genre d'un projectile, tables $2A:BAAE par famille. */
uint8_t ai_object_sort(hd_machine *m, uint16_t object)
{
    uint32_t table = 0x2A0000 | hd_r16(m, 0x2ABAAE + (hd_r8(m, object) & 15) * 2u);
    return hd_r8(m, table + hd_r8(m, object + OB_NUMBER));
}

/* $2A:B38F — S-CPU. Vrai si l'adversaire tourne le dos, ou si son état n'appelle pas de réponse (bits $2A:B3E5). */
bool ai_ignores_opponent(const hd_machine *m, uint16_t fighter)
{
    uint16_t opponent = fighter_opponent(fighter);
    int facing = hd_r8(m, fighter + FT_FACING), own = hd_r16(m, fighter + FT_X_INT), other = hd_r16(m, opponent + FT_X_INT);
    if (facing == hd_r8(m, opponent + FT_FACING) && (facing & 0x40 ? own >= other : own < other))
        return true;
    int state = hd_r8(m, opponent + FT_STATE);
    return !(hd_r8(m, 0x2AB3E5 + (uint32_t)(state >> 3)) >> (state & 7) & 1);
}

/* $2A:BF5F — S-CPU. Premier projectile de l'adversaire qui peut toucher, ou 0. */
uint16_t ai_object_coming(const hd_machine *m, uint16_t fighter)
{
    for (uint16_t at = fighter == PLAYER_1 ? OBJECTS + OBJECT_SIZE : OBJECTS; at < OBJECTS_END; at += 2 * OBJECT_SIZE) {
        if (object_active(m, at))
            return at;
    }
    return 0;
}

/* $2A:BF97, et $2A:BF8D pour l'adversaire — S-CPU. Le combattant est-il au début d'une longue attaque, listes $2A:BFDB ? Les
 * listes sont des paires état et durée, mais l'original avance de trois octets et lit la durée sur deux : seule la première paire,
 * toujours acceptée, est lue comme il faut. */
bool ai_long_attack(hd_machine *m, uint16_t fighter)
{
    uint32_t list = 0x2A0000 | hd_r16(m, 0x2ABFDB + hd_r8(m, fighter) * 2u);
    for (int state; (state = hd_r8(m, list)) != 0; list += 3) {
        if (state == hd_r8(m, fighter + FT_STATE))
            return hd_r16(m, list + 1) >= hd_r16(m, fighter + FT_STATE_TIME);
    }
    return false;
}

/* $2A:BF1A — S-CPU. Tirage selon le niveau : jamais au niveau 0, puis 4, 8 et 14 fois sur 16. */
bool ai_dares(hd_machine *m, uint16_t fighter)
{
    int odds = by_level(m, fighter, 0, 4, 8, 14);
    return odds && (chance(m) & 15) < odds;
}

/* --- Choix d'une action. Une table par personnage, lignes de quatre actions entre lesquelles le hasard décide. */

static void choose_in(hd_machine *m, uint16_t fighter, int line)
{
    uint32_t table = hd_r24(m, 0x2AB291 + (hd_r8(m, fighter) & 15) * 3u);
    ai_action_set(m, fighter, hd_r8(m, table + (uint32_t)(line + (chance(m) & 3))));
}

/* Fragment répété : les huit places de ai_position, ramenées à quatre. */
static int place(int position)
{
    return position < 1 ? 0 : position == 3 ? 1 : position == 5 || position == 6 ? 2 : 3;
}

static int opponent_distance(const hd_machine *m, uint16_t fighter)
{
    return ai_distance(m, fighter, fighter_opponent(fighter) + (uint32_t)FT_X_INT);
}

static int opponent_position(hd_machine *m, uint16_t fighter)
{
    uint32_t opponent = fighter_opponent(fighter);
    return ai_position(m, fighter, opponent + FT_X_INT, opponent + FT_Y_INT);
}

/* $2A:B405 — S-CPU. Cas général : place et action de l'adversaire, et réserve de ki. */
void ai_choose(hd_machine *m, uint16_t fighter)
{
    int line = hd_r8(m, G_FLIGHT) ? 0x200 + opponent_position(m, fighter) * 0x20 + ai_much_ki(m, fighter) * 0x10
                                  : opponent_distance(m, fighter) * 0x80 + ai_much_ki(m, fighter) * 0x40;
    choose_in(m, fighter, line + ai_opponent_doing(m, fighter_opponent(fighter)) * 4);
}

/* $2A:B47E — S-CPU. Riposte après une garde. */
void ai_choose_after_guard(hd_machine *m, uint16_t fighter)
{
    int line = hd_r16(m, G_FLIGHT) ? 0x310 : 0x300;
    choose_in(m, fighter, line + (hd_r8(m, G_FLIGHT) ? place(opponent_position(m, fighter)) : opponent_distance(m, fighter)) * 4);
}

/* $2A:B4E1 — S-CPU. Un projectile arrive. */
void ai_choose_against_object(hd_machine *m, uint16_t fighter, uint16_t object)
{
    uint32_t x = object + (uint32_t)OB_X, y = object + (uint32_t)OB_Y;
    int line = hd_r8(m, G_FLIGHT) ? 0x3A0 + place(ai_position(m, fighter, x, y)) * 8 : 0x320 + ai_distance(m, fighter, x) * 8;
    choose_in(m, fighter, line + ai_object_sort(m, object) * 0x20 + ai_much_ki(m, fighter) * 4);
}

static void choose_by_place(hd_machine *m, uint16_t fighter, int line)
{
    choose_in(m, fighter, line + (hd_r8(m, G_FLIGHT) ? 0x10 + place(opponent_position(m, fighter)) * 4 : opponent_distance(m, fighter) * 4));
}

/* $2A:B546 et $2A:B597 — S-CPU. Décisions que seules appellent $2A:AE03 et $2A:ADD3, jamais atteintes. */
void ai_choose_calm(hd_machine *m, uint16_t fighter) { choose_by_place(m, fighter, 0x420); }
void ai_choose_bored(hd_machine *m, uint16_t fighter) { choose_by_place(m, fighter, 0x440); }

/* $2A:B5E8 — S-CPU. En retombant après un coup. */
void ai_choose_knocked_up(hd_machine *m, uint16_t fighter)
{
    int action = 0x0F;
    if (!ai_object_coming(m, fighter)) {
        int doing = ai_opponent_doing(m, fighter_opponent(fighter));
        if (doing < DOING_AIR_RISING || doing > DOING_LOW_ATTACK) {
            if (doing == DOING_HIT || doing == DOING_DOWN || !(hd_r8(m, fighter + FT_SITUATION + 2u) & 0x40))
                return;
            action = 0x0D;
        } else if (doing == DOING_LOW_ATTACK) {
            action = 0x11;
        }
    }
    ai_action_set(m, fighter, (uint8_t)action);
}

/* --- Décisions, dans l'ordre où elles sont essayées. Vrai : la décision est prise. */

/* $2A:AA95 — S-CPU. Au sol : appuie sur A pour se relever, d'autant plus vite que le niveau est haut. */
bool ai_hurry_up(hd_machine *m, uint16_t fighter)
{
    if (!on_the_ground_again(hd_r8(m, fighter + FT_STATE)))
        return false;
    if (!(hd_r8(m, G_FRAME) & by_level(m, fighter, 0x0F, 7, 3, 1)))
        push_a(m, fighter);
    return true;
}

/* $2A:AAC7 — S-CPU. Pendant une technique qu'il faut charger, table $2A:AB27 : garde A enfoncé si l'adversaire est loin ou à terre. */
bool ai_hit_when_down(hd_machine *m, uint16_t fighter)
{
    uint32_t list = 0x2A0000 | hd_r16(m, 0x2AAB27 + hd_r8(m, fighter) * 2u);
    int state;
    while ((state = hd_r8(m, list)) != 0 && state != hd_r8(m, fighter + FT_STATE))
        list++;
    if (!state)
        return false;
    int limit = 0x2C;
    if (!on_the_ground_again(hd_r8(m, fighter_opponent(fighter) + (uint32_t)FT_STATE))) {
        int distance = opponent_distance(m, fighter);
        if (distance < 2)
            return false;
        limit = distance == 2 ? 0x20 : 0x2C;
    }
    if (hd_r8(m, fighter + FT_STATE_TIME) >= limit)
        return false;
    push_a(m, fighter);
    hd_w8(m, fighter + FT_HELD_RAW, PAD_A);
    return true;
}

/* $2A:AB59 — S-CPU. Projeté en l'air : choisit quoi faire en retombant, à partir d'une phase propre au personnage ($2A:AB75). */
bool ai_knocked_up(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_STATE) != 0x1F)
        return false;
    if (hd_r8(m, 0x2AAB75 + hd_r8(m, fighter)) < hd_r8(m, fighter + FT_PHASE))
        ai_choose_knocked_up(m, fighter);
    return true;
}

/* $2A:AB7F — S-CPU. Vient de garder un coup : riposte peut-être pendant l'arrêt sur image. */
bool ai_after_guard(hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    if (state != 0x0E && state != 0x10 && state != 0x12 && state != 0x73)
        return false;
    uint16_t opponent = fighter_opponent(fighter);
    if (ai_object_coming(m, fighter) || ai_long_attack(m, opponent) || hd_r8(m, I_FREEZE) != 6)
        return false;
    bool in_the_air = !hd_r8(m, G_FLIGHT) && hd_r16(m, opponent + FT_Y_INT) < 200;
    if (chance(m) >= (in_the_air ? 0x80 : 0xC0) || !ai_dares(m, fighter))
        return false;
    ai_choose_after_guard(m, fighter);
    return true;
}

/* $2A:ABE3 — S-CPU. Coups simultanés, états $FE et $FF : appuie sur A après un délai qui raccourcit avec le niveau. */
bool ai_blow_exchange(hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    if (state < 0xFE)
        return false;
    if (state == 0xFF && hd_r8(m, fighter + FT_FRAME_TIME) == 0xF0 && hd_r8(m, fighter + FT_WORK_3) == by_level(m, fighter, 0x10, 8, 4, 2))
        push_a(m, fighter);
    return true;
}

/* $2A:AC19 — S-CPU. États $E0 à $EA, scènes où chaque joueur choisit un bouton : au hasard entre A et B, puis entre X et Y. */
bool ai_scene_buttons(hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    if (state < 0xE0 || state >= 0xEB)
        return false;
    if (state == 0xE0)
        hd_w8(m, fighter + FT_HELD_RAW + (chance(m) & 0x40 ? 0u : 1u), PAD_A);          /* PAD_B est le même bit */
    else if (state == 0xE5)
        hd_w8(m, fighter + FT_HELD_RAW + (chance(m) & 0x08 ? 0u : 1u), PAD_X);
    return true;
}

/* $2A:AC5B — S-CPU. Au neuvième jeu d'animations et dans l'état $A9 : appuie sur B sans arrêt. */
bool ai_piccolo_scene(hd_machine *m, uint16_t fighter)
{
    if (hd_r16(m, fighter + FT_STATE) != 0x09A9)
        return false;
    hd_w8(m, fighter + FT_HELD_RAW + 1u, PAD_B);
    hd_w8(m, fighter + FT_NEW_RAW + 1u, PAD_B);
    return true;
}

/* $2A:AC75 — S-CPU. Un projectile arrive : réagit au bout de 18, 12, 6 ou 0 trames selon le niveau. */
bool ai_answer_object(hd_machine *m, uint16_t fighter)
{
    hd_add8(m, fighter + FT_AI_OBJECT_TIME, 1);
    int delay = by_level(m, fighter, 0x12, 0x0C, 6, -1);
    uint16_t object;
    if (delay >= hd_r8(m, fighter + FT_AI_OBJECT_TIME) || !(object = ai_object_coming(m, fighter)))
        return false;
    hd_w8(m, fighter + FT_AI_OBJECT_TIME, 0);
    int frame = hd_r8(m, G_FRAME);
    if (frame & 0x21)
        ai_choose_against_object(m, fighter, object);
    else
        ai_action_set(m, fighter, hd_r8(m, G_FLIGHT) ? 0x31 : (frame & 15) < 8 ? 0x0F : 0x48);
    return true;
}

/* $2A:ACCD — S-CPU. À portée de prise au sol, ou si les corps se touchent en vol : 2, 4, 6 ou 8 fois sur 16. Le tirage reste donc
 * inférieur à 8, et l'action $0D, que l'original prévoit à partir de 12 contre un adversaire qui n'attaque pas, n'a jamais lieu. */
bool ai_answer_close(hd_machine *m, uint16_t fighter)
{
    int odds = by_level(m, fighter, 2, 4, 6, 8);
    if ((chance(m) & 15) >= odds)
        return false;
    if (hd_r8(m, G_FLIGHT)) {
        if (!(hd_r8(m, fighter + FT_CONTACTS + 1u) & 4))
            return false;
        ai_action_set(m, fighter, 0x3C);
        return true;
    }
    if (!(hd_r8(m, fighter + FT_SITUATION + 2u) & 0x40))
        return false;
    int doing = ai_opponent_doing(m, fighter_opponent(fighter)), action, frame = hd_r8(m, G_FRAME);
    if (doing == DOING_HIT || doing == DOING_DOWN || doing == DOING_GUARD)
        return false;
    if (doing == DOING_LOW_ATTACK)
        action = frame & 1 ? 0x11 : 0x0D;
    else if (doing >= DOING_AIR_RISING && doing <= DOING_0B)
        action = frame & 0x40 ? 0x0F : 0x0D;
    else
        action = hd_r8(m, 0x2AAD7F + hd_r8(m, fighter));
    ai_action_set(m, fighter, (uint8_t)action);
    return true;
}

/* $2A:AD89 — S-CPU. Toutes les 18, 10, 8 ou 4 trames selon le niveau, choisit une nouvelle action ; plus rarement si l'adversaire est
 * au sol ou recharge. Rend toujours vrai : les deux décisions suivantes de l'original ne servent donc jamais. */
bool ai_choose_often(hd_machine *m, uint16_t fighter)
{
    hd_add8(m, fighter + FT_AI_CHOICE_TIME, 1);
    int state = hd_r8(m, fighter_opponent(fighter) + (uint32_t)FT_STATE);
    bool busy = state == 0x40 || state == 0x7F || state == 0x0C || state == 0x71;
    if ((busy ? 0x40 : by_level(m, fighter, 0x12, 0x0A, 8, 4)) < hd_r8(m, fighter + FT_AI_CHOICE_TIME)) {
        hd_w8(m, fighter + FT_AI_CHOICE_TIME, 0);
        ai_choose(m, fighter);
    }
    return true;
}

/* $2A:ADD3 — S-CPU. Jamais atteinte. Sans action en cours, en cherche une après un long délai. */
bool ai_choose_idle(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_AI_FLAGS) & 0xC0)
        return false;
    hd_add8(m, fighter + FT_AI_IDLE_TIME, 1);
    if (by_level(m, fighter, 0xC0, 0xA0, 0x80, 0x60) >= hd_r8(m, fighter + FT_AI_IDLE_TIME))
        return false;
    hd_w8(m, fighter + FT_AI_IDLE_TIME, 0);
    ai_choose_bored(m, fighter);
    return true;
}

/* $2A:AE03 — S-CPU. Jamais atteinte. Quand l'adversaire ne fait rien depuis longtemps. */
bool ai_choose_rarely(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter_opponent(fighter) + (uint32_t)FT_STATE) >= 0x12) {
        hd_w8(m, fighter + FT_AI_CALM_TIME, 0);
        return false;
    }
    hd_add8(m, fighter + FT_AI_CALM_TIME, 1);
    if (by_level(m, fighter, 0xFA, 0xFF, 0xF0, 0xB4) >= hd_r8(m, fighter + FT_AI_CALM_TIME))
        return false;
    hd_w8(m, fighter + FT_AI_CALM_TIME, 0);
    ai_choose_calm(m, fighter);
    return true;
}

/* $2A:B2AF — S-CPU. L'action en cours continue-t-elle sans être remise en question ? Immobile, le hasard décide ; sinon, elle a un
 * délai de 30, 20, 10 ou 8 trames, sauf pendant un saut où seul compte l'adversaire. */
bool ai_keep_action(hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    bool flight = hd_r8(m, G_FLIGHT);
    if (state == (flight ? 0x60 : 0))
        return by_level(m, fighter, 0x2000, 0x5000, 0xA000, 0xF000) < hd_r16(m, G_RANDOM);
    if (flight ? state >= 0x71 : hd_r16(m, fighter + FT_Y_INT) < 200)
        return flight || ai_ignores_opponent(m, fighter);
    return by_level(m, fighter, 0x1E, 0x14, 0x0A, 8) >= hd_r16(m, fighter + FT_AI_STEP_TIME);
}

/* $2A:AA26 — S-CPU. Une trame de l'ordinateur. */
void ai_update(hd_machine *m, uint16_t fighter)
{
    hd_w16(m, fighter + FT_HELD_RAW, 0);
    hd_w16(m, fighter + FT_NEW_RAW, 0);
    if (ai_hurry_up(m, fighter) || ai_hit_when_down(m, fighter))
        return;
    if (!ai_knocked_up(m, fighter) && !ai_after_guard(m, fighter)) {
        if (ai_blow_exchange(m, fighter) || ai_scene_buttons(m, fighter) || ai_piccolo_scene(m, fighter))
            return;
        if (hd_r8(m, fighter + FT_AI_FLAGS) & 0x80) {
            if (!ai_keep_action(m, fighter) && !ai_answer_close(m, fighter) && !ai_answer_object(m, fighter) &&
                !ai_ignores_opponent(m, fighter))
                ai_choose_often(m, fighter);
        } else if (!ai_answer_object(m, fighter)) {
            ai_choose_often(m, fighter);
        }
    }
    ai_action_run(m, fighter);
}
