/* platform.h: the only OS-specific code in Eel. Doesn't include raylib. */
#ifndef EEL_PLATFORM_H
#define EEL_PLATFORM_H

/* Sleep for about this many seconds. Eel paces its own frames with this, because
 * raylib's own wait loop keeps the CPU busy for part of every frame. */
void eel_sleep(double seconds);

/* Asks the operating system for a normal shutdown: never forced, and with no extra
 * privileges. Returns 0 if the request was accepted and -1 if it wasn't. Open apps get
 * their usual chance to save on macOS and Windows; on Linux they don't, which is why Eel
 * gives a 60-second warning first. Only call this after the user has pressed the button
 * and the countdown has run out. */
int eel_power_off(void);

#endif
