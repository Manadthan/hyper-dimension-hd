#include "timing.h"
#include "modes.h"

/* Impulsions par octet. Une copie lit autant qu'elle écrit ; les lectures en plus sont celles du jeu lui-même, où chaque
 * octet coûte davantage d'instructions. */
typedef struct {
    int32_t read_only, written;
    int32_t sa1[16];
} weights;

static const weights FRAME = { 207, 99, { [2] = 53, [3] = 34, [4] = 6, [5] = 41, [10] = 12, [13] = 26, [15] = 56 } };
static const weights LOADING = { 122, 151, { [13] = 106 } };
/* Un décor décompressé en plein combat : les transferts par ligne et l'interruption, à chaque image, prennent leur part du temps. Rapport ajusté
 * sur douze changements de décor. */
enum { TOIL_TRANSFERS = 11, TOIL_ALONE = 5 };
enum { DMA_CLOCKS = 8 };       /* durée exacte d'un octet transféré */
/* Ports du processeur sonore. Le code reconstruit y fait deux lectures par essai : un essai dure 52 impulsions dans la boucle qui envoie les sons
 * d'un chargement, 160 dans celle qui envoie une voix (instructions de $00:D970 et $00:DAD6). */
enum { PORT_READ_CLOCKS = 80, UPLOAD_READ_CLOCKS = 26, PORT_WRITE_CLOCKS = 30, UPLOAD_CLOCKS = 122, VOICE_CLOCKS = 32 };

int32_t work_clocks(const engine_work *work, bool loading)
{
    uint32_t read = work->main[0], written = work->main[1];
    const weights *w = loading ? &LOADING : &FRAME;
    int64_t clocks = (int64_t)written * w->written + (int64_t)work->dma[0] * DMA_CLOCKS
        + ((int64_t)work->upload[0] + work->upload[1]) * UPLOAD_CLOCKS + ((int64_t)work->voice[0] + work->voice[1]) * VOICE_CLOCKS
        + (int64_t)work->port_reads * PORT_READ_CLOCKS + (int64_t)work->upload_reads * UPLOAD_READ_CLOCKS
        + (int64_t)work->port_writes * PORT_WRITE_CLOCKS;
    if (!loading)                                  /* les poids des préparations comptent déjà la décompression */
        clocks += (int64_t)work->main[2] * (work->transfers ? TOIL_TRANSFERS : TOIL_ALONE) / TOIL_ALONE;
    if (read > written)
        clocks += (int64_t)(read - written) * w->read_only;
    for (int i = 0; i < 16; i++)
        clocks += ((int64_t)work->sa1[i][0] + work->sa1[i][1]) * w->sa1[i];
    return clocks > INT32_MAX ? INT32_MAX : (int32_t)clocks;
}

uint64_t sound_cycles(uint64_t clocks) { return clocks * 102400 / 2147727; }    /* 1 024 000 / 21 477 270 */

bool mode_draws_random(int mode)
{
    return mode == MODE_FIGHT || mode == MODE_SELECT || mode == MODE_ENTRY || mode == MODE_TABLE || mode == MODE_EPILOGUE;
}
