/* platform.c: the only OS-specific code in Eel. Doesn't include raylib, because on
 * Windows raylib.h and windows.h don't get along. */
#if !defined(_WIN32)
    #define _POSIX_C_SOURCE 200809L
#endif

#include "platform.h"

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <errno.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <time.h>
    #include <unistd.h>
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

/* ---- turning off the computer ------------------------------------------------------- */

#if defined(_WIN32)

int eel_power_off(void)
{
    HANDLE token;
    TOKEN_PRIVILEGES privileges;

    /* Windows only lets a process shut down after it has switched that privilege on. */
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
        return -1;
    if (!LookupPrivilegeValueA(NULL, SE_SHUTDOWN_NAME, &privileges.Privileges[0].Luid)) {
        CloseHandle(token);
        return -1;
    }
    privileges.PrivilegeCount = 1;
    privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    SetLastError(ERROR_SUCCESS);
    AdjustTokenPrivileges(token, FALSE, &privileges, 0, NULL, NULL);
    /* it returns success even if the privilege wasn't granted: GetLastError tells */
    if (GetLastError() != ERROR_SUCCESS) {
        CloseHandle(token);
        return -1;
    }
    CloseHandle(token);

    /* a normal shutdown (no EWX_FORCE), so apps can ask to save */
    if (!ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, SHTDN_REASON_FLAG_PLANNED)) return -1;
    return 0;
}

#elif defined(__ANDROID__)

/* Normal apps can't turn a phone off. This is never reached: Android shows
 * "Put the phone down" instead. */
int eel_power_off(void) { return -1; }

#else /* Linux and macOS: run a command and look at how it ended */

/* Runs argv[0] with the given arguments and waits. Returns 0 only if it exited with 0. */
static int run(char *const argv[])
{
    int status;
    pid_t pid = fork();

    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(argv[0], argv);
        _exit(127); /* the command isn't there */
    }
    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR) return -1;
    return (WIFEXITED(status) && WEXITSTATUS(status) == 0) ? 0 : -1;
}

int eel_power_off(void)
{
#if defined(__APPLE__)
    char *const cmd[] = { "osascript", "-e", "tell application \"System Events\" to shut down", NULL };
    return run(cmd);
#else
    char *const systemd[] = { "systemctl", "poweroff", NULL };
    char *const elogind[] = { "loginctl", "poweroff", NULL }; /* systems without systemd */

    if (run(systemd) == 0) return 0;
    return run(elogind);
#endif
}

#endif
