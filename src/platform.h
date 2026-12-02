/* platform.h: the only OS-specific code in Eel. Doesn't include raylib. */
#ifndef EEL_PLATFORM_H
#define EEL_PLATFORM_H

/* Sleep for about this many seconds. Eel paces its own frames with this, because
 * raylib's own wait loop keeps the CPU busy for part of every frame. */
void eel_sleep(double seconds);

#endif
