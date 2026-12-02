/* chime.h: the bell sound, made in code (no audio file). */
#ifndef EEL_CHIME_H
#define EEL_CHIME_H

#include "raylib.h"

/* A 1.8 s mono 16-bit 44.1 kHz wave: three decaying sine partials at 660, 1320 and
 * 1980 Hz. The caller turns it into a Sound and unloads the wave. Returns a wave with
 * data == NULL if it ran out of memory. */
Wave eel_chime_wave(void);

#endif
