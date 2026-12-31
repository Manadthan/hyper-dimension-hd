#include "story.h"
#include "compression.h"
#include "dialogue.h"
#include "display.h"
#include "entries.h"
#include "fight_start.h"
#include "fighter.h"
#include "graphics.h"
#include "menu.h"
#include "menus.h"
#include "palettes.h"
#include "select.h"
#include "sound.h"
#include "text_map.h"
#include "tournament.h"

enum { LAST_MUSIC_FIGHT = 13, FINALS = 13 };

/* --- Préparation */

/* Combat perdu : continuer, ou une fin pour les trois derniers. Les autres défaites font partie de l'histoire. */
static int after_defeat(hd_machine *m)
{
    int fight = hd_r8(m, ST_FIGHT);
    if (fight >= FINALS && fight < FINALS + 3) {
        hd_w8(m, ST_ENDING, fight - FINALS);
        if (hd_r8(m, ST_CONTINUES) == fight - FINALS)
            return MODE_ENDING;
    } else if (fight != 3 && fight != 5 && fight != 8 && fight != 9 && fight != 12) {
        return NO_MODE;
    }
    music_fade(m);
    return MODE_CONTINUE;
}

static void story_screen_setup(hd_machine *m)
{
    static const struct { uint16_t copy; uint8_t value; } DISPLAY[] = {
        { P_BGMODE, 9 }, { P_TM, 0x13 }, { P_BG12NBA, 0x20 }, { P_BG34NBA, 3 }, { P_BG1SC, 0x50 }, { P_BG2SC, 0x54 }, { P_BG3SC, 0x58 },
        { P_OBJSEL, 3 }, { P_SETINI, 0 }, { P_MOSAIC, 0 }, { P_HDMA, 0 }
    };
    static const uint16_t CLEARED[] = {
        G_SCROLLS, G_SCROLLS + 4, G_SCROLLS + 6, M_TIME, M_STEP, ST_SPEAKER, ST_TIME, 0x1ADB, 0x1ADD, 0x1ADF, 0x1AE1, G_TEXT_COLOR, M_FADE,
        ST_SCENE, I_CAMERA_Y_INT, G_CAMERA_Y_INT, I_CAMERA_X_INT, G_CAMERA_X_INT, I_FREEZE, G_STAGE
    };
    for (unsigned i = 0; i < sizeof DISPLAY / sizeof *DISPLAY; i++)
        display_set(m, DISPLAY[i].copy, DISPLAY[i].value);
    for (unsigned i = 0; i < sizeof CLEARED / sizeof *CLEARED; i++)
        hd_w16(m, CLEARED[i], 0);
    hd_w16(m, G_SCROLL_Y, 0xD0);
    hd_w8(m, G_UPLOAD_LATER, 0);
    hd_w16(m, ST_KI, hd_r16(m, PLAYER_1 + FT_KI));
    hd_w16(m, G_FLIGHT, 1);
    hd_w16(m, I_FLIGHT, 1);
}

static void story_tiles_load(hd_machine *m)
{
    static const palette_place PALETTES[] = { { 0x38, 0x20 }, { 0x39, 0 }, { 0x39, 0x20 }, { 0x2D, 0xC0 } };
    static const uint16_t EMPTY[] = { 0x0000, 0x3000, 0x3600, 0x5000, 0x5800 };
    text_layers_clear(m, 0x0C00);
    for (uint32_t i = 0; i < 0x0C00; i++)
        hd_w8(m, 0x6000 + i, 0);
    hd_w16(m, G_DECODED_SIZE, 0x0C00);
    for (unsigned i = 0; i < sizeof EMPTY / sizeof *EMPTY; i++)
        vram_upload_7e8000(m, EMPTY[i]);
    tiles_load(m, 0x03E363, 0x6500);
    portraits_load(m);
    if (!hd_r16(m, ST_OPENED)) {
        tiles_load(m, 0x04B311, 0x0000);
        tiles_load(m, 0x04C9B8, 0x0C00);
        tiles_load(m, 0x04D09C, 0x5000);
    }
    tiles_load(m, 0x04DD66, 0x5400);
    tiles_load(m, 0x04DA02, 0x2000);
    for (unsigned i = 0; i < sizeof PALETTES / sizeof *PALETTES; i++)
        palette_load(m, PALETTES[i].palette, PALETTES[i].to);
    palettes_keep(m, 0, 0x100);
    palettes_clear(m);                             /* tout reste noir jusqu'aux fondus */
    palette_load(m, 0x35, 0x140);
    hd_set8(m, G_TRANSFERS, 0x80);
    vram_queue_flush(m);
}

/* Les deux combattants du prochain combat, table $02:DA22, prêts à être présentés. */
static void story_fighters_setup(hd_machine *m)
{
    static const struct { uint16_t at, value; } PLACES[] = {
        { PLAYER_1 + FT_SCREEN_Y + 1, 0xA0 }, { PLAYER_2 + FT_SCREEN_Y + 1, 0xA0 }, { PLAYER_1 + FT_SCREEN_X + 1, 0x40 },
        { PLAYER_2 + FT_SCREEN_X + 1, 0xC0 }, { I_FLAGS, 0 }, { PLAYER_1 + FT_NEW_RAW, 0 }, { PLAYER_1 + FT_HELD_RAW, 0 },
        { PLAYER_2 + FT_NEW_RAW, 0 }, { PLAYER_2 + FT_HELD_RAW, 0 }, { PLAYER_1 + FT_X_INT, 0xC0 }, { PLAYER_2 + FT_X_INT, 0x0140 }
    };
    for (uint32_t i = 0; i < 0xA0; i++)
        hd_w8(m, OBJECTS + i, 0);
    uint32_t pair = 0x02DA22 + (uint8_t)(hd_r8(m, ST_FIGHT) * 2);
    uint8_t first = hd_r8(m, pair), second = hd_r8(m, pair + 1);
    hd_w8(m, PLAYER_1, first);
    hd_w8(m, PLAYER_2, second);
    fighter_init(m, PLAYER_1, first);
    fighter_init(m, PLAYER_2, second);
    fighters_palettes_load(m);
    hd_w8(m, PLAYER_1 + FT_SPRITE_PALETTE, 0);
    hd_w8(m, PLAYER_2 + FT_SPRITE_PALETTE, 2);
    palettes_keep(m, 0x100, 0x140);
    for (unsigned i = 0; i < sizeof PLACES / sizeof *PLACES; i++)
        hd_w16(m, PLACES[i].at, PLACES[i].value);
    fighter_extra_restore(m, PLAYER_1);
    fighter_extra_restore(m, PLAYER_2);
    vram_queue_flush(m);
    fighter_graphics_load(m, PLAYER_1);
    fighter_graphics_load(m, PLAYER_2);
    vram_queue_flush(m);
}

/* Les voix de Goku pour les deux combattants, sans changer de personnage. */
static void story_voices_load(hd_machine *m)
{
    uint8_t first = hd_r8(m, PLAYER_1), second = hd_r8(m, PLAYER_2);
    hd_w8(m, PLAYER_1, 0);
    fighter_sounds_load(m, PLAYER_1);
    hd_w8(m, PLAYER_2, 0);
    fighter_sounds_load(m, PLAYER_2);
    hd_w8(m, PLAYER_2, second);
    hd_w8(m, PLAYER_1, first);
}

/* $02:D720 — S-CPU. Prépare la scène qui suit un combat, ou passe la main à un autre mode après une défaite. L'original finit par
 * une boucle vide, en $02:DA1F. */
void story_setup(hd_machine *m)
{
    music_stop(m);
    story_voices_load(m);
    uint8_t fight = hd_r8(m, ST_FIGHT);
    if (fight < LAST_MUSIC_FIGHT) {
        uint8_t music = hd_r8(m, 0x02DA62 + (uint32_t)fight);
        hd_w8(m, 0x1AF7, music);
        music_begin(m, music);
    }
    int next = hd_r16(m, PLAYER_1 + FT_KI) ? NO_MODE : after_defeat(m);
    if (next != NO_MODE) {
        mode_start(m, next);
        return;
    }
    story_screen_setup(m);
    story_tiles_load(m);
    story_fighters_setup(m);
    dialogue_font_load(m);
    mode_ready(m);
    hd_w8(m, P_INIDISP, 15);
}

/* --- Déroulement
 *
 * Dans l'original, 191 adresses en $02:DA7C, une par place. Les réglages qui précèdent une scène y sont autant de petites routines,
 * de $02:DCB5 à $02:E1F4 ; elles ne diffèrent que par leurs valeurs, rassemblées ici. */

typedef enum { /* ce que fait une place */
    NOTHING,                                       /* jamais atteint ; l'original y a une adresse nulle */
    OPENING, OPENING_LIGHT, OPENING_WAIT, OPENING_DARK, BRANCH,
    CUE,                                           /* réglages de la scène suivante */
    TOLD, SHOWN, TALK, LEFT_TALKS, RIGHT_TALKS,    /* scènes */
    FIGHT,
    ENDING_CHECK, TO_ENDING
} scene_kind;

typedef enum { /* place des combattants d'une scène SHOWN ; l'adversaire fait face au joueur */
    KEEP, SECOND_NEAR, SECOND_FAR, FIRST_POSES, FIRST_ONLY_PLACED
} scene_places;

typedef struct {
    uint8_t kind, text, music, circuit;            /* 0 : pas de changement, sauf pour le texte */
    uint8_t left, right;                           /* portrait à changer, plus un */
    uint8_t places, next_fight;
} scene;

enum { SAD = 0x0B, CALM = 0x0F, TENSE = 0x10, FINAL = 0x0A }; /* musiques ; adjectifs de travail */
enum { ENDINGS_AT = 190 };

#define SAY(...) { .kind = CUE, .text = __VA_ARGS__ }
#define TALK_AND_FIGHT { .kind = TALK }, { .kind = FIGHT }, { .kind = NOTHING }
#define LEFT(character) .left = (character) + 1
#define RIGHT(character) .right = (character) + 1

static const scene SCENES[] = {
    /*   0 */ { .kind = OPENING }, { .kind = OPENING_LIGHT }, { .kind = OPENING_WAIT }, { .kind = OPENING_DARK }, { .kind = BRANCH },
    /*   5 */ { .kind = TOLD }, SAY(0x01, .places = SECOND_NEAR), { .kind = SHOWN }, SAY(0x02, .music = SAD, .circuit = 0x0F), TALK_AND_FIGHT,
    /*  12 */ SAY(0x04, RIGHT(8)), { .kind = RIGHT_TALKS }, SAY(0x06, .music = CALM), { .kind = TOLD }, SAY(0x0C), { .kind = TOLD },
    /*  18 */ SAY(0x0F, .places = FIRST_POSES), { .kind = SHOWN }, SAY(0x10, .music = SAD, .circuit = 0x10, .next_fight = 1), TALK_AND_FIGHT,
    /*  24 */ SAY(0x05, LEFT(5)), { .kind = LEFT_TALKS }, SAY(0x07, .music = CALM), { .kind = TOLD }, SAY(0x0D), { .kind = TOLD },
    /*  30 */ SAY(0x0F, .places = FIRST_POSES), { .kind = SHOWN }, SAY(0x10, .music = SAD, .circuit = 0x10, .next_fight = 1), TALK_AND_FIGHT,
    [48] =    SAY(0x12, LEFT(0)), { .kind = LEFT_TALKS }, SAY(0x13, .music = CALM), { .kind = TOLD }, SAY(0x14, .places = SECOND_FAR),
    /*  53 */ { .kind = SHOWN }, SAY(0x15), { .kind = TOLD }, SAY(0x16, .music = SAD, .circuit = 0x11), TALK_AND_FIGHT,
    /*  60 */ SAY(0x18, RIGHT(9)), { .kind = RIGHT_TALKS }, SAY(0x1A, .music = CALM), { .kind = TOLD },
    /*  64 */ SAY(0x1C, .music = SAD, .circuit = 0x11), TALK_AND_FIGHT,
    /*  68 */ SAY(0x19, RIGHT(9)), { .kind = RIGHT_TALKS }, SAY(0x1B, .music = CALM), { .kind = TOLD },
    /*  72 */ SAY(0x1C, .music = SAD, .circuit = 0x11), TALK_AND_FIGHT,
    /*  76 */ SAY(0x1E, LEFT(0)), { .kind = LEFT_TALKS }, SAY(0x1F, .music = CALM), { .kind = TOLD },
    /*  80 */ SAY(0x20, .places = FIRST_ONLY_PLACED), SAY(0x20, .places = FIRST_ONLY_PLACED), SAY(0x21), { .kind = TOLD },
    /*  84 */ SAY(0x22, .places = SECOND_NEAR), { .kind = SHOWN }, SAY(0x23), SAY(0x23), SAY(0x24, .music = SAD, .circuit = 0x12), TALK_AND_FIGHT,
    /*  92 */ SAY(0x26, .places = SECOND_NEAR), { .kind = SHOWN }, SAY(0x27, .music = SAD, RIGHT(1)), { .kind = RIGHT_TALKS },
    /*  96 */ SAY(0x29, .music = CALM), { .kind = TOLD }, SAY(0x2A, .music = SAD, .circuit = 0x12), TALK_AND_FIGHT,
    /* 102 */ SAY(0x26, .places = SECOND_NEAR), { .kind = SHOWN }, SAY(0x28, .music = SAD, RIGHT(1)), { .kind = RIGHT_TALKS },
    /* 106 */ SAY(0x29, .music = CALM), { .kind = TOLD }, SAY(0x2A, .music = SAD, .circuit = 0x12), TALK_AND_FIGHT,
    /* 112 */ SAY(0x2C, LEFT(1)), { .kind = LEFT_TALKS }, SAY(0x2D, .music = CALM), { .kind = TOLD },
    /* 116 */ SAY(0x2E, .music = SAD, .circuit = 0x13), TALK_AND_FIGHT,
    /* 120 */ SAY(0x2C, LEFT(1)), { .kind = LEFT_TALKS }, SAY(0x2D, .music = CALM), { .kind = TOLD },
    /* 124 */ SAY(0x2E, .music = SAD, .circuit = 0x13), TALK_AND_FIGHT,
    /* 128 */ SAY(0x30, LEFT(0)), { .kind = LEFT_TALKS }, SAY(0x31, .music = CALM), { .kind = TOLD }, SAY(0x32, .places = SECOND_NEAR),
    /* 133 */ { .kind = SHOWN }, SAY(0x33), { .kind = TOLD }, SAY(0x34, .music = SAD, .circuit = 0x14), TALK_AND_FIGHT,
    /* 140 */ SAY(0x36, LEFT(0)), { .kind = LEFT_TALKS }, SAY(0x37, .music = CALM), { .kind = TOLD },
    /* 144 */ SAY(0x38, .music = SAD, .circuit = 0x14), TALK_AND_FIGHT,
    /* 148 */ SAY(0x3A, LEFT(1)), { .kind = LEFT_TALKS }, SAY(0x3B, .music = CALM), { .kind = TOLD },
    /* 152 */ SAY(0x3C, .music = SAD, .circuit = 0x14), TALK_AND_FIGHT,
    /* 156 */ SAY(0x3E, LEFT(6)), { .kind = LEFT_TALKS }, SAY(0x3F, .music = CALM), { .kind = TOLD },
    /* 160 */ SAY(0x40, .music = SAD, .circuit = 0x14), TALK_AND_FIGHT,
    /* 164 */ SAY(0x42, LEFT(0)), { .kind = LEFT_TALKS }, SAY(0x43), { .kind = TOLD },
    /* 168 */ { .kind = ENDING_CHECK, .text = 0 }, SAY(0x08, .music = TENSE), { .kind = TOLD }, SAY(0x44, .music = FINAL, .circuit = 0x15), TALK_AND_FIGHT,
    /* 175 */ { .kind = ENDING_CHECK, .text = 1 }, SAY(0x0A, .music = TENSE), { .kind = TOLD }, SAY(0x46, .music = FINAL), TALK_AND_FIGHT,
    /* 182 */ { .kind = ENDING_CHECK, .text = 2 }, SAY(0x0B, .music = TENSE), { .kind = TOLD }, SAY(0x48, .music = FINAL, .circuit = 0x16), TALK_AND_FIGHT,
    /* 189 */ { .kind = ENDING_CHECK, .text = 3 }, [ENDINGS_AT] = { .kind = TO_ENDING }
};

static void scene_next(hd_machine *m) { hd_add8(m, ST_SCENE, 1); }
static bool odd_frame(const hd_machine *m) { return hd_r8(m, G_FRAME) & 1; }

/* Un fondu de menu fait avancer l'étape à sa dernière trame. */
static bool faded(hd_machine *m, bool (*fade)(hd_machine *, uint16_t, uint16_t), uint16_t from, uint16_t to)
{
    if (odd_frame(m) || !fade(m, from, to))
        return false;
    step_next(m);
    return true;
}

static void scene_places_set(hd_machine *m, scene_places places)
{
    enum { STANDS = 0, POSES = 0x3C, HOLDS_POSE = 0x3F };
    static const struct { uint16_t first_x, second_x; uint8_t first, second; } PLACES[] = {
        [SECOND_NEAR] = { 0x0240, 0x0080, STANDS, POSES }, [SECOND_FAR] = { 0x0280, 0x0080, STANDS, POSES },
        [FIRST_POSES] = { 0x0080, 0x0280, HOLDS_POSE, STANDS }, [FIRST_ONLY_PLACED] = { 0x0080, 0x0280, 0, 0 }
    };
    if (places == KEEP)
        return;
    if (places != FIRST_ONLY_PLACED) {
        fighter_set_state(m, PLAYER_1, PLACES[places].first);
        fighter_set_state(m, PLAYER_2, PLACES[places].second);
    }
    hd_w16(m, PLAYER_1 + FT_SCREEN_X + 1, PLACES[places].first_x);
    hd_w16(m, PLAYER_2 + FT_SCREEN_X + 1, PLACES[places].second_x);
    hd_w16(m, ST_SPEAKER, hd_r16(m, places == SECOND_NEAR || places == SECOND_FAR ? PLAYER_2 : PLAYER_1));
}

/* $02:DCB5 à $02:E202 — S-CPU. */
static void scene_cue(hd_machine *m, const scene *cue)
{
    scene_places_set(m, (scene_places)cue->places);
    if (cue->music) {
        music_stop(m);
        if (cue->music == TENSE || cue->music == FINAL)
            music_samples_load(m, cue->music);
        music_load(m, cue->music);
        music_play(m, 1);
    }
    if (cue->next_fight)
        hd_add8(m, ST_FIGHT, 1);
    if (cue->circuit)
        hd_w8(m, G_CIRCUIT, cue->circuit);
    if (cue->left)
        hd_w16(m, S_CURSOR, cue->left - 1);
    if (cue->right)
        hd_w16(m, S_CURSOR + 4, cue->right - 1);
    hd_w8(m, D_TEXT, cue->text);
    scene_next(m);
    hd_w8(m, M_STEP, 0);
    map_clear(m, 0, 0x2000);
}

/* --- Ouverture et embranchements */

/* $02:DBFA — S-CPU. */
static void opening(hd_machine *m)
{
    if (hd_r8(m, ST_OPENED)) {
        step_next(m);
        scene_next(m);
        return;
    }
    if (odd_frame(m))
        return;
    faded(m, palettes_fade_in, 0x40, 0x54);
    if (hd_r8(m, M_STEP) >= 1) {
        hd_w16(m, M_FADE, 0);
        scene_next(m);
    }
}

/* $02:DC27 — S-CPU. Après l'un des trois derniers combats, la fin dépend des essais restants. */
static int opening_light(hd_machine *m)
{
    int fight = hd_r8(m, ST_FIGHT);
    if (fight >= FINALS) {
        int ending = fight == FINALS ? 1 : fight == FINALS + 1 ? 2 : 3;
        if (ending == 3 || hd_r8(m, ST_CONTINUES) < ending + 1) {
            hd_w8(m, ST_ENDING, ending);
            return MODE_ENDING;
        }
    }
    if (odd_frame(m))
        return NO_MODE;
    faded(m, palettes_fade_in, 0xC0, 0xE0);
    if (hd_r8(m, M_STEP) < 2)
        return NO_MODE;
    if (hd_r8(m, ST_OPENED)) {
        hd_add8(m, ST_SCENE, 2);
        hd_w16(m, M_FADE, 0);
        hd_w16(m, M_STEP, 0);
    }
    scene_next(m);
    return NO_MODE;
}

/* $02:DC84 — S-CPU. */
static void opening_wait(hd_machine *m)
{
    enum { WAIT = 180 };
    hd_add8(m, ST_TIME, 1);
    if (hd_r8(m, ST_TIME) < WAIT)
        return;
    hd_add8(m, ST_OPENED, 1);
    scene_next(m);
}

/* $02:DC95 — S-CPU. */
static void opening_dark(hd_machine *m)
{
    if (odd_frame(m))
        return;
    faded(m, palettes_fade_out, 0x40, 0x54);
    if (hd_r16(m, M_FADE))
        return;
    hd_w16(m, M_STEP, 0);
    scene_next(m);
    entrants_map_send(m);
}

/* $02:E239 — S-CPU. Table $02:DA40 : deux suites par combat, selon qu'il est gagné ou perdu. Elles ne diffèrent que pour quelques
 * combats. */
static void scene_branch(hd_machine *m)
{
    hd_w16(m, G_SCROLL_Y, 0);
    hd_w16(m, D_TEXT, 0);
    hd_w8(m, P_TM, 0x17);
    uint32_t at = 0x02DA40 + (uint8_t)(hd_r8(m, ST_FIGHT) * 2) + (hd_r16(m, ST_KI) ? 0u : 1u);
    hd_w8(m, ST_SCENE, hd_r8(m, at));
    hd_w8(m, PLAYER_1 + FT_FLAGS_26, 0);
    hd_w8(m, PLAYER_2 + FT_FLAGS_26, 0x10);        /* l'ordinateur */
    hd_w8(m, PLAYER_2 + FT_LEVEL, 2);
}

/* $02:E203, $02:E20D, $02:E219, $02:E225 — S-CPU. Les trois derniers combats demandent un, deux, puis trois essais restants. */
static void ending_check(hd_machine *m, uint8_t ending)
{
    int left = hd_r8(m, ST_CONTINUES);
    bool more = ending == 0 ? left > 0 : ending == 1 ? left >= 2 : ending == 2 && left == 3;
    if (more) {
        scene_next(m);
        return;
    }
    hd_w8(m, ST_SCENE, ENDINGS_AT);
    hd_w16(m, ST_ENDING, ending);
}

/* --- Pièces communes aux scènes */

/* $02:E42E — S-CPU. */
void story_continue_wait(hd_machine *m)
{
    if (pressed(m, 0, BUTTON_A)) {
        sound_effect_queue(m, SOUND_MENU_CHOOSE);
        step_next(m);
    }
    dialogue_arrow_draw(m);
}

/* $02:E4B2 (joueur 1) et $02:E4BF (joueur 2) — S-CPU. */
void story_portrait_keep(hd_machine *m, unsigned player)
{
    enum { KEPT = 0x0300 };
    uint16_t character = character_at(m, hd_r16(m, S_CURSOR + player * 4) & 15u);
    uint32_t from = 0x7F0000u | hd_r16(m, 0x02AFC0 + character * 2u);
    hd_copy(m, KEPT + 0x40 + player * 0x20, from, 0x20);
}

static void boxes_draw(hd_machine *m, unsigned first)
{
    dialogue_box_draw(m, first);
    dialogue_box_draw(m, first + 1);
    step_next(m);
}

static void frame_place(hd_machine *m, uint16_t frame, uint16_t at)
{
    entrant_frame_draw(m, frame, at);
    entrants_map_send(m);
}

static void portrait_show(hd_machine *m, unsigned player)
{
    portrait_tiles_send(m, player);
    story_portrait_keep(m, player);
    step_next(m);
}

/* $02:E311 — S-CPU. Une page entière du récit, d'un coup ; la seconde moitié à la trame suivante. */
static void page_write(hd_machine *m)
{
    dialogue_page_clear(m);
    dialogue_write_all(m);
    uint8_t state = hd_r8(m, D_STATE);
    if (state == DIALOGUE_WAITS || state == DIALOGUE_DONE)
        step_next(m);
    else
        hd_w8(m, D_STATE, DIALOGUE_WRITES);
}

/* $02:E49E (seconde page) et $02:E4A3 (première) — S-CPU. */
static void page_blank(hd_machine *m, bool second)
{
    if (second)
        hd_add8(m, D_SECOND_PAGE, 1);
    else
        hd_w8(m, D_SECOND_PAGE, 0);
    dialogue_page_clear(m);
    dialogue_page_send(m);
    step_next(m);
}

/* $02:E3E1 — S-CPU. */
static void text_step(hd_machine *m)
{
    dialogue_step(m);
    if (hd_r8(m, D_STATE) == DIALOGUE_DONE)
        story_continue_wait(m);
}

/* --- Scènes */

/* $02:E27C — S-CPU. Récit : autant de pages qu'il en faut. */
static void scene_told(hd_machine *m)
{
    switch (hd_r8(m, M_STEP)) {
    case 0: boxes_draw(m, 0); break;
    case 1: page_write(m); break;
    case 2: faded(m, palettes_fade_in, 0, 0x10); break;
    case 3: story_continue_wait(m); break;
    case 4:
        faded(m, palettes_fade_out, 0, 0x10);
        if (odd_frame(m) || hd_r8(m, M_STEP) != 5)
            break;
        hd_w16(m, D_COLUMN, 0xFFFF);
        hd_w8(m, D_SECOND_PAGE, 0);
        if (hd_r8(m, D_STATE) == DIALOGUE_DONE) {
            scene_next(m);
            hd_w8(m, M_STEP, 0);
        } else {
            hd_w8(m, M_STEP, 1);
        }
        hd_w8(m, D_STATE, DIALOGUE_WRITES);
        break;
    default: break;
    }
}

/* $02:E464 — S-CPU. La pose dure un temps propre au personnage, table $02:AFEE. */
static void pose_step(hd_machine *m)
{
    enum { STANDS = 0, HOLDS_POSE = 0x3F, MR_BUU = 8 };
    hd_add8(m, M_TIME, 1);
    if (hd_r8(m, 0x02AFEE + (uint32_t)(uint8_t)(hd_r8(m, ST_SPEAKER) * 2)) < hd_r8(m, M_TIME)) {
        step_next(m);
        hd_w8(m, M_TIME, 0);
        fighter_set_state(m, PLAYER_1, STANDS);
        fighter_set_state(m, PLAYER_2, hd_r8(m, PLAYER_2) == MR_BUU ? HOLDS_POSE : STANDS);
    }
    presentation_step(m);
}

/* $02:E28F — S-CPU. Un combattant est montré, avec un texte. */
static void scene_shown(hd_machine *m)
{
    switch (hd_r8(m, M_STEP)) {
    case 0:
        boxes_draw(m, 2);
        fighters_palettes_load(m);
        break;
    case 1: page_write(m); break;
    case 2:
        faded(m, palettes_fade_in, 0, 0x10);
        if (!odd_frame(m) && hd_r8(m, M_STEP) >= 3)
            hd_w16(m, M_FADE, 0);
        break;
    case 3: step_after(m, 100); break;
    case 4: faded(m, palettes_fade_in, 0x20, 0x30); break;
    case 5: pose_step(m); break;
    case 6:
        story_continue_wait(m);
        presentation_step(m);
        break;
    case 7:
        if (!(hd_r8(m, G_FRAME) & 3)) {
            /* Le même compteur sert deux fois : les couleurs du texte s'arrêtent un cran avant le noir. */
            faded(m, palettes_fade_out, 0, 0x40);
            faded(m, palettes_fade_out, 0x100, 0x140);
            if (!hd_r16(m, M_FADE)) {
                hd_w16(m, D_COLUMN, 0xFFFF);
                scene_next(m);
                hd_w8(m, M_STEP, 0);
                hd_w8(m, D_STATE, DIALOGUE_WRITES);
            }
        }
        presentation_step(m);
        break;
    default: break;
    }
}

/* $02:E357 — S-CPU. Les portraits sont ceux des deux combattants. */
static void talk_start(hd_machine *m)
{
    dialogue_box_draw(m, 4);
    dialogue_box_draw(m, 5);
    hd_w8(m, S_CURSOR, hd_r8(m, 0x02AF74 + (hd_r8(m, PLAYER_1) & 15u) * 2));
    hd_w8(m, S_CURSOR + 4, hd_r8(m, 0x02AF74 + (uint32_t)(uint8_t)(hd_r8(m, PLAYER_2) * 2)));
    frame_place(m, FRAME_LEFT, 0x00C4);
    step_next(m);
}

/* $02:E3A0 — S-CPU. À l'adversaire de parler : texte suivant, autre page de tuiles. */
static void talk_second(hd_machine *m)
{
    frame_place(m, FRAME_RIGHT, 0x03AA);
    step_next(m);
    hd_add8(m, D_TEXT, 1);
    hd_add8(m, D_SECOND_PAGE, 1);
    hd_w16(m, M_FADE, 0);
    hd_w16(m, D_STATE, DIALOGUE_WRITES);
    hd_w16(m, D_FAST, 0);
    hd_w16(m, D_NEXT, 0xFFFF);
    hd_w16(m, D_COLUMN, 0xFFFF);
    dialogue_page_clear(m);
}

/* $02:E2A8 — S-CPU. Dialogue des deux combattants, juste avant le combat. */
static void scene_talk(hd_machine *m)
{
    switch (hd_r8(m, M_STEP)) {
    case 0: page_blank(m, true); break;
    case 1: page_blank(m, false); break;
    case 2: talk_start(m); break;
    case 3: portrait_show(m, 0); break;
    case 4: faded(m, palettes_fade_in, 0x40, 0x60); break;
    case 5: faded(m, palettes_fade_in, 0, 0x10); break;
    case 6: text_step(m); break;
    case 7: talk_second(m); break;
    case 8: portrait_show(m, 1); break;
    case 9: faded(m, palettes_fade_in, 0x60, 0x80); break;
    case 10: faded(m, palettes_fade_in, 0x20, 0x30); break;
    case 11: text_step(m); break;
    case 12: scene_next(m); break;
    default: break;
    }
}

/* $02:E2CB (portrait de gauche) et $02:E2E4 (de droite) — S-CPU. Un seul personnage parle. */
static void scene_monologue(hd_machine *m, unsigned side)
{
    switch (hd_r8(m, M_STEP)) {
    case 0: page_blank(m, false); break;
    case 1:
        dialogue_box_draw(m, 6 + side);
        frame_place(m, side ? FRAME_RIGHT : FRAME_LEFT, side ? 0x026A : 0x0244);
        step_next(m);
        break;
    case 2: portrait_show(m, side); break;
    case 3: faded(m, palettes_fade_in, side ? 0x60 : 0x40, side ? 0x80 : 0x60); break;
    case 4: faded(m, palettes_fade_in, 0, 0x10); break;
    case 5: text_step(m); break;
    case 6: faded(m, palettes_fade_out, 0, 0x80); break;
    case 7: scene_next(m); break;
    default: break;
    }
}

/* $02:DA73 — S-CPU. Une trame de l'histoire. */
int story_frame(hd_machine *m)
{
    uint8_t at = hd_r8(m, ST_SCENE);
    if (at >= sizeof SCENES / sizeof *SCENES)
        return NO_MODE;
    const scene *now = &SCENES[at];
    int mode = NO_MODE;
    switch ((scene_kind)now->kind) {
    case NOTHING: break;
    case OPENING: opening(m); break;
    case OPENING_LIGHT: return opening_light(m);
    case OPENING_WAIT: opening_wait(m); break;
    case OPENING_DARK: opening_dark(m); break;
    case BRANCH: scene_branch(m); break;
    case CUE: scene_cue(m, now); break;
    case TOLD: scene_told(m); break;
    case SHOWN: scene_shown(m); break;
    case TALK: scene_talk(m); break;
    case LEFT_TALKS: scene_monologue(m, 0); break;
    case RIGHT_TALKS: scene_monologue(m, 1); break;
    case FIGHT:
        mode = leave_to(m, MODE_FIGHT);
        if (mode != NO_MODE)
            hd_add8(m, ST_FIGHT, 1);
        break;
    case ENDING_CHECK: ending_check(m, now->text); break;
    case TO_ENDING:
        if (hd_r8(m, P_INIDISP) & 15) {
            hd_add8(m, P_INIDISP, -1);
            break;
        }
        music_fade(m);
        return MODE_ENDING;
    }
    return mode;
}
