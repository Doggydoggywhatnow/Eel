# Instructions for coding agents

You're building **Eel**. [PLAN.md](PLAN.md) is the spec: follow it, including the exact
strings, sizes and colors. [README.md](README.md) is the user-facing description.

## Rules

- **Git:** commit and push straight to `main`. Don't create other branches or pull
  requests. Make one commit per milestone (smaller commits inside a milestone are fine).
- **KISS:** if something isn't in PLAN.md, don't add it. If you think it's needed, add
  it to "Later" in PLAN.md instead and mention it in your summary.
- **Plain C99** (`-std=c99 -Wall -Wextra -pedantic`), no C++, and no dependencies other
  than the vendored raylib 5.5 and the embedded Inter font.
- **Privacy:** no network code, telemetry, analytics, crash reporting or update checks,
  ever. Nothing the user types is written to disk. `make check` enforces part of this, so
  keep it passing.
- **Autonomy:** Eel never shuts down the computer, changes autostart or writes files
  unless the user explicitly asks for it in the UI or on the command line.
- **Don't edit** `LICENSE` or raylib's source (see PLAN.md, "Getting the dependencies").
- **Shutdown:** never call `eel_power_off()` in CI, tests or your own environment.
  Test it on a real machine or VM.

## Working through the plan

1. Do the milestones in order. Each one must build and pass `make check` before you
   commit it.
2. With no display (cloud or CI), use `make check` and `xvfb-run` with `EEL_SCREENSHOT`
   (PLAN.md, Risk 4) to look at the screens.
3. Things you can't check in your environment, such as Wayland, macOS, Windows, real
   shutdown and Android: say so plainly in your summary. Don't claim they work.
4. When a milestone is done, tick the matching "Done means" items in PLAN.md only if you
   actually checked them.
