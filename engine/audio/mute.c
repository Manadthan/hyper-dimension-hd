#include "mute.h"

static void mute_write(void *context, unsigned port, uint8_t value)
{
    mute_sound *s = context;
    uint8_t before = s->ports[0];
    s->ports[port] = value;
    if (port)
        return;
    if (s->ready && value == 0xCC) {
        s->ready = false;
        s->loading = s->ports[1];
    } else if (s->loading) {                       /* un compteur qui saute annonce un bloc ; le port 1 dit s'il en reste un */
        if (value != (uint8_t)(before + 1) && value)
            s->loading = s->ports[1];
    } else if (value == 0xFF) {
        s->ready = true;
    }
}

static uint8_t mute_read(void *context, unsigned port)
{
    const mute_sound *s = context;
    if (s->ready && port < 2)
        return port ? 0xBB : 0xAA;
    return port == 2 ? s->ports[0] : port == 3 ? 0 : s->ports[port];
}

engine_sound mute_init(mute_sound *s)
{
    *s = (mute_sound){ .ready = true };
    return (engine_sound){ mute_write, mute_read, s };
}
