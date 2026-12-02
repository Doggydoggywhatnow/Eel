# Eel

**A gentle timer that asks you what you came to your computer to do.**

> Status: planning. Nothing is built yet. See [PLAN.md](PLAN.md) for the road to 0.1.0.

Eel opens when your computer starts and asks one question:

> **Welcome! What do you want to do today?**

You type a task, say how long it should take, and press Enter. Eel shows the task as a
rounded tile with a ring that slowly empties as time passes. When the time is up, Eel
chimes once and asks:

- **Am I done? Then turn off the computer.** (the big, default button)
- Do I genuinely need more time?
- Do I have a new task?

Eel is on the side of turning off. It asks *"Who could you talk to after this?"*,
suggests something like *"Ask someone how their day is going"* or *"Make a cup of tea for
two"*, gives you 60 seconds to save your work, and shuts the computer down. :)

The aim is **more thoughtful computer use and more time with real people**: decide why
you're here, do that thing, turn the computer off, then go see someone.

## How it works

1. **Ask.** A welcome line and one empty rounded text box: *what do you want to do?*
2. **Time.** Once you start typing, a second box of the same size appears below it: *how
   long?* (for example `25`, `90m`, `1h`, `1:30`).
3. **Enter.** Once there's a valid time, an **Enter** button appears. Press it, or press
   the Enter key.
4. **Focus.** The view changes to timer mode: your one task, as a squircle tile with its
   label and a ring counting down. Only one task at a time.
5. **Check in.** The timer rings once. **Turn off the computer** is the big, default
   choice. *More time* asks first what's left to do, and *new task* asks whether it could
   wait until tomorrow.
6. **Turn off.** Eel asks who you could talk to, suggests something to do with another
   person, then counts down 60 seconds (cancellable) so you can save, and shuts the
   computer down. On Android it reminds you to put the phone down instead.

## Principles

- **Keep it simple.** One small program, one window, one task at a time, no accounts, no settings maze.
- **Private by design.** No telemetry, analytics, crash reporting, update checks, or
  network code of any kind. Eel never connects to the internet.
- **People over screens.** Eel actively encourages turning the computer off, and its
  suggestions point toward talking to people face to face.
- **Your autonomy.** Eel suggests and never forces. It only shuts down after you click,
  always with a 60-second countdown you can cancel, and there's always a "just close
  Eel" option. It doesn't lock your screen, block apps or nag. Starting Eel at login is off until you tick
  **Start Eel when I log in**, and unticking it removes the entry.
- **Portable.** Written in plain C99 and runs on Linux (X11 *and* Wayland), macOS,
  Windows and Android.

## Platforms

| Platform | Display / backend          | Start at login              |
|----------|----------------------------|-----------------------------|
| Linux    | X11 or Wayland (picked at runtime) | XDG autostart `.desktop` file |
| macOS    | Cocoa                      | LaunchAgent `.plist`        |
| Windows  | Win32                      | `HKCU\…\Run` registry entry |
| Android  | NativeActivity             | Not supported; open it from the launcher |

## Building

*Not available yet.* The planned build is one `make` command on each desktop platform.
The only dependency is [raylib](https://www.raylib.com) 5.5 (zlib license), a small C
library for windows, drawing, input and audio. It's included in the repository, so
there's nothing extra to install apart from a C compiler (and the X11/Wayland
development headers on Linux). [PLAN.md](PLAN.md) has the details.

## Privacy

Eel has no network code at all. In 0.1.0 it doesn't write any files either: your tasks
stay in memory and are gone when you close the app. The only file you might create is
the optional start-at-login entry, and you can delete it whenever you like. Names you
type into "who could you talk to?" are never saved.

## License

Public domain ([The Unlicense](LICENSE)). raylib is zlib-licensed, and the bundled font
will use the SIL Open Font License.
