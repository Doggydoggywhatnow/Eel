# Eel 0.1.0 Plan

This is the build spec for the first release. It's written so a person or a coding agent
can build Eel from it without guessing. Rule number one is **KISS**: when in doubt,
leave it out and add it to [Later](#later-not-in-010).

Agents: read [AGENTS.md](AGENTS.md) first.

## Goal of 0.1.0

A small, nice-looking app that lets someone:

1. say what they want to do,
2. give it a time limit,
3. watch a countdown ring,
4. hear one chime when the time is up, and
5. be nudged toward **turning off the computer and talking to people in real life**
   (with *more time* or *a new task* still possible),

on Linux (X11 and Wayland), macOS and Windows. Android is built last and won't hold back
the desktop release (see [Risks](#risks-and-how-to-handle-them)).

## Technical decisions

| Topic | Decision | Why |
|-------|----------|-----|
| Language | C99 (`-std=c99`), no compiler extensions, no C++ | Plain, portable |
| Windowing, drawing, input, audio | **raylib 5.5**, vendored as source in `vendor/raylib/` | One C library for all four platforms. Its bundled GLFW 3.4 can be built with X11 **and** Wayland and picks one at runtime. Has rounded rectangles, rings, text input and audio. zlib license. |
| raylib build | `PLATFORM=PLATFORM_DESKTOP_GLFW`, `GLFW_LINUX_ENABLE_X11=TRUE GLFW_LINUX_ENABLE_WAYLAND=TRUE` on Linux | One Linux binary that runs on both display servers |
| GUI widgets | Hand-written: text box, button, link | A widget toolkit is more than we need |
| Font | **Inter 4.1** Regular and SemiBold (SIL OFL 1.1), embedded as byte arrays in a header | Looks good, no font files to find at runtime |
| Chime | Made in code (see [Chime](#chime)) | No audio file, no licensing questions |
| Theme | One calm dark theme in 0.1.0 | raylib can't read the system theme on every platform. A light theme comes later. |
| Storage | None. The only exception is the start-at-login entry, and only when the user turns it on | Nothing on disk means nothing to leak |
| Network | None. No socket, HTTP or DNS code anywhere in `src/` | Privacy |
| Build | One `Makefile` for Linux, macOS and Windows (MinGW-w64 through MSYS2 or w64devkit). Android uses its own `Makefile.android`. | Simple, no CMake |
| CI | One GitHub Actions workflow that builds Linux, macOS and Windows and runs `make test` | Proves it builds on all three without owning three computers. No telemetry, nothing uploaded except release binaries. |

### Code layout (target: under ~1500 lines of our own C in total)

```
Eel/
├── src/
│   ├── main.c          # window, state machine, screens, widgets, drawing
│   ├── timeparse.c/.h  # parse "25", "1h30", "1:30" → seconds (pure, no raylib)
│   ├── chime.c/.h      # make the bell sound as a raylib Wave
│   ├── platform.c/.h   # eel_power_off(), autostart on/off/status (the only OS-specific code)
│   ├── text.h          # every user-facing string, in one place
│   └── font_inter.h    # embedded Inter TTF bytes (generated, committed)
├── tests/
│   └── test_timeparse.c
├── tools/
│   └── embed.c         # tiny C program: file → C byte array (used to make font_inter.h)
├── assets/fonts/       # Inter-Regular.ttf, Inter-SemiBold.ttf, OFL.txt
├── vendor/raylib/      # raylib 5.5: src/ and LICENSE only (no examples, no docs)
├── dist/
│   ├── linux/eel.desktop   # launcher entry (the autostart file is written by Eel itself)
│   ├── linux/eel.png       # the icon (the AppImage needs one)
│   └── macos/Info.plist    # for the Eel.app bundle
├── .github/workflows/build.yml
├── Makefile
├── Makefile.android
├── AGENTS.md
├── README.md
└── PLAN.md
```

Keep `main.c` as one file unless it goes past about 900 lines. `timeparse.c` must not
include raylib, so it can be tested without a display.

### Getting the dependencies

- raylib: `https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz`. Copy only
  `src/` and `LICENSE` into `vendor/raylib/`. Don't change raylib's code. If a change
  can't be avoided, keep it tiny and write it down in `vendor/raylib/EEL_CHANGES.md`.
- Inter: the `Inter-4.1.zip` release from `https://github.com/rsms/inter/releases/tag/v4.1`.
  Use the static `Inter-Regular.ttf` and `Inter-SemiBold.ttf` files and include `OFL.txt`
  (LICENSE.txt in the zip).
- Linux build packages (Debian/Ubuntu names): `build-essential libgl1-mesa-dev libx11-dev
  libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libwayland-dev libxkbcommon-dev
  wayland-protocols pkg-config`.

### Makefile targets

| Target | Does |
|--------|------|
| `make` | Builds raylib (once) and then `build/eel` (`build/eel.exe` on Windows) |
| `make test` | Builds and runs `tests/test_timeparse.c`. Needs no display. |
| `make check` | Runs `make test`, then fails if `src/` mentions `socket`, `connect(`, `getaddrinfo`, `curl`, `http` or `fopen` outside `platform.c` |
| `make font` | Builds `tools/embed.c` and regenerates `src/font_inter.h` |
| `make app` | macOS only: builds `build/Eel.app` |
| `make appimage` | Linux only: builds `build/Eel-x86_64.AppImage` with an `appimagetool` you point `APPIMAGETOOL` at (the target downloads nothing). Eel only links libc and libm, so nothing else is bundled: OpenGL, X11, Wayland and audio come from the system. An AppImage needs at least the glibc it was built with, so CI builds it on Ubuntu 22.04 and fails if Eel ever needs a newer glibc than 2.35. When run from an AppImage, the start-at-login entry points at the `.AppImage` file (`$APPIMAGE`), not at its temporary mount. |
| `make clean` | Removes `build/` (and raylib's object files) |

Compiler flags for our code: `-std=c99 -Wall -Wextra -pedantic -O2`. Don't use these
warning flags on raylib's own code.

Libraries to link:
- **Linux:** `-lGL -lm -lpthread -ldl -lrt`. GLFW 3.4 loads X11 and Wayland libraries at
  runtime. If linking fails, copy the flags from raylib's `examples/Makefile` for 5.5.
- **macOS:** `-framework Cocoa -framework IOKit -framework CoreVideo -framework OpenGL`.
- **Windows:** `-lopengl32 -lgdi32 -lwinmm -luser32 -ladvapi32 -mwindows`.

`--version` prints `eel 0.1.0`. `--help` prints the three command-line options:
`--version`, `--help`, `--autostart on|off|status`.

## App design

### States

```
 ASK ──(Enter)──▶ TIMER ──(time's up, or "Done early")──▶ CHECK_IN
  ▲                 ▲                                       │
  │                 └──── more time (REFLECT, then time) ───┤
  └───────────── new task (asks "could this wait?") ────────┤
                                                            └── turn off ──▶ TURN_OFF ──▶ COUNTDOWN ──▶ shutdown
```

One `enum screen` in `main.c` and one `switch` that updates and draws the current screen.
Only one task exists at a time.

### Every screen

The strings below are the real ones, word for word. All of them live in `src/text.h`.

**ASK**
- Title: `Welcome! What do you want to do today?`
- Task box: placeholder `I want to…`, up to 80 characters, focused on start.
- Once the task box has at least one non-space character, the time box slides in below
  it (same size). Placeholder `For how long? (e.g. 25, 1h, 1:30)`.
- Once the time box holds a valid time, an **Enter** button slides in below that.
  Invalid but not empty → soft red outline, no button, no message.
- Keys: `Tab`/`Shift+Tab` move between boxes. `Enter` in the task box jumps to the time
  box. `Enter` in the time box (when valid) does the same as the button. `Ctrl+V`/`Cmd+V`
  pastes the first line of the clipboard.
- Footer, small and quiet: a checkbox `Start Eel when I log in`. Its state is simply
  whether the autostart entry exists, so no settings file is needed. Toggling it adds or
  removes the entry. It's hidden on Android.
- If it's after 22:00 local time, an extra quiet line shows above the title:
  `It's late. Is this something for tomorrow?` (information only, nothing blocks you).

**TIMER**
- A rounded square in the middle (side 320 px at scale 1, roundness 0.35), holding:
  - a ring (outer radius 120, thickness 12) that starts full and empties clockwise from
    12 o'clock, on top of a dim track ring;
  - the time left inside the ring, `mm:ss` (or `h:mm:ss` from 1 hour up), large;
  - the task label below the time, small, cut off with `…` if it doesn't fit.
- Under the square, a small text link: `Done early`. It goes to CHECK_IN with no chime.
- `Esc` does nothing here, on purpose. Closing the window just quits Eel.

**CHECK_IN** (one chime when reached by time running out; the window tries to come to the
front, see [Risks](#risks-and-how-to-handle-them))
- Title: `Time's up for “‹task›”.` (or `Nice, “‹task›” is done.` after Done early)
- Line: `You've been on the computer for ‹1h 20m›.` (time since Eel started).
  If that's 90 minutes or more, this line instead reads:
  `That's ‹1h 30m› on the computer. Your eyes and your people would like you back.`
- Buttons, top to bottom. Arrow keys move between them and Enter presses the focused one:
  1. **`I'm done, turn off the computer`**: large, accent color, **focused by default**.
     Goes to TURN_OFF.
  2. `I genuinely need more time`: plain, smaller. Goes to REFLECT. Hidden after two
     extensions of the same task, and replaced by the line
     `Extended twice already. If it's really needed, start it as a new task.`
  3. `I have a new task`: plain, smaller. Goes to WAIT_CHECK.

**REFLECT** (part of "more time")
- Title: `What's left to do?`, then a box (placeholder `Just this one last thing…`,
  optional, never saved). Then the time box: `How much more? (up to ‹half›)` where
  ‹half› is half the task's *original* time, at least 1 minute. Enter (with a valid
  time) goes back to TIMER with the new time. `Esc` goes back to CHECK_IN.

**WAIT_CHECK** (part of "new task")
- Title: `Could this wait until tomorrow?`
- Buttons: **`Yes, turn off instead`** (accent, focused by default → TURN_OFF) and
  `No, it's needed` (plain → ASK with empty boxes).

**TURN_OFF**
- Background dims a little. Title: `Time to put the computer away.`
- Line: `Who could you talk to after this?` and a box (placeholder `A name, or a few`,
  optional, up to 40 characters, never saved). Once it has text, a line below shows
  `Go find ‹name›.`
- One suggestion, picked at random each time from the list in
  [Suggestions](#suggestions), shown in the dim text color.
- Buttons: **`Turn off computer`** (large, accent, focused by default → COUNTDOWN) and a
  small link `Just close Eel`, which shows `Okay. Step away for a bit anyway.` for 2
  seconds and then quits.
- On Android, the button reads **`Put the phone down`**, and pressing it shows
  `Press the power button and go find someone.` for 3 seconds and then closes Eel.

**COUNTDOWN**
- Title: `Save your work. Turning off in ‹N›…`, with a ring that empties over 60
  seconds. A **`Cancel`** button (focused, so `Enter` or `Esc` cancels) goes back to
  TURN_OFF.
- At 0, call `eel_power_off()`. If it returns failure, show
  `Eel couldn't turn off the computer. Please shut down from your system menu.` with a
  `Close Eel` button.

### Suggestions

These go in `text.h` as a plain array. Most of them involve another person, a few are
solo, and none of them involve a screen:

- `Go say hi to someone in the next room.`
- `Ask someone how their day is going, and really listen.`
- `Make a cup of tea for two.`
- `Go for a walk with someone.`
- `Cook something with someone.`
- `Call someone you haven't talked to in a while, then put the phone down.`
- `Knock on a friend's door.`
- `Sit outside with someone for a bit.`
- `Step outside and look at the sky.`
- `Get some water and stretch.`

### How Eel encourages turning off (without forcing it)

- **Turn off** is always the biggest button and what `Enter` picks. Other choices take
  one extra step, never a wall.
- "More time" asks what's left, is capped at half the original time, and is offered at
  most twice per task.
- "New task" asks whether it could wait until tomorrow.
- Suggestions point at people face to face. Never social media or messaging apps; a phone
  call is the fallback.
- No guilt, streaks, scores or shaming. Encouragement only.
- Eel never shuts down by itself: it always needs a click or `Enter`, then there's a
  60-second countdown that can be cancelled.

### Turning off the computer

`int eel_power_off(void)` in `platform.c` returns 0 on success and -1 on failure. It asks
for a normal shutdown, never a forced one, with no extra privileges.

| Platform | How |
|----------|-----|
| Linux    | `systemctl poweroff`, and if that fails, `loginctl poweroff` (for elogind systems without systemd). Run it with `fork` + `execvp` and check the exit status. Works the same on X11 and Wayland. Open apps don't get a save prompt here, so the 60-second warning is the protection. |
| macOS    | `osascript -e 'tell application "System Events" to shut down'` (apps can ask to save; macOS asks once for permission to control System Events). |
| Windows  | Enable `SE_SHUTDOWN_NAME` with `OpenProcessToken`/`AdjustTokenPrivileges`, then `ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, SHTDN_REASON_FLAG_PLANNED)`, without `EWX_FORCE`. |
| Android  | Not possible for normal apps. Returns -1, which is never reached because of the "Put the phone down" flow. |

### Start at login

`int eel_autostart(int action)` in `platform.c`, with action = on, off or status. This is
used by both the ASK-screen checkbox and `eel --autostart on|off|status`. It's off unless
the user turns it on. The path to Eel comes from raylib's `GetApplicationDirectory()`
plus the program name (or `/proc/self/exe` on Linux).

| Platform | Entry |
|----------|-------|
| Linux    | `$XDG_CONFIG_HOME/autostart/eel.desktop` (default `~/.config/autostart/`), containing `Type=Application`, `Name=Eel`, `Exec=<absolute path>`, `X-GNOME-Autostart-enabled=true` |
| macOS    | `~/Library/LaunchAgents/org.eel.Eel.plist` with `ProgramArguments` = [path], `RunAtLoad` = true |
| Windows  | Registry value `Eel` = `"<path>"` under `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |
| Android  | Not supported (the checkbox is hidden) |

### Time input (`timeparse.c`)

`int eel_parse_duration(const char *s, int *out_seconds)` returns 0 if valid. It ignores
spaces at the start and end and doesn't care about upper or lower case.

| Input | Seconds |
|-------|---------|
| `25`, `25m`, `25 min`, `25min` | 1500 |
| `90m` | 5400 |
| `1h`, `1 h`, `1hr` | 3600 |
| `1h30`, `1h30m`, `1h 30m` | 5400 |
| `1:30` | 5400 (h:mm) |
| `0:45` | 2700 |

Invalid: empty, `0`, negative numbers, `abc`, `1:75`, more than 12 hours, anything with
leftover characters. Valid range: 1 minute to 12 hours. Every row of this table, and the
invalid examples, become test cases in `tests/test_timeparse.c`. Write a small `assert`
helper; don't add a test framework.

### Look

Design size 720 × 560. Minimum window size 480 × 420. The window can be resized, and
everything is laid out from the window center, scaled by
`s = clamp(min(w/720, h/560), 0.75, 2.0)`. Set the window flags `FLAG_WINDOW_RESIZABLE`,
`FLAG_WINDOW_HIGHDPI` and `FLAG_MSAA_4X_HINT`. The window title is `Eel`.

| Token | Hex | Used for |
|-------|-----|----------|
| `bg` | `#1B1F24` | window background |
| `surface` | `#262B33` | text boxes, the timer square |
| `surface_hi` | `#303742` | hovered/focused box, plain buttons |
| `text` | `#ECE8E1` | main text |
| `text_dim` | `#9AA3AD` | placeholders, hints, suggestions |
| `accent` | `#8CC7A8` | main button, countdown ring, focus outline |
| `on_accent` | `#12241B` | text on the main button |
| `track` | `#3A424D` | ring track |
| `error` | `#E39B9B` | invalid time outline |

- Sizes at scale 1: title 32 px SemiBold, body 22 px Regular, small 17 px Regular, timer
  digits 56 px SemiBold. Load the fonts at double size with bilinear filtering so they
  stay sharp. Include Latin-1 and Latin Extended-A characters plus `…`, `“` and `”`.
- Text boxes: 440 × 60, `DrawRectangleRounded` roundness 0.5. The focus outline is 2 px
  in the accent color. The cursor blinks.
- Buttons: the main one is 440 × 60 in the accent color; plain ones are 440 × 48 in
  `surface_hi`. Gap between items: 16.
- Appear animation: 150 ms ease-out, fading in and sliding up by 8 px. Nothing else
  moves except the ring and the cursor.

### Chime

`Wave eel_chime_wave(void)` in `chime.c` makes a 1.8 s mono 16-bit 44.1 kHz wave. It's
the sum of three sine partials at 660, 1320 and 1980 Hz (amplitudes 1.0, 0.5 and 0.25),
each with an exponential decay (time constants 0.9 s, 0.5 s and 0.3 s), a 5 ms fade-in
to avoid a click, and an overall peak of 0.6. Turn it into a `Sound` once at startup.
It plays once per time-up and is never repeated.

### Timing

- Keep a task's end as an end time from `GetTime()`, not as a counter, so the countdown
  stays correct after dropped frames or a hidden window.
- Frame rate: 60 fps for 1 second after any input or while an animation runs, otherwise
  15 fps on TIMER and COUNTDOWN, and 5 fps everywhere else.

## Risks and how to handle them

1. **Wayland, hidden window:** on Wayland, buffer swaps can block while the window is
   minimized or hidden, so time-up would not fire until it's shown again. Test this.
   If it happens, don't set `FLAG_VSYNC_HINT`, and call `glfwSwapInterval(0)` after
   `InitWindow` (include the GLFW header from `vendor/raylib/src/external/glfw/include`).
2. **Bringing the window forward:** on time-up call `RestoreWindow()` and
   `SetWindowFocused()`. Wayland and some desktops don't let apps take focus, which is
   expected and fine: the chime is the main signal. Don't add workarounds.
3. **Android text input:** raylib doesn't open the on-screen keyboard on Android. It
   needs a small amount of JNI in C (`InputMethodManager.showSoftInput`) and reading
   characters from key events. If this takes more than a day, ship 0.1.0 for desktop
   only and move Android to 0.2.0.
4. **No display in a cloud or agent environment:** you can still build and run
   `make check`. For a quick look at the UI on Linux, use `xvfb-run build/eel` with a
   `EEL_SCREENSHOT=path.png` environment variable. When it's set, Eel goes through the
   screens with fake input, saves one screenshot per screen (`path-ask.png`, …), and
   quits. This is the **only** debug feature. It writes nothing unless that variable is
   set, and it stays in the release build because it's harmless.

## Milestones

Each milestone ends with something that builds, a passing `make check`, and one commit
on `main`.

1. **Skeleton:** vendor raylib and Inter, `tools/embed.c`, `font_inter.h`, the Makefile,
   and a window that opens with the background color and the title text. Add CI
   (`.github/workflows/build.yml`) building Linux, macOS (`macos-latest`) and Windows
   (MSYS2 MinGW64), each running `make check`.
2. **Time parsing:** `timeparse.c` and all the tests.
3. **ASK:** widgets (text box, button, link, checkbox), the appearing time box and Enter
   button, keyboard handling, paste.
4. **TIMER:** square, ring, digits, label, Done early.
5. **CHECK_IN, REFLECT, WAIT_CHECK:** chime, all the strings, the 90-minute line, the
   extension limits, focus and arrow keys.
6. **TURN_OFF, COUNTDOWN, `eel_power_off()`:** suggestions, name box, the cancellable
   countdown, failure message. Test shutdown on a real machine or VM, never in CI.
7. **Start at login:** `eel_autostart()`, the checkbox, `--autostart`, `--version`,
   `--help`.
8. **Polish:** animations, frame-rate throttling, HiDPI, `EEL_SCREENSHOT`, the late-night
   line, a README update with real build steps and screenshots.
9. **Android:** `Makefile.android` following raylib's Android guide, touch input, the
   on-screen keyboard, "Put the phone down". Hold to the time limit in Risk 3.
   **Moved to 0.2.0 under Risk 3.** The environment 0.1.0 was built in has no way to run
   an Android app (no device, no emulator), and the on-screen keyboard is the one part
   that can't sensibly be written blind. The small `__ANDROID__` branches already in the
   code (no start-at-login checkbox, "Put the phone down", `eel_power_off()` returning -1)
   compile on the desktop but have never run.
10. **Release 0.1.0:** tag `v0.1.0`; CI attaches `eel-linux-x86_64`, `Eel-macos.zip`
    (unsigned `.app`), `Eel-x86_64.AppImage` and `eel-windows-x86_64.exe` to the GitHub release.

## Done means

- [x] `make check` passes with no warnings on gcc and clang, in CI on Linux, macOS and
      Windows.
- [ ] One Linux binary runs under X11 **and** Wayland (GNOME and KDE at least), plus
      macOS and Windows. Android builds and the basic flow works (or Android is moved to
      0.2.0 under Risk 3).
- [ ] The full flow works with only the keyboard: ASK → TIMER → chime → CHECK_IN → each
      of the three choices → TURN_OFF → COUNTDOWN → shutdown.
- [x] Pressing `Enter` at every check-in leads toward turning off, and the countdown can
      always be cancelled with `Enter` or `Esc`.
- [ ] Shutdown works on Linux (X11 and Wayland), macOS and Windows, and Eel says clearly
      when it can't.
- [x] Tasks, reflections and names never reach the disk. The only thing Eel ever writes
      is the start-at-login entry, and only when the user asks for it (apart from
      `EEL_SCREENSHOT` screenshots, which a developer has to ask for).
- [ ] The timer stays accurate to within a second over 60 minutes, including while the
      window is minimized (on Wayland too).
- [x] No network activity: `strace -f -e trace=network build/eel` shows no
      `socket(AF_INET…)` or `socket(AF_INET6…)` calls. Local `AF_UNIX` sockets to the
      display server and audio are fine.
- [ ] Idle CPU use is close to zero (under 1% on TIMER).
- [x] README build steps work on a clean machine.

## Not in 0.1.0

Several tasks at once, saving or restoring timers, history or stats, a settings screen,
a light theme, OS notifications, tray icons, pausing timers, more sounds, translations,
accounts and sync.

## Later (not in 0.1.0)

- Android (planned for 0.2.0): `Makefile.android`, touch input, the on-screen keyboard
  through JNI, and the "Put the phone down" flow, tested on a real phone.
- Light theme, and following the system theme.
- Pause/resume a timer.
- Optional local-only history ("what did I do this week?") in a plain text file.
- Notifications through the OS when the window is hidden.
- Translations (all strings are already in `text.h`).
- Picking a chime and setting its volume.
- Your own suggestions, saved in a plain text file.
- Longer unit words in the time box ("1 hour", "30 minutes", "90 mins"). 0.1.0 accepts only
  the forms in the table above.
- A keyboard way to press "Done early" on the timer screen.
- Draw the other screens only when something on them changes, the way the timer screen
  already skips frames that would look identical.
