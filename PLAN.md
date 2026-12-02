# Eel 0.1.0 Plan

This is the plan for the first release. Rule number one is **KISS**: when in doubt, leave
it out and write it down under [Later](#later-not-in-010).

## Goal of 0.1.0

A small, nice-looking desktop app that lets someone:

1. say what they want to do,
2. give it a time limit,
3. watch a countdown ring,
4. hear one chime when the time is up, and
5. be nudged toward **turning off the computer and talking to people in real life**
   (with *more time* or *a new task* still possible),

on Linux (X11 and Wayland), macOS and Windows. Android will be built and tested as well,
but it's the last milestone and won't hold back the desktop release.

## Technical decisions

| Topic | Decision | Why |
|-------|----------|-----|
| Language | C99, no extensions | Plain, portable, works with every compiler |
| Windowing, drawing, input, audio | **raylib 5.x**, vendored as source | One C library covers all four platforms. On Linux, GLFW 3.4 inside it supports X11 and Wayland and chooses at runtime. It also has rounded rectangles, rings and text input built in. zlib license. |
| GUI widgets | Hand-written (about 3 widgets) | We only need a text box, a button and a tile, so a widget toolkit is more than we need |
| Font | One OFL font (e.g. Inter), embedded in a C header | Looks good, no font files to find at runtime |
| Chime | Made in code (a decaying sine "bell") | No audio file to ship and no licensing questions |
| Storage | None in 0.1.0 | Nothing on disk means nothing to leak |
| Network | None. No socket code at all | Privacy |
| Build | One `Makefile` (Linux, macOS, Windows through MinGW/w64devkit), plus raylib's Android makefile | Simple, no CMake |

### Code layout (target: one main file, under ~1000 lines)

```
eel/
├── src/
│   ├── main.c        # app state machine, screens, drawing
│   ├── chime.c/.h    # makes the bell sound
│   └── font_data.h   # embedded font (generated once, committed)
├── vendor/raylib/    # raylib source, pinned version
├── dist/
│   ├── linux/eel.desktop           # autostart + launcher entry
│   ├── macos/org.eel.plist         # LaunchAgent
│   └── windows/README.txt          # how to add to the Startup folder
├── Makefile
├── README.md
└── PLAN.md
```

Split `main.c` only when it actually gets hard to read.

## App design

### States

```
 ASK ──(Enter)──▶ TIMER ──(time's up, or "Done early")──▶ CHECK_IN
  ▲                 ▲                                       │
  │                 └──── more time (after a reflection) ───┤
  └───────────── new task (asks "turn off first?") ─────────┤
                                                            └── turn off ──▶ TURN_OFF ──▶ computer shuts down
```

- **ASK**: "Welcome! What do you want to do today?" and the task box. The time box
  appears below it once the task box has text. The **Enter** button appears once the
  time can be read. The Enter key does the same thing as the button.
- **TIMER**: **one task at a time.** A single large squircle in the middle of the window
  shows the task label, the time left (`mm:ss`), and a ring that empties as time passes.
  There's no way to add a second task while one is running: one thing, then the next.
  A small, quiet **Done early** link goes straight to CHECK_IN (no chime).
- **CHECK_IN**: shown when a timer reaches zero, after one chime. The window is raised
  and focused if the platform allows it. It shows "Time's up for *‹task›*." and three
  choices. **Turning off the computer is the main choice:**
  - **I'm done, turn off the computer** (large, highlighted, selected by default, so
    pressing Enter picks it): goes to TURN_OFF.
  - **I genuinely need more time** (smaller, plain): first asks one question, *"What's
    left to do?"*, and shows the total time spent in front of the screen this session.
    Then it asks how much time (same time box) and goes back to TIMER. The extra time is
    capped at half the original time; to go past that, start a new task.
  - **I have a new task** (smaller, plain): first shows *"You've been at it for ‹1h 20m›.
    Could this wait until tomorrow?"* with **Turn off instead** (default) and **Yes, it's
    needed**, which goes to ASK.
- **TURN_OFF**: the screen goes calm and dim. This is about **putting the computer away
  and going to people**. At the top Eel asks: *"Who could you talk to after this?"*, with
  an optional box to type a name or two (kept in memory only, never saved). If you type
  a name, Eel says *"Go find ‹name›."* Below that is one suggestion from a short built-in
  list. Most of them are about real-life contact, for example:
  *"Go say hi to someone in the next room."*, *"Ask someone how their day is going."*,
  *"Make a cup of tea for two."*, *"Call someone you haven't talked to in a while, then
  put the phone down."*, *"Go for a walk with someone."* A few are solo (*"Step
  outside."*, *"Get some water and stretch."*) for when nobody's around.
  Then come the buttons:
  - **Turn off computer** (large, default). Eel shows *"Save your work. Turning off in
    60 s"* with a ring that empties and a **Cancel** button. When the ring empties, Eel
    asks the OS to shut down (see [Turning off the computer](#turning-off-the-computer)).
  - **Just close Eel** (small): for when shutting down isn't possible right now, for
    example while a download is running. Eel shows one line, *"Okay. Step away for a bit
    anyway."*, and quits.

  Eel never turns off the computer by itself: it always takes your click (or Enter),
  and the 60-second countdown can always be cancelled.

### How Eel encourages turning off (without forcing it)

- **Turn off** is always the biggest button and the default choice. The other choices
  are still there and take one extra step, never a wall.
- Eel adds up continuous screen time for the session (the time timers have been running
  with no break in between). After **90 minutes**, the check-in message gets warmer and
  more direct: *"That's 1h 30m straight. Your eyes and your people would like you back."*
- Turning off points toward **other people**: the "who could you talk to?" question,
  mostly social suggestions, and nothing that sends you to another screen. No
  social-media or messaging-app suggestions: the point is talking face to face (a phone
  call is the fallback).
- No guilt, streaks, scores or shaming. Encouragement only.

### Turning off the computer

Eel asks the operating system for a normal shutdown, the same as using the system menu.
On every platform except Linux, apps get a chance to ask you to save. Eel uses no extra
privileges and no helper programs.

| Platform | How | Notes |
|----------|-----|-------|
| Linux    | `systemctl poweroff` (systemd-logind), which works the same on X11 and Wayland | Doesn't depend on any desktop environment. Most desktops allow it for the logged-in user without a password. If it fails, Eel says so and tells you to shut down from the system menu. Open apps don't get a save prompt, so Eel's 60-second "save your work" warning matters most here. |
| macOS    | `osascript -e 'tell app "System Events" to shut down'` | Apps can ask to save first. The first time, macOS asks for permission to control System Events. |
| Windows  | `ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, …)` after getting `SE_SHUTDOWN_NAME` | Normal, not forced, so apps can ask to save. |
| Android  | Not possible for normal apps | The button changes to **Put the phone down**. Eel closes and shows a reminder to press the power button. |

This is the only place Eel starts another process or calls a system API outside
raylib. Each platform's code is about 10 lines behind one function, `eel_power_off()`.

### Time input

Accept: `25` (minutes), `25m`, `90m`, `1h`, `1h30`, `1:30`. Limit: 1 minute to 12 hours.
If the input can't be read, the box gets a soft red outline and no Enter button appears.
There are no error dialogs.

### Look

- Soft, calm palette, with light and dark themes that follow the system where raylib can
  tell (and otherwise use dark).
- Rounded text boxes (`DrawRectangleRounded`), one squircle tile, and a ring drawn with
  `DrawRing`, going from full to empty.
- Short ease-in animations when the time box and Enter button appear (about 150 ms).
  Nothing flashy.
- Resizable window that scales with DPI. Simple layout math, no layout engine.

### Timing

- Use a monotonic clock (`GetTime()`) and store an *end time*, not a running counter, so
  the countdown stays accurate if frames drop or the window is hidden.
- When nothing is moving, lower the frame rate (for example 10 fps) to use less battery.

## Milestones

Each milestone ends with something that runs.

1. **Skeleton**: vendor raylib, write the Makefile, and open an empty window on Linux
   X11 and Wayland. Check Wayland with `GLFW_PLATFORM=wayland` (or raylib's equivalent
   setting).
2. **ASK screen**: welcome text, task box, time box that appears, time parsing, Enter
   button, keyboard input (typing, backspace, Enter, Tab between boxes, paste).
3. **TIMER screen**: one squircle tile, label, countdown ring, "Done early" link.
4. **Chime + CHECK_IN + TURN_OFF**: bell sound made in code, the check-in screen with
   "turn off" as the default, the reflection step for "more time", the turn-off screen with
   the "who could you talk to?" box, people-first suggestions and the cancellable 60 s
   countdown, plus `eel_power_off()` for each platform.
5. **Polish**: font, colors, light/dark themes, animations, idle frame-rate throttling,
   HiDPI.
6. **Start at login (opt-in)**: the `dist/` files and README instructions for each
   platform. Optionally an `eel --autostart on|off` command that writes or removes the
   one file for that OS. Never do this without being asked.
7. **macOS + Windows builds**: build and smoke-test on both.
8. **Android**: build with raylib's Android path (NDK), check touch input and the
   on-screen keyboard for the text boxes. No autostart on Android.
9. **Release 0.1.0**: tag `v0.1.0`, attach desktop binaries, update the README.

## Done means

- [ ] Builds with `-std=c99 -Wall -Wextra -pedantic` and no warnings on gcc and clang.
- [ ] Runs on Linux under X11 **and** under Wayland (GNOME and KDE at least), macOS and
      Windows. Android builds and the basic flow works.
- [ ] The full flow works with only the keyboard: ASK → TIMER → chime → CHECK_IN → each
      of the three choices → TURN_OFF → shutdown.
- [ ] Pressing Enter at every check-in leads to turning off the computer, and the 60 s
      countdown can always be cancelled.
- [ ] Shutdown works on Linux (X11 and Wayland), macOS and Windows, and Eel says
      clearly when it can't.
- [ ] Names typed into "who could you talk to?" never reach the disk.
- [ ] The timer stays accurate to within a second over 60 minutes, including while the
      window is minimized.
- [ ] No network calls. Check with `strace -f -e trace=network` on Linux, and grep for
      `socket`/`connect` in our own code.
- [ ] No files written, except the autostart file when the user asks for it.
- [ ] Idle CPU use is close to zero.
- [ ] README build steps work on a clean machine.

## Not in 0.1.0

To keep things simple, 0.1.0 leaves out: several tasks at once, saving or restoring timers, history or stats,
settings screens, notifications through the OS notification system, tray icons, pausing
timers, sounds other than the one chime, translations, accounts and sync.

## Later (not in 0.1.0)

- Pause/resume a timer.
- Optional local-only history ("what did I do this week?") in a plain text file.
- System notification when the window is hidden.
- Translations.
- Picking a chime and setting its volume.
- Your own suggestions, saved in a plain text file.

## Open questions

1. **Start at login**: is the opt-in `--autostart` command enough, or should the first
   launch ask "Start Eel when you log in?"
