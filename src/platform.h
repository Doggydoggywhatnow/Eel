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


/* ---- start at login ------------------------------------------------------------------ */

enum {
    EEL_AUTOSTART_OFF = 0,    /* remove the entry */
    EEL_AUTOSTART_ON = 1,     /* write the entry */
    EEL_AUTOSTART_STATUS = 2  /* does the entry exist? */
};

/* Start Eel when the user logs in. The entry exists only if the user asked for it, and its
 * existence is the whole setting, so Eel needs no settings file.
 *
 *   Linux    $XDG_CONFIG_HOME/autostart/eel.desktop (default ~/.config/autostart/)
 *   macOS    ~/Library/LaunchAgents/org.eel.Eel.plist
 *   Windows  value "Eel" in HKCU\Software\Microsoft\Windows\CurrentVersion\Run
 *   Android  not supported
 *
 * Returns, for EEL_AUTOSTART_STATUS: 1 if the entry exists, 0 if not, -1 on an error.
 * For ON and OFF: 0 if it worked and -1 if it didn't. Only STATUS never writes anything. */
int eel_autostart(int action);

/* Windows only: lets --help and friends print into the terminal Eel was started from.
 * Does nothing on other systems. */
void eel_attach_console(void);

#endif
