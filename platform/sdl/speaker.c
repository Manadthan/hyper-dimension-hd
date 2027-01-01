#include "speaker.h"

enum { FRAME = 2 * sizeof(int16_t) };
static const float LARGEST_CHANGE = 0.005f, SMOOTHING = 1 / 32.0f;

static void silence_add(speaker *s, int count)
{
    static const int16_t NOTHING[256][2];
    for (int part; count > 0; count -= part) {
        part = count < 256 ? count : 256;
        SDL_PutAudioStreamData(s->stream, NOTHING, part * (int)FRAME);
    }
}

void speaker_volume(speaker *s, int volume) { SDL_SetAudioStreamGain(s->stream, (float)volume / 100); }

bool speaker_open(speaker *s, int rate, int volume)
{
    *s = (speaker){ 0 };
    SDL_AudioSpec spec = { SDL_AUDIO_S16, 2, rate }, device;
    int chunk = 0;
    s->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!s->stream)
        return false;
    /* La carte prend le son par paquets : il faut toujours en avoir un prêt, plus une image et demie d'avance. */
    if (!SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(s->stream), &device, &chunk) || !device.freq)
        device.freq = rate;
    s->target = rate / 40 + (int)((int64_t)chunk * rate / device.freq);
    s->held = (float)s->target;
    speaker_volume(s, volume);
    silence_add(s, s->target);
    SDL_ResumeAudioStreamDevice(s->stream);
    return true;
}

void speaker_close(speaker *s)
{
    SDL_DestroyAudioStream(s->stream);
    s->stream = NULL;
}

void speaker_play(speaker *s, int16_t (*samples)[2], int count)
{
    if (!s->stream)
        return;
    int held = SDL_GetAudioStreamQueued(s->stream) / (int)FRAME;
    if (!held) {
        s->gaps++;
        silence_add(s, held = s->target);
        s->held = (float)held;
    }
    s->held += ((float)held - s->held) * SMOOTHING;
    float change = (s->held - (float)s->target) / (float)s->target * LARGEST_CHANGE * 2;
    SDL_SetAudioStreamFrequencyRatio(s->stream, 1 + SDL_clamp(change, -LARGEST_CHANGE, LARGEST_CHANGE));
    SDL_PutAudioStreamData(s->stream, samples, count * (int)FRAME);
}

void speaker_pause(speaker *s, bool paused)
{
    if (s->stream && paused)
        SDL_PauseAudioStreamDevice(s->stream);
    else if (s->stream)
        SDL_ResumeAudioStreamDevice(s->stream);
}
