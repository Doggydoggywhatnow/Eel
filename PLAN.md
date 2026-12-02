# Eel 0.1.0 Plan

This is the plan for the first release. Rule number one is **KISS**: when in doubt, leave
it out and write it down under [Later](#later-not-in-010).

## Goal of 0.1.0

A small, nice-looking desktop app that lets someone:

1. say what they want to do,
2. give it a time limit,
3. watch a countdown ring,
4. hear one chime when the time is up, and
5. be nudged toward **taking a break and talking to people in real life** (with *more
   time* or *a new task* still possible),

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
 ASK ──(Enter)──▶ TIMERS ──(timer ends)──▶ CHECK_IN
  ▲                 │ ▲                       │
  │ (+ new task)    │ └── more time (after ───┤
  │                 │     a short reflection) │
  └─────────────────┘◀──── new task ──────────┤  (offers a break first)
                                              └── take a break ──▶ BREAK ──▶ GOODBYE / ASK
```

- **ASK**: "Welcome! What do you want to do today?" and the task box. The time box
  appears below it once the task box has text. The **Enter** button appears once the
  time can be read. The Enter key does the same thing as the button.
- **TIMERS**: a grid of squircle tiles. Each tile shows a task label, the time left
  (`mm:ss`), and a ring that empties as time passes. A small **+** button goes back to
  ASK to add another task. 0.1.0 allows several timers at once (up to 8 is plenty).
- **CHECK_IN**: shown when a timer reaches zero, after one chime. The window is raised
  and focused if the platform allows it. It shows "Time's up for *‹task›*." and three
  choices. **The break is the main choice:**
  - **Take a break** (large, highlighted, selected by default, so pressing Enter picks
    it): goes to BREAK.
  - **I genuinely need more time** (smaller, plain): first asks one question, *"What's
    left to do?"*, and shows the total time spent in front of the screen this session.
    Then it asks how much time (same time box) and goes back to TIMERS. The extra time is
    capped at half the original time; to go past that, start a new task.
  - **I have a new task** (smaller, plain): first shows *"You've been at it for ‹1h 20m›.
    A 5-minute break first?"* with **Break first** (default) and **Skip**.
- **BREAK**: the screen goes calm and dim. The break is about **people first**. At the
  top Eel asks: *"Who could you talk to right now?"*, with an optional box to type a name
  or two (kept in memory only, never saved). If you type a name, the break screen says
  *"Go find ‹name›. Eel will wait."* Below that is one suggestion from a short built-in
  list. Most of them are about real-life contact, for example:
  *"Go say hi to someone in the next room."*, *"Ask someone how their day is going."*,
  *"Make a cup of tea for two."*, *"Call someone you haven't talked to in a while, then
  put the phone down."*, *"Go for a short walk with someone."* A few are solo
  (*"Step outside."*, *"Get some water and stretch."*) for when nobody's around.
  There's a gentle break countdown (default 10 minutes; 5, 10 or 15 to choose from) shown
  as a ring that **fills up** instead of emptying, so a break feels like recharging. When
  it ends, one soft chime and two buttons: **I'm done for now** (goes to GOODBYE) and
  **Back to it** (goes to ASK).
- **GOODBYE**: a short, warm message that points at people, for example: *"Nice work.
  Go spend some time with someone you like."* There's
  a **Close Eel** button. Eel does **not** log you out of the computer.

### How Eel encourages breaks (without forcing them)

- The break is always the biggest button and the default choice. The other choices are
  still there and take one extra step, never a wall.
- Eel adds up continuous screen time for the session (the time timers have been running
  with no break in between). After **90 minutes**, the check-in message gets warmer and
  more direct: *"That's 1h 30m straight. Your eyes and your people would like a break."*
- Leaving the break early is fine: a small **End break** link is always there, and Eel
  doesn't comment on it.
- Breaks point toward **other people**: the "who could you talk to?" question, mostly
  social suggestions, and a goodbye that sends you to someone, not to another screen.
  No social-media or messaging-app suggestions: the point is talking face to face (a
  phone call is the fallback).
- No guilt, streaks, scores or shaming. Encouragement only.

### Time input

Accept: `25` (minutes), `25m`, `90m`, `1h`, `1h30`, `1:30`. Limit: 1 minute to 12 hours.
If the input can't be read, the box gets a soft red outline and no Enter button appears.
There are no error dialogs.

### Look

- Soft, calm palette, with light and dark themes that follow the system where raylib can
  tell (and otherwise use dark).
- Rounded text boxes (`DrawRectangleRounded`), squircle tiles, and a ring drawn with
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
3. **TIMERS screen**: squircle tiles, labels, countdown ring, `+` button, several timers.
4. **Chime + CHECK_IN + BREAK**: bell sound made in code, the check-in screen with the
   break as the default, the reflection step for "more time", the break screen with its
   filling ring, the "who could you talk to?" box and the
   people-first suggestions, GOODBYE.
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
- [ ] The full flow works with only the keyboard: ASK → TIMERS → chime → CHECK_IN → each
      of the three choices → BREAK → GOODBYE.
- [ ] Pressing Enter at every check-in leads to a break.
- [ ] Names typed into "who could you talk to?" never reach the disk.
- [ ] The timer stays accurate to within a second over 60 minutes, including while the
      window is minimized.
- [ ] No network calls. Check with `strace -f -e trace=network` on Linux, and grep for
      `socket`/`connect` in our own code.
- [ ] No files written, except the autostart file when the user asks for it.
- [ ] Idle CPU use is close to zero.
- [ ] README build steps work on a clean machine.

## Not in 0.1.0

To keep things simple, 0.1.0 leaves out: saving or restoring timers, history or stats,
settings screens, notifications through the OS notification system, tray icons, pausing
timers, sounds other than the one chime, translations, accounts and sync.

## Later (not in 0.1.0)

- Pause/resume a timer.
- Optional local-only history ("what did I do this week?") in a plain text file.
- System notification when the window is hidden.
- Translations.
- Picking a chime and setting its volume.
- Your own break suggestions and break lengths, saved in a plain text file.

## Open questions

1. **Several timers at once**: the idea mentions timers being *added* to the view, so
   0.1.0 plans for several. Should it be one task at a time to keep focus?
2. **Start at login**: is the opt-in `--autostart` command enough, or should the first
   launch ask "Start Eel when you log in?"
