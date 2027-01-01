#include "pace.h"

enum { LARGEST_PULL = PACE_PICTURE / 250, PULL_DIVIDER = 32, INTERVAL_DIVIDER = 16 };

static int64_t within(int64_t value, int64_t limit) { return value > limit ? limit : value < -limit ? -limit : value; }

void pace_start(pace *p, int64_t now) { *p = (pace){ .due = now, .last = now, .interval = PACE_PICTURE }; }

int pace_steps(pace *p, int64_t now, int follow)
{
    p->interval += within(now - p->last - p->interval, PACE_PICTURE) / INTERVAL_DIVIDER;
    p->last = now;
    if (now - p->due > PACE_STALL)
        p->due = now;
    int steps = 0;
    for (int64_t late = now - p->due; late >= 0; late = now - p->due) {
        p->due += PACE_PICTURE;
        /* L'image tombe entre deux rafraîchissements : au milieu, une petite irrégularité de l'écran ne change rien. */
        if (follow && !steps)
            p->due += within((late - p->interval / 2) / PULL_DIVIDER, LARGEST_PULL);
        steps++;
    }
    return steps;
}
