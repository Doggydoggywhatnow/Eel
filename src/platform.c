/* platform.c: the only OS-specific code in Eel. Doesn't include raylib, because on
 * Windows raylib.h and windows.h don't get along. */
#if !defined(_WIN32)
    #define _POSIX_C_SOURCE 200809L
#endif

#include "platform.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <errno.h>
    #include <limits.h>
    #include <stdint.h>
    #include <stdlib.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <time.h>
    #include <unistd.h>
    #if defined(__APPLE__)
        #include <mach-o/dyld.h>
    #endif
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

/* ---- start at login ------------------------------------------------------------------ */

#if defined(_WIN32)

#define RUN_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Run"

int eel_autostart(int action)
{
    HKEY key;
    char exe[MAX_PATH], value[MAX_PATH + 3];
    DWORD len;
    LONG rc;

    if (action == EEL_AUTOSTART_STATUS) {
        if (RegOpenKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
            return 0; /* no Run key at all: no entry */
        rc = RegQueryValueExA(key, "Eel", NULL, NULL, NULL, NULL);
        RegCloseKey(key);
        return rc == ERROR_SUCCESS ? 1 : 0;
    }
    if (action == EEL_AUTOSTART_ON) {
        len = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
        if (len == 0 || len >= sizeof exe) return -1;
        snprintf(value, sizeof value, "\"%s\"", exe);
        if (RegCreateKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL) !=
            ERROR_SUCCESS)
            return -1;
        rc = RegSetValueExA(key, "Eel", 0, REG_SZ, (const BYTE *)value, (DWORD)strlen(value) + 1);
        RegCloseKey(key);
        return rc == ERROR_SUCCESS ? 0 : -1;
    }
    if (action == EEL_AUTOSTART_OFF) {
        if (RegOpenKeyExA(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS)
            return 0; /* nothing to remove */
        rc = RegDeleteValueA(key, "Eel");
        RegCloseKey(key);
        return (rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND) ? 0 : -1;
    }
    return -1;
}

void eel_attach_console(void)
{
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
    }
}

#elif defined(__ANDROID__)

int eel_autostart(int action)
{
    (void)action;
    return -1; /* not supported: open Eel from the launcher */
}

void eel_attach_console(void) {}

#else /* Linux and macOS */

void eel_attach_console(void) {}

/* Where Eel is, as an absolute path. */
static int exe_path(char *out, size_t n)
{
#if defined(__APPLE__)
    char raw[PATH_MAX];
    uint32_t size = (uint32_t)sizeof raw;
    char resolved[PATH_MAX];

    if (_NSGetExecutablePath(raw, &size) != 0) return -1;
    if (realpath(raw, resolved) == NULL) return -1;
    if (strlen(resolved) >= n) return -1;
    strcpy(out, resolved);
    return 0;
#else
    const char *appdir = getenv("APPDIR");
    const char *appimage = getenv("APPIMAGE");
    ssize_t len = readlink("/proc/self/exe", out, n - 1);

    if (len <= 0) return -1;
    out[len] = '\0';

    /* Inside an AppImage the program runs from a temporary mount that is gone once Eel
     * closes, so the entry has to point at the .AppImage file itself. The AppImage runtime
     * says where that is in $APPIMAGE. It is only trusted when we really are running from
     * inside $APPDIR, so a leftover $APPIMAGE from some other program can't redirect it. */
    if (appdir != NULL && appimage != NULL && appdir[0] == '/' && appimage[0] == '/' &&
        strncmp(out, appdir, strlen(appdir)) == 0 && out[strlen(appdir)] == '/' &&
        access(appimage, X_OK) == 0) {
        if (strlen(appimage) >= n) return -1;
        strcpy(out, appimage);
    }
    return 0;
#endif
}

/* Like `mkdir -p`. */
static int make_dirs(const char *dir)
{
    char tmp[PATH_MAX];
    char *p;

    if (strlen(dir) >= sizeof tmp) return -1;
    strcpy(tmp, dir);
    for (p = tmp + 1; *p; p++) {
        if (*p != '/') continue;
        *p = '\0';
        if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return -1;
        *p = '/';
    }
    if (mkdir(tmp, 0700) != 0 && errno != EEXIST) return -1;
    return 0;
}

/* Writes `text` to `path`, making the folder first. */
static int write_entry(const char *path, const char *text)
{
    char dir[PATH_MAX];
    char *slash;
    FILE *f;
    int ok;

    if (strlen(path) >= sizeof dir) return -1;
    strcpy(dir, path);
    slash = strrchr(dir, '/');
    if (slash == NULL) return -1;
    *slash = '\0';
    if (make_dirs(dir) != 0) return -1;

    f = fopen(path, "w");
    if (f == NULL) return -1;
    ok = fputs(text, f) >= 0;
    if (fclose(f) != 0) ok = 0;
    return ok ? 0 : -1;
}

#if defined(__APPLE__)

static int entry_path(char *out, size_t n)
{
    const char *home = getenv("HOME");
    if (home == NULL || home[0] != '/') return -1;
    return (size_t)snprintf(out, n, "%s/Library/LaunchAgents/org.eel.Eel.plist", home) < n ? 0 : -1;
}

/* The plist has no document type line: launchd doesn't need one. */
static int entry_text(const char *exe, char *out, size_t n)
{
    char safe[PATH_MAX * 5];
    size_t i = 0;
    const char *p;

    for (p = exe; *p && i + 6 < sizeof safe; p++) {
        if (*p == '&') i += (size_t)sprintf(safe + i, "&amp;");
        else if (*p == '<') i += (size_t)sprintf(safe + i, "&lt;");
        else if (*p == '>') i += (size_t)sprintf(safe + i, "&gt;");
        else safe[i++] = *p;
    }
    safe[i] = '\0';
    return (size_t)snprintf(out, n,
                            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                            "<plist version=\"1.0\">\n"
                            "<dict>\n"
                            "    <key>Label</key>\n"
                            "    <string>org.eel.Eel</string>\n"
                            "    <key>ProgramArguments</key>\n"
                            "    <array>\n"
                            "        <string>%s</string>\n"
                            "    </array>\n"
                            "    <key>RunAtLoad</key>\n"
                            "    <true/>\n"
                            "</dict>\n"
                            "</plist>\n",
                            safe) < n ? 0 : -1;
}

#else /* Linux: an XDG autostart entry */

static int entry_path(char *out, size_t n)
{
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int len;

    if (xdg != NULL && xdg[0] == '/') /* the spec says it must be absolute */
        len = snprintf(out, n, "%s/autostart/eel.desktop", xdg);
    else if (home != NULL && home[0] == '/')
        len = snprintf(out, n, "%s/.config/autostart/eel.desktop", home);
    else
        return -1;
    return (len > 0 && (size_t)len < n) ? 0 : -1;
}

/* The Exec value. A path with spaces or other special characters has to be quoted, and
 * the quoting rules of the Desktop Entry spec apply on top of its string escaping, so a
 * backslash takes four characters and a dollar sign or quote takes three. */
static int exec_value(const char *path, char *out, size_t n)
{
    size_t i = 0;
    const char *p;
    int plain = 1;

    for (p = path; *p; p++)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
              *p == '/' || *p == '.' || *p == '_' || *p == '-' || *p == '+'))
            plain = 0;

    if (plain) {
        if (strlen(path) >= n) return -1;
        strcpy(out, path);
        return 0;
    }
    if (n < 8) return -1;
    out[i++] = '"';
    for (p = path; *p; p++) {
        const char *rep = NULL;
        char one[2] = { *p, '\0' };

        if (*p == '\\') rep = "\\\\\\\\";
        else if (*p == '"') rep = "\\\\\"";
        else if (*p == '`') rep = "\\\\`";
        else if (*p == '$') rep = "\\\\$";
        else if (*p == '%') rep = "%%";
        else rep = one;
        if (i + strlen(rep) + 2 >= n) return -1;
        strcpy(out + i, rep);
        i += strlen(rep);
    }
    out[i++] = '"';
    out[i] = '\0';
    return 0;
}

static int entry_text(const char *exe, char *out, size_t n)
{
    char exec[PATH_MAX * 4];

    if (exec_value(exe, exec, sizeof exec) != 0) return -1;
    return (size_t)snprintf(out, n,
                            "[Desktop Entry]\n"
                            "Type=Application\n"
                            "Name=Eel\n"
                            "Exec=%s\n"
                            "X-GNOME-Autostart-enabled=true\n",
                            exec) < n ? 0 : -1;
}

#endif

int eel_autostart(int action)
{
    char entry[PATH_MAX];

    if (entry_path(entry, sizeof entry) != 0) return -1;

    if (action == EEL_AUTOSTART_STATUS) return access(entry, F_OK) == 0 ? 1 : 0;

    if (action == EEL_AUTOSTART_OFF) {
        if (unlink(entry) != 0 && errno != ENOENT) return -1;
        return 0;
    }

    if (action == EEL_AUTOSTART_ON) {
        char exe[PATH_MAX], text[PATH_MAX * 6];

        if (exe_path(exe, sizeof exe) != 0) return -1;
        if (entry_text(exe, text, sizeof text) != 0) return -1;
        return write_entry(entry, text);
    }
    return -1;
}

#endif
