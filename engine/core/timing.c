#include "timing.h"
#include "modes.h"

/* Impulsions par octet. Une copie lit autant qu'elle écrit ; les lectures en plus sont celles du jeu lui-même, où chaque
 * octet coûte davantage d'instructions. */
typedef struct {
    int32_t read_only, written, sound, fixed;
    int32_t sa1[16];
} weights;

static const weights FRAME = { 207, 99, 72, 0, { [2] = 53, [3] = 34, [4] = 6, [5] = 41, [10] = 12, [13] = 26, [15] = 56 } };
static const weights LOADING = { 100, 132, 489, 322 * LINE_CLOCKS, { [13] = 58 } };
enum { DMA_CLOCKS = 8 };       /* durée exacte d'un octet transféré */

int32_t work_clocks(const engine_work *work, bool loading)
{
    const weights *w = loading ? &LOADING : &FRAME;
    uint32_t read = work->main[0], written = work->main[1];
    int64_t clocks = w->fixed + (int64_t)written * w->written + (int64_t)work->sound * w->sound + (int64_t)work->dma[0] * DMA_CLOCKS;
    if (read > written)
        clocks += (int64_t)(read - written) * w->read_only;
    for (int i = 0; i < 16; i++)
        clocks += ((int64_t)work->sa1[i][0] + work->sa1[i][1]) * w->sa1[i];
    return clocks > INT32_MAX ? INT32_MAX : (int32_t)clocks;
}

bool mode_draws_random(int mode)
{
    return mode == MODE_FIGHT || mode == MODE_SELECT || mode == MODE_ENTRY || mode == MODE_TABLE || mode == MODE_EPILOGUE;
}
