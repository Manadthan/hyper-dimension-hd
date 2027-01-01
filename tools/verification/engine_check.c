/* Fait tourner le moteur sans fenêtre ni son.
 *
 *   engine_check replay ROM PARTIE EMPREINTES   rejoue une partie relevée dans Mesen et compare les images ligne par ligne
 *   engine_check run ROM PARTIE DERNIÈRE [IMAGES DOSSIER]   laisse le moteur aller à son rythme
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
 * est un multiple d'IMAGES, en mots BGR555.
 */
#include "engine.h"
#include "game.h"
#include "mute.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    hd_w16(&e->m, G_RANDOM, (int)v->values[0]);
    engine_frame(e, (uint16_t)v->values[1], (uint16_t)v->values[2], v->kind == 'r');
}

static hd_engine *engine_start(const uint8_t *rom, size_t rom_size, mute_sound *mute)
{
    hd_engine *e = malloc(sizeof *e);
    engine_sound sound = mute_init(mute);
    if (!e || engine_init(e, rom, (uint32_t)rom_size, &sound) != ENGINE_OK) {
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
        compare(e, p);
        printf(" %ld\n", kind == '-' ? 0L : (long)work_clocks(&e->work, e->loading));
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

static void run(hd_engine *e, FILE *play, unsigned last, unsigned step, const char *folder)
{
    unsigned pads[2] = { 0, 0 }, next[3];
    bool more = fscanf(play, " m %u %u %u", &next[0], &next[1], &next[2]) == 3;
    for (unsigned image = 1; image <= last; image++) {
        for (; more && next[0] <= image; more = fscanf(play, " m %u %u %u", &next[0], &next[1], &next[2]) == 3) {
            pads[0] = next[1];
            pads[1] = next[2];
        }
        engine_step_kind kind = engine_step(e, (uint16_t)pads[0], (uint16_t)pads[1]);
        uint32_t hash = 0;
        for (int y = 0; y < PPU_HEIGHT; y++)
            hash = hash * 31 + fingerprint(e->picture + y * PPU_WIDTH);
        place_print(e, image, "tr-"[kind]);
        printf(" %08X %u\n", (unsigned)hash, e->ppu.unsupported);
        if (folder && image % step == 0)
            picture_save(e, folder, image);
    }
}

int main(int argc, char **argv)
{
    bool running = argc > 1 && !strcmp(argv[1], "run");
    FILE *play = argc == 5 || (running && argc == 7) ? fopen(argv[3], "r") : NULL;
    if (!play) {
        fprintf(stderr, "usage : engine_check replay ROM PARTIE EMPREINTES | run ROM PARTIE DERNIÈRE [IMAGES DOSSIER]\n");
        return 2;
    }
    size_t size;
    uint8_t *rom = file_read(argv[2], &size);
    mute_sound mute;
    hd_engine *e = engine_start(rom, size, &mute);
    if (running) {
        unsigned step = argc == 7 ? (unsigned)strtoul(argv[5], NULL, 10) : 0;
        run(e, play, (unsigned)strtoul(argv[4], NULL, 10), step ? step : 1, argc == 7 ? argv[6] : NULL);
    } else {
        uint8_t *pictures = file_read(argv[4], &size);
        replay(e, play, pictures, size);
        free(pictures);
    }
    fclose(play);
    free(e);
    free(rom);
    return 0;
}
