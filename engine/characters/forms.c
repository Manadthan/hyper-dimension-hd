#include "forms.h"
#include "fighter.h"
#include "game.h"
#include "modes.h"

#include <string.h>

enum { STEP_PLAY = 4, SHOULDERS = 0x0030, CHARGE_PAD = 0xC000, COMPUTER = 0x10, STANDING = 0x00, FLYING = 0x60, CHARGE = 0x0C, CHARGE_FLYING = 0x71,
       INTRO = 0xF8, INTRO_FLYING = 0xF9, AFTER = 24, GAUGE = 0x66 };

static uint16_t fighter_at(unsigned player) { return player ? PLAYER_2 : PLAYER_1; }

const hd_form *form_of(const hd_form *list, unsigned count, unsigned character)
{
    for (unsigned i = 0; i < count; i++) {
        if (list[i].character == character)
            return &list[i];
    }
    return NULL;
}

void forms_set(hd_forms *f, const hd_form *list, unsigned count)
{
    if (f->list == list && f->count == count)
        return;
    *f = (hd_forms){ .list = list, .count = count };
}

static int raised(int bonus, int more) { return bonus + more > 255 ? 255 : bonus + more; }

static bool intro(const hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    return state == INTRO || state == INTRO_FLYING;
}

/* Les accès de ce module ne sont pas ceux du jeu : ils ne comptent pas dans sa durée. */
static uint32_t *uncounted(hd_machine *m)
{
    uint32_t *accesses = m->accesses;
    m->accesses = NULL;
    return accesses;
}

void forms_before(hd_forms *f, hd_machine *m)
{
    if (!f->count)
        return;
    uint32_t *accesses = uncounted(m);
    for (unsigned i = 0; i < 2; i++) {
        hd_form_state *s = &f->players[i];
        uint16_t fighter = fighter_at(i);
        const hd_form *form = s->active ? form_of(f->list, f->count, hd_r8(m, fighter)) : NULL;
        s->intro = intro(m, fighter);
        s->active = form;
        if (!form)
            continue;
        s->attack = hd_r8(m, fighter + FT_ATTACK_BONUS);
        s->defense = hd_r8(m, fighter + FT_DEFENSE_BONUS);
        hd_w8(m, fighter + FT_ATTACK_BONUS, raised(s->attack, form->attack));
        hd_w8(m, fighter + FT_DEFENSE_BONUS, raised(s->defense, form->defense));
    }
    m->accesses = accesses;
}

static void bonus_restore(hd_machine *m, uint32_t address, int before, int more)
{
    if (hd_r8(m, address) == raised(before, more))             /* sinon, le jeu vient de l'écrire */
        hd_w8(m, address, before);
}

static void change(hd_form_state *s, bool active)
{
    *s = (hd_form_state){ .active = active };
}

static bool fight_now(const hd_machine *m) { return hd_r8(m, G_MODE) == MODE_FIGHT && !hd_r8(m, G_DEMO); }

static bool playing(const hd_machine *m)
{
    return fight_now(m) && hd_r8(m, G_FIGHT_STEP) == STEP_PLAY && !hd_r8(m, I_PAUSE) && hd_r16(m, PLAYER_1 + FT_KI) && hd_r16(m, PLAYER_2 + FT_KI);
}

static bool in_charge(const hd_machine *m, uint16_t fighter)
{
    int state = hd_r8(m, fighter + FT_STATE);
    return state == CHARGE || state == CHARGE_FLYING;
}

/* L et R tenus seuls, immobile. Dans le jeu d'origine, cela ne fait rien. */
static bool wanted(const hd_form_state *s, const hd_machine *m, uint16_t fighter, const hd_form *form, uint16_t pad)
{
    int state = hd_r8(m, fighter + FT_STATE);
    bool ready = state == STANDING || state == FLYING || (s->charging && in_charge(m, fighter));
    return pad == SHOULDERS && s->released && ready && (s->active || hd_r16(m, fighter + FT_KI) > form->low_ki);
}

uint16_t forms_pad(hd_forms *f, hd_machine *m, unsigned player, uint16_t pad)
{
    if (!f->count)
        return pad;
    uint32_t *accesses = uncounted(m);
    hd_form_state *s = &f->players[player];
    uint16_t fighter = fighter_at(player);
    const hd_form *form = form_of(f->list, f->count, hd_r8(m, fighter));
    s->released |= (pad & SHOULDERS) != SHOULDERS;
    if (form && playing(m) && !(hd_r8(m, fighter + FT_FLAGS_26) & COMPUTER)) {
        s->after = s->after && in_charge(m, fighter) ? (uint16_t)(s->after - 1) : 0;
        s->charging = s->after || wanted(s, m, fighter, form, pad);
    } else if (!hd_r8(m, I_PAUSE)) {
        s->charging = false;
        s->after = 0;
    }
    if (s->charging) {
        pad = (uint16_t)((pad & ~SHOULDERS) | CHARGE_PAD);
        hd_w16(m, G_HELD_PADS + 2 * player, hd_r16(m, G_HELD_PADS + 2 * player) | CHARGE_PAD);         /* déjà tenus : pas de coup de poing en passant */
        s->gauge = (uint16_t)hd_r16(m, fighter + GAUGE);
    }
    m->accesses = accesses;
    return pad;
}

static void command_step(hd_form_state *s, hd_machine *m, uint16_t fighter, const hd_form *form)
{
    if (!s->charging || !in_charge(m, fighter)) {
        s->held = 0;
        return;
    }
    if (!s->after && ++s->held >= form->hold) {
        change(s, !s->active);
        s->charging = true;
        s->after = AFTER;
    }
}

static void drain_step(hd_form_state *s, hd_machine *m, uint16_t fighter, const hd_form *form)
{
    int ki = hd_r16(m, fighter + FT_KI);
    if (ki > form->low_ki && form->drain && ++s->drained >= form->drain) {
        s->drained = 0;
        hd_w16(m, fighter + FT_KI, --ki);
    }
    if (ki <= form->low_ki)
        change(s, false);
}

void forms_after(hd_forms *f, hd_machine *m)
{
    if (!f->count)
        return;
    uint32_t *accesses = uncounted(m);
    bool fight = fight_now(m), play = playing(m);
    for (unsigned i = 0; i < 2; i++) {
        hd_form_state *s = &f->players[i];
        uint16_t fighter = fighter_at(i);
        const hd_form *form = form_of(f->list, f->count, hd_r8(m, fighter));
        bool started = !s->intro && intro(m, fighter);         /* un autre combat commence : ses bonus viennent d'être écrits */
        if (s->active && form && !started) {
            bonus_restore(m, fighter + FT_ATTACK_BONUS, s->attack, form->attack);
            bonus_restore(m, fighter + FT_DEFENSE_BONUS, s->defense, form->defense);
        }
        if (!fight || !form || started || intro(m, fighter)) {
            change(s, false);
            continue;
        }
        if (!play)
            continue;
        if (s->charging && in_charge(m, fighter))
            hd_w16(m, fighter + GAUGE, s->gauge);  /* se transformer ne rend pas de ki */
        if (s->active)
            drain_step(s, m, fighter, form);
        command_step(s, m, fighter, form);
    }
    m->accesses = accesses;
}

void forms_show(const hd_forms *f, hd_drawing *shown)
{
    for (unsigned i = 0; i < 2; i++)
        shown->formed[i] = f->players[i].active;
}
