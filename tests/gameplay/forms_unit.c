/* Transformations, sur une mémoire fabriquée. Ne demande pas la ROM. */
#include "forms.h"
#include "game.h"

#include <stdio.h>
#include <string.h>

static int failures;
static hd_machine m;
static hd_forms f;
static const hd_form FORM = { .character = 0, .attack = 10, .defense = 5, .hold = 30, .drain = 12, .low_ki = 80 };

#define CHECK(condition) do { if (!(condition)) { failures++; printf("ligne %d : %s\n", __LINE__, #condition); } } while (0)

enum { BOTH = 0x30, KI = 400, GAUGE = 0x66 };

static void begin(void)
{
    memset(&m, 0, sizeof m);
    memset(&f, 0, sizeof f);
    hd_w8(&m, G_MODE, 1);
    hd_w8(&m, G_FIGHT_STEP, 4);
    hd_w8(&m, PLAYER_2, 3);                        /* l'autre ne se transforme pas */
    hd_w16(&m, PLAYER_1 + FT_KI, KI);
    hd_w16(&m, PLAYER_2 + FT_KI, KI);
    hd_w8(&m, PLAYER_1 + FT_ATTACK_BONUS, 3);
    hd_w8(&m, PLAYER_1 + FT_DEFENSE_BONUS, 8);
    forms_set(&f, &FORM, 1);
}

static int attack(void) { return hd_r8(&m, PLAYER_1 + FT_ATTACK_BONUS); }
static int defense(void) { return hd_r8(&m, PLAYER_1 + FT_DEFENSE_BONUS); }
static int ki(void) { return hd_r16(&m, PLAYER_1 + FT_KI); }

/* Le jeu, en bref : de l'état 0 ou $60, Y et B tenus mènent à la recharge, qui avance sa jauge ; relâchés, au repos. */
static void game(uint16_t fighter, int pad)
{
    int state = hd_r8(&m, fighter + FT_STATE);
    hd_w16(&m, fighter + FT_HELD_RAW, pad);
    if (state == 0 || state == 0x60 || state == 0x0C || state == 0x71) {
        bool air = state >= 0x60;
        hd_w8(&m, fighter + FT_STATE, pad == 0xC000 ? air ? 0x71 : 0x0C : air ? 0x60 : 0);
        if (pad == 0xC000)
            hd_add16(&m, fighter + GAUGE, 1);
    }
}

static int given;                                  /* boutons que le jeu a reçus */

static void frames(unsigned count, int held)
{
    for (unsigned i = 0; i < count; i++) {
        bool was = f.players[0].active;
        given = forms_pad(&f, &m, 0, (uint16_t)held);
        int other = forms_pad(&f, &m, 1, (uint16_t)held);
        forms_before(&f, &m);
        CHECK(attack() == (was ? 13 : 3) && defense() == (was ? 13 : 8));
        game(PLAYER_1, given);
        game(PLAYER_2, other);
        forms_after(&f, &m);
        CHECK(other == held && attack() == 3 && defense() == 8 && !hd_r16(&m, PLAYER_1 + GAUGE));      /* entre deux trames, la mémoire du jeu est celle du jeu */
    }
}

static void transform(void)
{
    begin();
    frames(1, 0);
    frames(FORM.hold, BOTH);
    CHECK(f.players[0].active);
}

static void test_command(void)
{
    begin();
    frames(1, 0);
    frames(29, BOTH);
    CHECK(!f.players[0].active && given == 0xC000 && hd_r16(&m, G_HELD_PADS) == 0xC000);
    frames(1, 0);                                  /* relâché trop tôt : tout est à refaire */
    frames(29, BOTH);
    CHECK(!f.players[0].active);
    frames(1, BOTH);
    CHECK(f.players[0].active && !f.players[1].active);
    frames(23, 0);
    CHECK(given == 0xC000);                        /* relâché : la recharge continue un peu, transformé */
    frames(1, 0);
    CHECK(!given);
    transform();
    frames(100, BOTH);
    CHECK(f.players[0].active && given == BOTH);                    /* toujours tenus : ne revient pas aussitôt */
    frames(1, 0);
    frames(30, BOTH);
    CHECK(!f.players[0].active);
}

static void test_what_prevents_it(void)
{
    static const struct { uint16_t address; uint8_t value; } CASES[] = {
        { PLAYER_1 + FT_STATE, 1 }, { PLAYER_1 + FT_STATE, 0x92 }, { I_PAUSE, 1 }, { G_FIGHT_STEP, 0x45 }, { G_MODE, 6 }, { G_DEMO, 1 },
        { PLAYER_1, 2 }, { PLAYER_1 + FT_FLAGS_26, 0x10 }
    };
    for (unsigned i = 0; i < sizeof CASES / sizeof *CASES; i++) {
        begin();
        hd_w8(&m, CASES[i].address, CASES[i].value);
        frames(1, 0);
        frames(60, BOTH);
        CHECK(!f.players[0].active);
    }
    static const int HELD[] = { 0x10, 0x20, 0x0130, 0x8030 };                  /* un seul, ou avec autre chose : c'est la course ou un coup */
    for (unsigned i = 0; i < 4; i++) {
        begin();
        frames(60, HELD[i]);
        CHECK(!f.players[0].active && given == HELD[i]);
    }
    begin();
    frames(20, BOTH);
    hd_w8(&m, PLAYER_1 + FT_STATE, 0x13);          /* touché pendant la recharge */
    frames(1, BOTH);
    CHECK(!f.players[0].active && given == BOTH);
    hd_w8(&m, PLAYER_1 + FT_STATE, 0);
    frames(29, BOTH);
    CHECK(!f.players[0].active);
    begin();
    hd_w16(&m, PLAYER_1 + FT_KI, 80);
    frames(1, 0);
    frames(60, BOTH);
    CHECK(!f.players[0].active && ki() == 80);
    begin();
    hd_w8(&m, PLAYER_1 + FT_STATE, 0x60);          /* en vol, oui */
    frames(1, 0);
    frames(30, BOTH);
    CHECK(f.players[0].active);
}

static void test_cost(void)
{
    transform();
    frames(120, 0);
    CHECK(ki() == KI - 10);
    hd_w8(&m, I_PAUSE, 1);
    frames(120, 0);
    CHECK(ki() == KI - 10);
    hd_w8(&m, I_PAUSE, 0);
    frames(12 * (KI - 10 - 80) - 1, 0);
    CHECK(f.players[0].active && ki() == 81);
    frames(1, 0);
    CHECK(!f.players[0].active && ki() == 80);
    frames(600, 0);
    CHECK(ki() == 80);
    transform();
    hd_w16(&m, PLAYER_1 + FT_KI, 60);              /* un coup le fait passer sous la limite : il revient, sans rien perdre de plus */
    frames(1, 0);
    CHECK(!f.players[0].active && ki() == 60);
}

/* Le combat suivant écrit ses propres bonus pendant la trame, même si ce sont par hasard ceux du combattant transformé. */
static void test_next_fight(void)
{
    for (int bonus = 13; bonus <= 14; bonus++) {
        transform();
        forms_before(&f, &m);
        hd_w8(&m, PLAYER_1 + FT_ATTACK_BONUS, bonus);
        hd_w8(&m, PLAYER_1 + FT_STATE, 0xF8);
        forms_after(&f, &m);
        CHECK(!f.players[0].active && attack() == bonus);
    }
    transform();
    hd_w8(&m, G_FIGHT_STEP, 0x45);                 /* entre deux décors : il le reste, sans rien payer */
    frames(600, BOTH);
    CHECK(f.players[0].active && ki() == KI && given == BOTH);
    hd_w8(&m, G_MODE, 6);
    frames(1, 0);
    CHECK(!f.players[0].active);
}

static void test_nothing_without_a_list(void)
{
    begin();
    forms_set(&f, NULL, 0);
    static hd_machine before;
    before = m;
    hd_w16(&m, PLAYER_1 + FT_HELD_RAW, BOTH);
    hd_w16(&before, PLAYER_1 + FT_HELD_RAW, BOTH);
    for (unsigned i = 0; i < 60; i++) {
        CHECK(forms_pad(&f, &m, 0, BOTH) == BOTH);
        forms_before(&f, &m);
        forms_after(&f, &m);
    }
    CHECK(!memcmp(&before, &m, sizeof m));
    hd_drawing shown = { .formed = { true, true } };
    forms_show(&f, &shown);
    CHECK(!shown.formed[0] && !shown.formed[1]);
    transform();
    forms_show(&f, &shown);
    CHECK(shown.formed[0] && !shown.formed[1]);
    forms_set(&f, NULL, 0);                        /* retour en mode Classic pendant le combat */
    CHECK(!f.players[0].active && attack() == 3);
}

int main(void)
{
    test_command();
    test_what_prevents_it();
    test_cost();
    test_next_fight();
    test_nothing_without_a_list();
    printf(failures ? "%d échec(s)\n" : "transformations : tout est juste\n", failures);
    return failures != 0;
}
