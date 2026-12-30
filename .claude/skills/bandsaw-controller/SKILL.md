---
name: bandsaw-controller
description: Project knowledge for the bandsaw-controller repository, an ESP32 firmware and hardware build for a bandsaw with a motorized feed. Use it for any work in this repository, even small changes and questions - firmware code (motion, feed, homing, blade, emergency stop, StallGuard load, settings, display), PC tests, compiling, versions and releases, wiring, schematics, the mechanical build, serial logs from the saw, commits and pull request text. It holds the safety rules, decisions that look like bugs but are on purpose, and how changes are delivered.
---

# Bandsaw controller

Firmware (C++, Arduino core for ESP32) and build documents for a Ryobi benchtop bandsaw. A stepper pushes the
stock into the blade, and a touch screen shows the state. It is a real machine with one operator, who also
tests every change on it. A mistake here can start a blade or fail to stop one.

`README.md` is the reference for pins, controls, settings, messages and build commands, and `test/README.md` for
the tests. Read the part you need there. This skill only adds what they do not say.

| Read this | Before you |
| --- | --- |
| [references/firmware.md](references/firmware.md) | change anything in `src/` |
| [references/feed-and-load.md](references/feed-and-load.md) | touch the feed speed, StallGuard, driver modes or stall handling, or read a load log |
| [references/hardware.md](references/hardware.md) | answer a wiring or parts question, or change `docs/` or a pin |

These files describe the project at the end of December 2026 (0.4.0). The code wins where they differ. If your
change makes a line here wrong, fix the line in the same change.

## Rules that protect the operator

Keep these true in every change, and say so in the commit message if a change touches one:

- **Everything off is the safe state.** The blade relay (GPIO 25) and driver enable (GPIO 0) are active low, the
  valves (GPIO 12 and 14) active high. Every error path ends with the motor disabled.
- **The emergency stop never waits.** `emergency_watcher` has the highest priority of our tasks. It switches the outputs
  off and leaves the drawing to others, so do not add anything there that waits. Nothing may restart on release.
- **Check again after enabling.** A stop can arrive between a check and a `digitalWrite`. That is why the code
  writes the pin and then tests the emergency state again. It looks redundant, but do not simplify it.
- **The feed stops before the blade,** and the feed never starts into a blade that is not running.
- **Limit switches are read directly as well as by interrupt,** and twice, `LIMIT_CONFIRM_US` apart. The wires pick
  up spikes. Do not add a debounce that ignores edges for a time: that once hid a closed switch.
- **The firmware is not the safety device.** A second contact of the emergency stop cuts the blade motor in
  hardware. Never suggest removing or bypassing it.

## On purpose, not bugs

Ask before you change one of these:

- `en_spreadCycle(true)` selects **StealthChop** on this board, because the SPREAD pin is high and inverts it. The feed
  needs StealthChop for load readings. Homing and the handwheel use SpreadCycle.
- After a completed cut the state stays `FEEDING`, so the chart stays on the screen until Feed is pressed.
- The Blade button is ignored during a cut. Feed ends the cut.
- The 250 ms pauses around switching the blade keep its electrical pulse away from the display bus.
- A stall only changes a label. Automatic slowing is planned, but not designed or approved yet.
- `bandsaw-controller.ino` is empty. The program starts in `main.cpp`.

## Make a change

1. Look at the latest `master` and at open branches first. Work often sits on branches such as `feat/...` or `docs`.
2. Write or adjust a test for the behavior an operator would see. For a bug, watch the test fail first.
3. Change the code. Match the style around it: `this->`, Doxygen comments, `F()` strings, comments that say why.
4. Run the tests and compile, see below. The PC tests cannot find Arduino macro clashes (`_min`, `_max`), so
   compile as well after any change in `src/`.
5. Update `README.md` in the same change if a screen, setting, message or pin changed.
6. Say plainly what was only simulated and what the operator should check on the saw. Give each check as an
   action and an expected result, starting with the blade motor disconnected.

### Test

```bash
cd test && cmake --workflow --preset test             # everything, under a minute
ctest --preset test -R "emergency stop"               # one topic, after a build
```

Every test that uses `Saw` also fails on unsafe behavior in general, such as a blade that is still on after an
emergency stop. Treat that as a real finding, not as a flaky test. A known bug gets a test marked
`doctest::should_fail()`. Remove the mark when you fix it.

### Compile

```bash
.claude/skills/bandsaw-controller/scripts/build_firmware.sh
```

This does what the `build` check on GitHub does, on Linux, and never uploads. If you compile another way, run
`python3 build_number.py` first and use a folder named `bandsaw-controller`. A shallow clone fails: run
`git fetch --unshallow`.

Never flash the controller unless the operator asks for it and is at the machine.

## Deliver a change

The maintainer reviews every change and decides how it is merged:

- **Deliver patches** made with `git format-patch`, on top of the current `master` or the branch they name. Do not
  push or open a pull request unless they ask. State which commit the patch is based on and the order if there
  are several.
- **Commit subjects and pull request titles** use `type(scope): description`, such as
  `fix(motion): close air and coolant on emergency stop`. Usual scopes: motion, controller, display, settings, feed,
  core, hardware, release.
- **Commit messages are detailed:** what went wrong for the operator, why, what changed, and what has not been
  tried on the saw.
- **Give the pull request title and description** as Markdown in a code block, ready to copy.
- One topic per patch. The maintainer works on Windows, so a rename that only changes upper and lower case does
  not apply there.

`master` takes changes through pull requests. The checks are `build` and `Tests` on Linux and Windows.

## Versions and releases

`major.minor.patch` is in `version.h`, and only `release.py` changes it. Never edit it by hand or in a feature. The
build number is the count of commits since then. Tags look like `v0.4.0`. Release only when asked, following
"Versions and releases" in `README.md`.

## Where the project is going

1. 0.4.0 is released. The operator tries feeds and speeds on scrap next.
2. 0.5.0 brings the feed setup: pick a material and blade, enter the height, get a starting feed. A first version is
   on the branch `feat/feed-setup`.
3. After that, load readings should trim the feed below that value for a smooth cut.

The repository is public. Keep personal details, addresses and private links out of files, commits and images,
and strip location data from photos.
