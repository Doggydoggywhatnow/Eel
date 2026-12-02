# Eel

**A gentle timer that asks you what you came to your computer to do.**

> Status: planning. Nothing is built yet. See [PLAN.md](PLAN.md) for the road to 0.1.0.

Eel opens when your computer starts and asks one question:

> **Welcome! What do you want to do today?**

You type a task, say how long it should take, and press Enter. Eel shows the task as a
rounded tile with a ring that slowly empties as time passes. When the time is up, Eel
chimes once and asks:

- **Can I take a break?** (the big, default button)
- Do I genuinely need more time?
- Do I have a new task?

Eel is on the side of the break. It asks *"Who could you talk to right now?"*, suggests
something like *"Ask someone how their day is going"* or *"Make a cup of tea for two"*,
and quietly counts down a short break while you're away from the screen. :)

The aim is **more thoughtful computer use and more time with real people**: decide why
you're here, do that thing, then go see someone.

## How it works

1. **Ask.** A welcome line and one empty rounded text box: *what do you want to do?*
2. **Time.** Once you start typing, a second box of the same size appears below it: *how
   long?* (for example `25`, `90m`, `1h`, `1:30`).
3. **Enter.** Once there's a valid time, an **Enter** button appears. Press it, or press
   the Enter key.
4. **Focus.** The view changes to timer mode: your one task, as a squircle tile with its
   label and a ring counting down. Only one task at a time.
5. **Check in.** The timer rings once. **Take a break** is the big, default choice. *More
   time* asks first what's left to do, and *new task* offers a short break first.
6. **Break.** Eel asks who you could talk to, suggests something to do with another
   person, and shows a calm ring that fills up while you're away. Then you can call it a
   day or come back to a new task.

## Principles

- **Keep it simple.** One small program, one window, one task at a time, no accounts, no settings maze.
- **Private by design.** No telemetry, analytics, crash reporting, update checks, or
  network code of any kind. Eel never connects to the internet.
- **People over screens.** Eel actively encourages breaks, and its suggestions point
  toward talking to people face to face.
- **Your autonomy.** Eel suggests and never forces. It does not lock your screen, log
  you out, block apps, or nag. Starting Eel at login is opt-in and easy to undo.
- **Portable.** Written in plain C99 and runs on Linux (X11 *and* Wayland), macOS,
  Windows and Android.

## Platforms

| Platform | Display / backend          | Start at login              |
|----------|----------------------------|-----------------------------|
| Linux    | X11 or Wayland (picked at runtime) | XDG autostart `.desktop` file |
| macOS    | Cocoa                      | LaunchAgent `.plist`        |
| Windows  | Win32                      | Shortcut in the Startup folder |
| Android  | NativeActivity             | Not supported; open it from the launcher |

## Building

*Not available yet.* The planned build is one `make` command on each desktop platform.
The only dependency is [raylib](https://www.raylib.com) (zlib license), a small C
library for windows, drawing, input and audio. [PLAN.md](PLAN.md) has the details.

## Privacy

Eel has no network code at all. In 0.1.0 it doesn't write any files either: your tasks
stay in memory and are gone when you close the app. The only file you might create is
the optional start-at-login entry, and you can delete it whenever you like. Names you
type into "who could you talk to?" are never saved.

## License

Public domain ([The Unlicense](LICENSE)). raylib is zlib-licensed, and the bundled font
will use the SIL Open Font License.
