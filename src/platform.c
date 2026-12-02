/* platform.c: the only OS-specific code in Eel. Doesn't include raylib, because on
 * Windows raylib.h and windows.h don't get along. */
#if !defined(_WIN32)
    #define _POSIX_C_SOURCE 200809L
#endif

#include "platform.h"

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <time.h>
#endif

/* ---- sleeping ----------------------------------------------------------------------- */

void eel_sleep(double seconds)
{
    if (seconds <= 0.0) return;
#if defined(_WIN32)
    /* raylib asks Windows for 1 ms timer resolution at startup, so this is accurate. */
    Sleep((DWORD)(seconds * 1000.0));
#else
    struct timespec req;
    req.tv_sec = (time_t)seconds;
    req.tv_nsec = (long)((seconds - (double)req.tv_sec) * 1e9);
    while (nanosleep(&req, &req) == -1) continue;
#endif
}
