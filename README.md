# Eel

**A gentle timer that asks you what you came to your computer to do.**

> Status: the desktop app for 0.1.0 is written and runs on Linux (tested on X11). The
> macOS and Windows builds are made by CI on every push, but nobody has run them on a real
> machine yet, Wayland hasn't been tried either, and Android isn't built yet. Turning the
> computer off has not been tried on a real machine. See [PLAN.md](PLAN.md) for what's left.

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

| Ask | Timer |
|-----|-------|
| ![Eel asking what you want to do, with a time box and an Enter button](assets/screenshots/ask.png) | ![A rounded tile with a ring that is emptying and 14:32 left](assets/screenshots/timer.png) |

| Check in | Turn off |
|----------|----------|
| ![The check-in: the big "I'm done, turn off the computer" button and two quiet ones](assets/screenshots/check_in.png) | ![Who could you talk to after this? with a suggestion and the Turn off button](assets/screenshots/turn_off.png) |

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
   computer down. (On Android, once there is an Android version, it will remind you to put
   the phone down instead.)

You can go through the whole flow with the keyboard alone: `Enter` picks the highlighted
choice, `Tab` and the arrow keys move between choices, and `Esc` cancels the shutdown
countdown.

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
- **Portable.** Written in plain C99, for Linux (X11 *and* Wayland), macOS and Windows,
  with Android planned for 0.2.0.

## Platforms

| Platform | Display / backend          | Start at login              |
|----------|----------------------------|-----------------------------|
| Linux    | X11 or Wayland (picked at runtime) | XDG autostart `.desktop` file |
| macOS    | Cocoa                      | LaunchAgent `.plist`        |
| Windows  | Win32                      | `HKCU\…\Run` registry entry |
| Android  | NativeActivity (planned for 0.2.0) | Not supported; open it from the launcher |

## Building

You need a C compiler and `make`. The only dependency, [raylib](https://www.raylib.com)
5.5 (zlib license), is included in `vendor/raylib`, and so is the Inter font, so there's
nothing to download.

**Linux** (Debian and Ubuntu package names; other distributions have the same things under
other names). Eel is built with both X11 and Wayland support:

```bash
sudo apt install build-essential libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev \
    libxcursor-dev libxi-dev libwayland-dev libxkbcommon-dev wayland-protocols pkg-config
make
build/eel
```

**Linux AppImage**: one file that is meant to run on most current Linux desktops without
installing anything. Download `Eel-x86_64.AppImage` from the release, then:

```bash
chmod +x Eel-x86_64.AppImage
./Eel-x86_64.AppImage
```

To build it yourself you need [appimagetool](https://github.com/AppImage/appimagetool) (the
build never downloads anything, so you point it at the one you have). An AppImage needs at
least the glibc of the system it was built on, which is why CI builds the released one on
Ubuntu 22.04:

```bash
make appimage APPIMAGETOOL=/path/to/appimagetool
```

If you turn on "Start Eel when I log in" from an AppImage, the entry points at the
`.AppImage` file, so keep it where it is.

**macOS** (install the compiler once with `xcode-select --install`). `make app` builds an
unsigned `build/Eel.app`, so macOS will ask you to allow it the first time:

```bash
make
make app
```

**Windows** ([MSYS2](https://www.msys2.org), in the "MSYS2 MinGW x64" shell):

```bash
pacman -S make mingw-w64-x86_64-gcc
make
```

That gives you `build/eel.exe`. Other targets:

```bash
make check    # run the tests, then check that src/ has no network code and no stray file code
make clean    # remove build/ and raylib's build products
make font     # regenerate src/font_inter.h from assets/fonts (only needed if the fonts change)
```

CI builds and checks Eel on Linux (gcc and clang), macOS and Windows on every push, with
warnings turned into errors. [PLAN.md](PLAN.md) has the details.

### Command line

```bash
eel --version                  # eel 0.1.0
eel --help
eel --autostart on|off|status  # start Eel at login (off by default)
```

### Looking at the screens without a display

For development and for screenshots in a cloud or CI environment, set `EEL_SCREENSHOT`.
Eel then goes through its screens with fake input, writes one picture per screen
(`shots-ask.png`, `shots-timer.png`, ...) and quits. Without the variable it writes nothing.

```bash
EEL_SCREENSHOT=shots.png xvfb-run build/eel
```

## Privacy

Eel has no network code at all. In 0.1.0 it doesn't write any files either: your tasks
stay in memory and are gone when you close the app. The only file you might create is
the optional start-at-login entry, and you can delete it whenever you like. Names you
type into "who could you talk to?" are never saved. (Your graphics driver may keep its own
cache of compiled shaders, as it does for any program that draws. That is the driver's, and
it holds nothing you typed.)

## License

Public domain ([The Unlicense](LICENSE)). raylib is zlib-licensed, and the bundled font,
Inter, is under the SIL Open Font License ([assets/fonts/OFL.txt](assets/fonts/OFL.txt)).
