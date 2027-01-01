/* Fait tourner le moteur sans fenêtre ni son.
 *
 *   engine_check replay ROM PARTIE EMPREINTES   rejoue une partie relevée dans Mesen et compare les images ligne par ligne
 *   engine_check run ROM PARTIE DERNIÈRE [IMAGES DOSSIER]   laisse le moteur aller à son rythme
 *   engine_check formes ROM PARTIE DERNIÈRE PAQUET   comme run, avec les transformations du paquet ; écrit en plus, pour chaque joueur, transformé ou non, ki, bonus
 *   engine_check dsp JOURNAL ÉCHANTILLONS          donne au générateur de son ce qu'il a reçu dans Mesen, et compare le son produit
 *   engine_check techniques ROM PARTIE DERNIÈRE GRAINE   joue les menus de PARTIE, puis un combat où les deux joueurs essaient toutes leurs
 *                                                  techniques ; écrit leurs appuis comme des lignes de scénario de hd_trace
 *
 *   engine_check canvas ROM PARTIE DERNIÈRE PAS PAQUET [DOSSIER]   dessine une image sur PAS par le mode HD ; PAQUET : images HD, ou « - »
 *   engine_check large …                         comme canvas avec un DOSSIER, en 16/9
 *
 * PARTIE : texte, une ligne par événement, dans l'ordre des images. « t IMAGE GRAINE M1 M2 » : interruption d'affichage, avec la
 * graine aléatoire que Mesen avait alors et l'état des manettes. « r … » : la même pendant que la trame précédente n'est pas
 * finie. « p IMAGE ADRESSE VALEUR CONDITION ATTENDU » : octet forcé avant elle, si CONDITION vaut 0 ou contient ATTENDU.
 * Avec run, seules comptent les lignes « m IMAGE M1 M2 » : les manettes, de cette image à la ligne suivante.
 * EMPREINTES : pictures.bin de hd_trace.
 *
 * replay écrit pour chaque image relevée : numéro, événement (« - » : aucun, le jeu charge), mode, étape du combat, nombre de
 * lignes différentes, première et dernière, nombre de celles qui ne sont pas non plus les lignes d'avant le travail de la
 * trame, fonctions d'affichage absentes, et durée estimée de ce travail. run écrit
 * numéro, événement, mode, étape, empreinte de l'image et fonctions absentes, et met dans DOSSIER les images dont le numéro
 * est un multiple d'IMAGES, en mots BGR555. canvas rejoue la même PARTIE que replay. Sans DOSSIER, il règle le mode HD pour qu'il rende l'image Classic
 * agrandie, et écrit pour chaque image : numéro, mode, points de la console différents, images HD montrées, durée du dessin en microsecondes, et
 * points différents au milieu de l'image 16/9 (-1 : le décor y a glissé, ou passe derrière les bandes de vitesse).
 * Avec DOSSIER, il y écrit les images du mode HD ordinaire, en mots XRGB. Si la variable ENGINE_SOUND nomme un dossier, le son du moteur y est écrit aussi.
 */
#define _POSIX_C_SOURCE 199309L
#include "canvas.h"
#include "engine.h"
#include "game.h"
#include "player.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { LINES = 239, PICTURE_RECORD = 8 + 4 * LINES, TOP = 7 };  /* Mesen ajoute 7 lignes noires en haut et 8 en bas */

static uint8_t *file_read(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "%s illisible\n", path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    rewind(f);
    uint8_t *data = malloc(*size + 1);
    if (!data || fread(data, 1, *size, f) != *size)
        exit(2);
    fclose(f);
    return data;
}

static uint32_t le32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static uint32_t fingerprint(const uint16_t *line)
{
    uint32_t hash = 0x811C9DC5;
    for (int x = 0; x < PPU_WIDTH; x++)
        hash = (hash ^ line[x]) * 0x01000193;
    return hash;
}

/* L'image telle que l'interruption l'a préparée, avant que la trame ne change quoi que ce soit. La console peut en montrer le haut, si
 * le travail de la trame touche à l'affichage pendant que l'écran le lit. */
static uint16_t before[PPU_WIDTH * PPU_HEIGHT];
static const hd_hardware *engine_hardware;

static uint8_t tapped_read(hd_machine *m, uint16_t reg)
{
    if (reg == 0x4218) {                           /* première chose faite après les envois vers l'affichage */
        hd_engine *e = (hd_engine *)m;
        engine_draw(e);
        memcpy(before, e->picture, sizeof before);
    }
    return engine_hardware->read(m, reg);
}

static void compare(const hd_engine *e, const uint8_t *record)
{
    int wrong = 0, first = -1, last = -1, unknown = 0;
    for (int y = 0; y < PPU_HEIGHT; y++) {
        if (fingerprint(e->picture + y * PPU_WIDTH) != le32(record + 8 + 4 * (y + TOP))) {
            wrong++;
            unknown += fingerprint(before + y * PPU_WIDTH) != le32(record + 8 + 4 * (y + TOP));
            last = y;
            first = first < 0 ? y : first;
        }
    }
    printf(" %d %d %d %d %u", wrong, first, last, unknown, e->ppu.unsupported);
}

typedef struct {
    char kind;
    unsigned image, values[4];
} event;

static bool event_read(FILE *play, event *v)
{
    return fscanf(play, " %c %u %u %u %u", &v->kind, &v->image, &v->values[0], &v->values[1], &v->values[2]) == 5
        && (v->kind != 'p' || fscanf(play, "%u", &v->values[3]) == 1);
}

static void event_play(hd_engine *e, const event *v)
{
    if (v->kind == 'p') {
        if (!v->values[2] || hd_r8(&e->m, v->values[2]) == v->values[3])
            hd_w8(&e->m, v->values[0], (int)v->values[1]);
        return;
    }
    engine_at(e, v->image);
    hd_w16(&e->m, G_RANDOM, (int)v->values[0]);
    engine_frame(e, (uint16_t)v->values[1], (uint16_t)v->values[2], v->kind == 'r');
}

/* --- Son : chaque registre écrit dans le générateur, avec son instant (cycle u64, registre u8, valeur u8, 6 octets nuls), et les échantillons. */
static const hd_apu_hardware *sound_hardware;
static FILE *sound_log, *sound_samples;

static void tapped_sound(hd_apu *a, uint8_t reg, uint8_t value)
{
    const hd_processor *s = (const hd_processor *)a;
    if (reg == APU_DSP_VALUE) {
        uint64_t record[2] = { s->time + a->cycles, (uint64_t)s->dsp_register | (uint64_t)value << 8 };
        fwrite(record, sizeof record, 1, sound_log);
    }
    sound_hardware->write(a, reg, value);
}

static FILE *file_create(const char *folder, const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        exit(2);
    }
    return f;
}

static void sound_tap(hd_engine *e, const char *folder)
{
    static hd_apu_hardware tapped;
    sound_hardware = e->sound.apu.hardware;
    tapped = *sound_hardware;
    tapped.write = tapped_sound;
    e->sound.apu.hardware = &tapped;
    sound_log = file_create(folder, "moteur_registres.bin");
    sound_samples = file_create(folder, "moteur_son.bin");
}

static void sound_save(hd_engine *e)
{
    if (sound_samples)
        fwrite(e->samples, sizeof e->samples[0], e->sample_count, sound_samples);
}

static hd_engine *engine_start(const uint8_t *rom, size_t rom_size)
{
    hd_engine *e = malloc(sizeof *e);
    if (!e || engine_init(e, rom, (uint32_t)rom_size) != ENGINE_OK) {
        fprintf(stderr, "ROM refusée\n");
        exit(2);
    }
    engine_boot(e);
    return e;
}

static void place_print(const hd_engine *e, unsigned image, char kind)
{
    printf("%u %c %d %d", image, kind, hd_r8(&e->m, G_MODE), hd_r8(&e->m, G_FIGHT_STEP));
}

static void replay(hd_engine *e, FILE *play, const uint8_t *pictures, size_t size)
{
    engine_hardware = e->m.hardware;
    hd_hardware tapped = *engine_hardware;
    tapped.read = tapped_read;
    e->m.hardware = &tapped;
    event v;
    bool more = event_read(play, &v);
    for (const uint8_t *p = pictures; p + PICTURE_RECORD <= pictures + size; p += PICTURE_RECORD) {
        char kind = '-';
        for (; more && v.image <= le32(p); more = event_read(play, &v)) {
            event_play(e, &v);
            kind = v.kind == 'p' ? kind : v.kind;
        }
        place_print(e, le32(p), kind);
        engine_draw(e);
        engine_at(e, le32(p));
        engine_listen(e);
        sound_save(e);
        compare(e, p);
        printf(" %ld\n", kind == '-' ? 0L : (long)(e->reached - e->clock));
    }
    e->m.hardware = engine_hardware;
}

static void picture_save(const hd_engine *e, const char *folder, unsigned image)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/image_%u.bin", folder, image);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(e->picture, sizeof e->picture, 1, f) != 1) {
        fprintf(stderr, "%s : écriture impossible\n", path);
        exit(2);
    }
    fclose(f);
}

static void run(hd_engine *e, FILE *play, unsigned last, unsigned step, const char *folder, const hd_pack *pack)
{
    if (pack)
        forms_set(&e->forms, pack->forms, pack->form_count);
    unsigned pads[2] = { 0, 0 }, next[3];
    bool more = fscanf(play, " m %u %u %u", &next[0], &next[1], &next[2]) == 3;
    for (unsigned image = 1; image <= last; image++) {
        for (; more && next[0] <= image; more = fscanf(play, " m %u %u %u", &next[0], &next[1], &next[2]) == 3) {
            pads[0] = next[1];
            pads[1] = next[2];
        }
        engine_step_kind kind = engine_step(e, (uint16_t)pads[0], (uint16_t)pads[1]);
        sound_save(e);
        uint32_t hash = 0;
        for (int y = 0; y < PPU_HEIGHT; y++)
            hash = hash * 31 + fingerprint(e->picture + y * PPU_WIDTH);
        place_print(e, image, "tr-"[kind]);
        printf(" %08X %u", (unsigned)hash, e->ppu.unsupported);
        for (unsigned i = 0; pack && i < 2; i++) {
            uint32_t fighter = i ? PLAYER_2 : PLAYER_1;
            printf(" %d %d %d %d", e->forms.players[i].active, hd_r16(&e->m, fighter + FT_KI), hd_r8(&e->m, fighter + FT_ATTACK_BONUS), hd_r8(&e->m, fighter + FT_DEFENSE_BONUS));
        }
        putchar('\n');
        if (folder && image % step == 0)
            picture_save(e, folder, image);
    }
}

/* --- Mode HD */

static long micros(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (long)(now.tv_sec % 1000000) * 1000000 + now.tv_nsec / 1000;
}

/* Points de la console dont un des seize points HD n'a pas la couleur, à la précision de la console près. */
/* `width`, en points de la console : l'image Classic est comparée au milieu. Rend le nombre de points différents. */
static int canvas_compare(const uint16_t *classic, const uint32_t *big, unsigned width)
{
    int wrong = 0;
    for (unsigned y = 0; y < PPU_HEIGHT; y++) {
        for (unsigned x = 0; x < PPU_WIDTH; x++) {
            unsigned w = classic[y * PPU_WIDTH + x], bad = 0;
            uint32_t wanted = (w & 31) << 19 | (w >> 5 & 31) << 11 | (w >> 10 & 31) << 3;
            for (unsigned i = 0; i < CANVAS_SCALE * CANVAS_SCALE; i++)
                bad |= (big[(y * CANVAS_SCALE + i / CANVAS_SCALE) * CANVAS_SCALE * width + (x + (width - PPU_WIDTH) / 2) * CANVAS_SCALE + i % CANVAS_SCALE] & 0xF8F8F8) ^ wanted;
            wrong += bad != 0;
        }
    }
    return wrong;
}

static void canvas_run(hd_engine *e, FILE *play, unsigned last, unsigned step, const hd_pack *pack, const char *folder, bool wide)
{
    static hd_canvas canvas, large;
    static uint32_t big[CANVAS_WIDE * CANVAS_HEIGHT];
    static hd_ppu ppu;
    canvas_init(&canvas, &e->m, &e->shown, pack, folder ? (canvas_options){ .smooth = true, .fine = true, .wide = wide } : (canvas_options){ .limited = true });
    canvas_init(&large, &e->m, &e->shown, pack, (canvas_options){ .limited = true, .wide = true });
    event v;
    bool more = event_read(play, &v);
    for (unsigned image = 1; image <= last; image++) {
        for (; more && v.image <= image; more = event_read(play, &v))
            event_play(e, &v);
        ppu = e->ppu;
        engine_draw(e);
        if (image % step == 0) {
            hd_ppu after = e->ppu;
            e->ppu = ppu;
            e->painter = canvas_take;
            e->painter_owner = &canvas;
            long start = micros();
            engine_draw(e);
            canvas_paint(&canvas, 0, PPU_HEIGHT, big);
            long spent = micros() - start;
            int wrong = folder ? 0 : canvas_compare(e->picture, big, PPU_WIDTH), moved = -1;
            if (!folder) {
                /* En 16/9, le milieu est encore l'image Classic, sauf près des bords du décor, où le décor et le combat glissent, et derrière les
                 * bandes de vitesse, que l'image large ne coupe pas. */
                e->ppu = ppu;
                e->painter_owner = &large;
                engine_draw(e);
                canvas_paint(&large, 0, PPU_HEIGHT, big);
                if (!large.slid && !large.bands)
                    moved = canvas_compare(e->picture, big, PPU_WIDE);
            }
            e->painter = NULL;
            e->ppu = after;
            unsigned objects = 0, lines = 0;
            for (unsigned i = 0; i < canvas.image_count; i++)
                objects += canvas.images[i].drawn.name >> 28 == 2;
            for (unsigned y = 0; y < PPU_HEIGHT; y++)
                lines += canvas.lines[y].drawn[0] + canvas.lines[y].drawn[1];
            printf("%u %d %d %u %ld %d %u %u %d\n", image, hd_r8(&e->m, G_FRAME_MODE), wrong, canvas.image_count, spent, moved, objects, lines,
                   lines ? canvas.stage : -1);
            if (folder) {
                char name[32];
                snprintf(name, sizeof name, "hd_%u.bin", image);
                FILE *f = file_create(folder, name);
                fwrite(big, sizeof *big, (size_t)canvas.width * CANVAS_SCALE * CANVAS_HEIGHT, f);
                fclose(f);
            }
        }
        engine_at(e, image);
    }
}

static void pad_print(int port, unsigned from, unsigned to, uint16_t pad)
{
    static const char *const NAMES[16] = { [4] = "R", "L", "X", "A", "Right", "Left", "Down", "Up", "Start", "Select", "Y", "B" };
    if (!pad)
        return;
    printf("pad %d %u %u ", port, from, to);
    for (int i = 4, more = 0; i < 16; i++)
        if (pad >> i & 1)
            printf("%s%s", more++ ? "+" : "", NAMES[i]);
    printf("\n");
}

/* Le ki remonte au plus haut toutes les dix secondes, et descend entre-temps à 80 : certaines techniques l'exigent. Hors du combat,
 * le joueur 1 appuie sur A de temps en temps. */
static void techniques(hd_engine *e, FILE *play, unsigned last, uint32_t seed)
{
    enum { CYCLE = 600, LOW_FROM = 420, LOW_KI = 80 };
    static player players[2];
    unsigned menu[3], since[2] = { 1, 1 };
    uint16_t pads[2] = { 0, 0 }, held[2] = { 0, 0 };
    bool more = fscanf(play, " m %u %u %u", &menu[0], &menu[1], &menu[2]) == 3, fought = false;
    random_state ^= (uint64_t)seed * 0x9E3779B97F4A7C15u;
    for (unsigned image = 1; image <= last + 1; image++) {
        for (; more && menu[0] <= image; more = fscanf(play, " m %u %u %u", &menu[0], &menu[1], &menu[2]) == 3) {
            pads[0] = (uint16_t)menu[1];
            pads[1] = (uint16_t)menu[2];
        }
        bool fighting = hd_r8(&e->m, G_MODE) == 1;
        fought |= fighting;
        for (int k = 0; k < 2 && fought; k++) {
            uint16_t fighter = k ? PLAYER_2 : PLAYER_1;
            players[k].favorite = seed * 4 + image / 300 + (uint32_t)k * 9;
            pads[k] = fighting ? player_pad(&e->m, fighter, &players[k]) : !k && image % 64 < 6 ? PAD_A : 0;
            if (fighting && (image % CYCLE == 0 || image % CYCLE == LOW_FROM)) {
                uint16_t ki = image % CYCLE ? LOW_KI : hd_r16(&e->m, fighter + FT_KI_MAX);
                hd_w16(&e->m, fighter + FT_KI, ki);
                printf("poke %u %04X %02X\npoke %u %04X %02X\n", image, fighter + FT_KI, ki & 0xFF, image, fighter + FT_KI + 1, ki >> 8);
            }
        }
        for (int k = 0; k < 2; k++) {
            if (pads[k] != held[k] || image > last) {
                pad_print(k + 1, since[k], image - 1, held[k]);
                held[k] = pads[k];
                since[k] = image;
            }
        }
        engine_step(e, pads[0], pads[1]);
    }
}

/* Journal sound.bin et sortie samples.bin de hd_trace. Écrit : échantillons comparés, différents, rang du premier. */
static void dsp_replay(const uint8_t *log, size_t log_size, const uint8_t *samples, size_t size)
{
    static hd_dsp dsp;
    static uint8_t ram[0x10000];
    dsp_init(&dsp, ram);
    uint64_t now = 0;
    uint8_t selected = 0;
    size_t at = 0, wrong = 0, first = 0;
    for (const uint8_t *r = log; r + 8 <= log + log_size; r += 8) {
        uint64_t until = le32(r) | (uint64_t)(r[4] & 0x7F) << 32;
        uint16_t address = (uint16_t)(r[5] | r[6] << 8);
        for (; now < until; now++) {
            int16_t out[2];
            if (!dsp_step(&dsp, out) || at + 4 > size)
                continue;
            uint32_t want = le32(samples + at);
            if ((uint16_t)out[0] != (want & 0xFFFF) || (uint16_t)out[1] != want >> 16)
                first = wrong++ ? first : at / 4;
            at += 4;
        }
        if (r[4] & 0x80)                           /* lecture */
            continue;
        ram[address] = r[7];
        if (address == APU_DSP_REGISTER)
            selected = r[7];
        else if (address == APU_DSP_VALUE)
            dsp_set(&dsp, selected, r[7]);
    }
    printf("%zu %zu %zu\n", at / 4, wrong, first);
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "dsp")) {
        size_t sizes[2];
        uint8_t *log = file_read(argv[2], &sizes[0]), *samples = file_read(argv[3], &sizes[1]);
        dsp_replay(log, sizes[0], samples, sizes[1]);
        free(log);
        free(samples);
        return 0;
    }
    bool running = argc > 1 && !strcmp(argv[1], "run"), trying = argc == 6 && !strcmp(argv[1], "techniques"), forming = argc == 6 && !strcmp(argv[1], "formes");
    bool painting = (argc == 7 || argc == 8) && (!strcmp(argv[1], "canvas") || (argc == 8 && !strcmp(argv[1], "large")));
    FILE *play = argc == 5 || painting || trying || forming || (running && argc == 7) ? fopen(argv[3], "r") : NULL;
    if (!play) {
        fprintf(stderr, "usage : engine_check replay ROM PARTIE EMPREINTES | run ROM PARTIE DERNIÈRE [IMAGES DOSSIER]"
                        " | formes ROM PARTIE DERNIÈRE PAQUET | dsp JOURNAL ÉCHANTILLONS | techniques ROM PARTIE DERNIÈRE GRAINE"
                        " | canvas ROM PARTIE DERNIÈRE PAS PAQUET [DOSSIER] | large ROM PARTIE DERNIÈRE PAS PAQUET DOSSIER\n");
        return 2;
    }
    size_t size, pack_size;
    uint8_t *rom = file_read(argv[2], &size);
    hd_engine *e = engine_start(rom, size);
    if (getenv("ENGINE_SOUND"))
        sound_tap(e, getenv("ENGINE_SOUND"));
    if (trying) {
        techniques(e, play, (unsigned)strtoul(argv[4], NULL, 10), (uint32_t)strtoul(argv[5], NULL, 10));
    } else if (painting || forming) {
        static hd_pack pack;
        const char *path = argv[forming ? 5 : 6];
        uint8_t *data = strcmp(path, "-") ? file_read(path, &pack_size) : NULL;
        const char *problem = data ? pack_open(&pack, data, pack_size) : NULL;
        if (problem) {
            fprintf(stderr, "%s : %s\n", path, problem);
            return 2;
        }
        unsigned step = (unsigned)strtoul(argv[5], NULL, 10);
        if (forming)
            run(e, play, (unsigned)strtoul(argv[4], NULL, 10), 1, NULL, &pack);
        else
            canvas_run(e, play, (unsigned)strtoul(argv[4], NULL, 10), step ? step : 1, data ? &pack : NULL, argc == 8 ? argv[7] : NULL, !strcmp(argv[1], "large"));
        free(data);
    } else if (running) {
        unsigned step = argc == 7 ? (unsigned)strtoul(argv[5], NULL, 10) : 0;
        run(e, play, (unsigned)strtoul(argv[4], NULL, 10), step ? step : 1, argc == 7 ? argv[6] : NULL, NULL);
    } else {
        uint8_t *pictures = file_read(argv[4], &size);
        replay(e, play, pictures, size);
        free(pictures);
    }
    if (sound_log) {
        fclose(sound_log);
        fclose(sound_samples);
    }
    fclose(play);
    free(e);
    free(rom);
    return 0;
}
