#include "modes.h"
#include "display.h"
#include "fight.h"
#include "fight_start.h"
#include "game.h"
#include "menus.h"
#include "sound.h"

typedef struct {
    void (*setup)(hd_machine *);
    int (*frame)(hd_machine *);
} mode_routines;

/* Tables $00:9315 et $00:944E. Les modes 2 et 3 n'existent pas : l'original saute alors en $00:0000. */
static const mode_routines MODES[MODE_COUNT] = {
    [MODE_TEST] = { test_setup, test_frame },
    [MODE_FIGHT] = { fight_start, fight_frame },
    [MODE_TITLE] = { title_setup, title_frame },
    [MODE_INTRO] = { intro_setup, intro_frame },
    [MODE_SELECT] = { select_setup, select_frame },
    [MODE_ENTRY] = { entry_setup, entry_frame },
    [MODE_TABLE] = { table_setup, table_frame },
    [MODE_QUOTE] = { quote_setup, quote_frame },
    [MODE_STORY] = { story_setup, story_frame },
    [MODE_CONTINUE] = { continue_setup, continue_frame },
    [MODE_ENDING] = { ending_setup, ending_frame },
    [MODE_EPILOGUE] = { epilogue_setup, epilogue_frame },
    [MODE_CREDITS] = { credits_setup, credits_frame }
};

bool mode_known(int mode) { return mode >= 0 && mode < MODE_COUNT && MODES[mode].frame; }

void mode_ready(hd_machine *m)
{
    hd_clear8(m, G_MODE, 0x80);
    hd_w8(m, G_FRAME_MODE, hd_r8(m, G_MODE));
    hd_w8(m, P_INIDISP, 0);
    nmi_enable(m);
}

/* $00:92B7 — S-CPU. Change de mode. Le bit 7 garde l'affichage tel quel. L'original vide la pile et ne revient jamais ici : la
 * préparation finit par une boucle sans fin, et tout se passe ensuite dans l'interruption d'affichage. */
void mode_start(hd_machine *m, int mode)
{
    m->hardware->write(m, 0x4200, hd_r8(m, P_NMITIMEN) & 0x4F);
    hd_w8(m, G_PREVIOUS_MODE, hd_r8(m, G_MODE));
    hd_w8(m, G_MODE, mode);
    if (!(mode & 0x80)) {
        display_reset(m);
        scroll_reset(m);
        hd_w16(m, G_FIGHT_STEP, 0);
        hd_w16(m, 0x1A55, 0x94F3);                 /* routine de l'interruption de ligne, jamais autorisée */
        hd_w8(m, P_HDMA, 0);
        m->hardware->write(m, 0x420C, 0);
    }
    hd_w16(m, G_TEXT_COLOR, 0x2000);
    palettes_clear(m);
    if (mode_known(mode & 0x7F))
        MODES[mode & 0x7F].setup(m);
}

/* $00:9430 — S-CPU. */
int mode_frame(hd_machine *m)
{
    int mode = hd_r8(m, G_FRAME_MODE);
    return mode_known(mode) ? MODES[mode].frame(m) : NO_MODE;
}

/* $00:CAF2 — S-CPU. Réglages communs à tous les modes, et ceux de l'écran d'essai. */
void game_variables_init(hd_machine *m)
{
    static const uint16_t CLEARED[] = {
        0x0695, 0x0697, 0x60, 0x6A, G_TEXT_FLIP, 0x0683, 0x0685, 0x068F, 0x0691, 0x19A4, 0x19A6
    };
    hd_w8(m, G_REPEAT_1, 9);
    hd_w8(m, G_REPEAT_2, 9);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_w16(m, 0x0693, 0);
    hd_w16(m, 0x0687, hd_r16(m, 0x00D2A6));        /* première page de l'écran d'essai */
    hd_w8(m, 0x068D, hd_r8(m, G_PREVIOUS_MODE));
    hd_w8(m, 0x068E, hd_r8(m, G_PREVIOUS_MODE));
    hd_w8(m, G_CIRCUIT, 0);
    circuit_start(m);
    fighter_init(m, PLAYER_1, 3);
    fighter_init(m, PLAYER_2, 3);
}

/* $00:9575 — S-CPU. Registres internes du S-CPU : tout à zéro, sauf les sorties des manettes ; lecture automatique des manettes. */
static void cpu_registers_init(hd_machine *m)
{
    for (uint16_t reg = 0x420D; reg >= 0x4200; reg--)
        m->hardware->write(m, reg, reg == 0x4201 ? 0xFF : 0);
    display_set(m, P_NMITIMEN, 1);
    m->hardware->write(m, 0x4016, 0);
}

/* $00:91F3 — S-CPU. Mise sous tension. Le SA-1 attend pendant ce temps ; il part à la fin, en $00:8040. */
void game_boot(hd_machine *m)
{
    static const struct { uint16_t reg; uint8_t value; } SA1[] = {
        { 0x2220, 0x80 }, { 0x2221, 0x81 }, { 0x2222, 0x82 }, { 0x2223, 0x83 },   /* les quatre Mo de ROM */
        { 0x2200, 0x20 }, { 0x2201, 0x00 },                                       /* SA-1 arrêté, sans interruption */
        { 0x2229, 0xFF }, { 0x2224, 0x00 }, { 0x2226, 0x80 }, { 0x2228, 0x05 }    /* I-RAM et BW-RAM : écriture permise */
    };
    for (unsigned i = 0; i < sizeof SA1 / sizeof *SA1; i++)
        m->hardware->write(m, SA1[i].reg, SA1[i].value);
    m->hardware->write(m, 0x4200, 0);
    m->hardware->write(m, 0x2100, 0x80);
    cpu_registers_init(m);
    sound_queues_clear(m);
    for (uint8_t bank = 0; bank < 4; bank++)
        sound_bank_load(m, bank);
    sound_restart(m);
    music_queue(m, 0x86);
    voice_stop(m);
    hd_w8(m, 0x0527, m->hardware->read(m, 0x4210));
    hd_w8(m, 0x0525, m->hardware->read(m, 0x213E));
    hd_w8(m, 0x0526, m->hardware->read(m, 0x213F));
    hd_w8(m, 0x0529, hd_r8(m, 0x0526) & 0x10);     /* non nul sur une console PAL ; jamais relu */
    hd_w8(m, G_MODE, MODE_INTRO);
    hd_w8(m, G_PREVIOUS_MODE, MODE_INTRO);
    game_variables_init(m);
    for (uint32_t at = 0x3042; at < 0x3048; at += 2)
        hd_w16(m, at, 0);
    hd_w16(m, 0x1A55, 0x94F3);
    hd_out16(m, 0x2203, 0x8040);                   /* départ et interruption du SA-1 */
    hd_out16(m, 0x2207, 0x94D0);
    m->hardware->write(m, 0x2200, 0);
    for (uint32_t at = 0x1B80; at < 0x1B8E; at += 2) /* réglages des options */
        hd_w16(m, at, 0);
    mode_start(m, MODE_INTRO);
}
