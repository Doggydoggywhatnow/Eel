/* chime.c: see chime.h. */
#include "chime.h"

#include <math.h>
#include <stdlib.h>

#define RATE      44100
#define SECONDS   1.8
#define PEAK      0.6   /* of full scale */
#define FADE_IN   0.005 /* 5 ms, so the start doesn't click */
#define FADE_OUT  0.020 /* 20 ms, so the end doesn't click either */
#define PARTIALS  3

static const double freq[PARTIALS] = { 660.0, 1320.0, 1980.0 };    /* Hz */
static const double amp[PARTIALS] = { 1.0, 0.5, 0.25 };
static const double decay[PARTIALS] = { 0.9, 0.5, 0.3 };            /* time constants, s */

Wave eel_chime_wave(void)
{
    const int frames = (int)(SECONDS * RATE);
    const double pi = 3.14159265358979323846;
    Wave wave = { 0 };
    double *mix = malloc((size_t)frames * sizeof *mix);
    short *out = malloc((size_t)frames * sizeof *out);
    double top = 0.0, scale;
    int i, p;

    if (!mix || !out) {
        free(mix);
        free(out);
        return wave;
    }

    for (i = 0; i < frames; i++) {
        double t = (double)i / RATE;
        double v = 0.0;
        for (p = 0; p < PARTIALS; p++) v += amp[p] * sin(2.0 * pi * freq[p] * t) * exp(-t / decay[p]);
        if (t < FADE_IN) v *= t / FADE_IN;
        if (t > SECONDS - FADE_OUT) v *= (SECONDS - t) / FADE_OUT;
        mix[i] = v;
        if (fabs(v) > top) top = fabs(v);
    }

    scale = top > 0.0 ? PEAK * 32767.0 / top : 0.0;
    for (i = 0; i < frames; i++) out[i] = (short)lrint(mix[i] * scale);
    free(mix);

    wave.frameCount = (unsigned int)frames;
    wave.sampleRate = RATE;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = out;
    return wave;
}
