# Firmware

## Structure

`main.cpp` loads `Config` and creates `Controller`, which owns the three parts and connects them with callbacks:

| Part | Job | Core |
| --- | --- | --- |
| `Inputs` | PCF8575 expander, emergency stop, handwheel | 1 |
| `Motion` | Blade, stepper, valves, limits, state | 1 |
| `Display` | Screens, touch, settings, alerts (LovyanGFX) | 0 |

`Motion` and `Inputs` do not know `Display`. Keep it that way and add a callback in `Controller::begin()` instead.

`Motion::_state` is `IDLE`, `HOMING`, `FEEDING`, `LOCKED` (settings or alerts are open) or `SHUTDOWN` (emergency stop).

## Tasks

- **Stopping:** set the stop flag and wait with `request_task_stop()`. The task clears its own handle at the end. Never
  delete a task from outside. It can hold a mutex or leave the motor on.
- **A timeout means that the task still runs.** `home(nullptr)` and `feed(nullptr)` return false then. Do not start
  something new as if it had stopped.
- **The stepper has one user at a time.** Homing and cutting set the state first and then call
  `wait_for_manual_feed()`. The handwheel task claims first and then looks at the state. The opposite order is what
  makes it safe.
- **One command at a time:** `CommandGuard` in `Controller`. A new command that waits or draws needs it too. Stopping
  the blade must stay possible while another command runs.
- **After every wait in a command,** compare `get_ems_count()` with the value from its start. The emergency stop may have
  been pressed and released in the meantime, so the current state is not enough.
- **Interrupt handlers** are `IRAM_ATTR` and do not log, allocate or use I2C.

## Inputs

Everything on the expander is active low. Use `Inputs::digitalReadEx()`. The library's own `digitalRead` can return an old
value and has hidden a pressed emergency stop. The first index of `register_command` is the screen: numbers 0 to 15 on
the main screen are expander pins, higher ones and those of other screens are touch areas.

## Display

- Take `_display_mutex` before anything that uses the SPI bus. Display and touch share it.
- Pictures are RGB565 arrays (not byte-swapped) in the `.cpp` files, made from a PNG in `assets/` with the same or a
  similar name. Change both. There is no converter in the repository.
- The work area sprite is by far the largest. Check that `createSprite` worked before you rely on a sprite.

## Memory

Assume that there is no PSRAM: GPIO 16 and 17 are used for the motor driver. So memory is tight, and **the largest free block matters more than the total.** After
homing or a feed, the largest free blocks were about 110 KB and 37 KB, and the work area sprite takes 87 KB.

- Do not use `%f` in a task that keeps running. Its first use allocates memory for good and splits the largest block.
  `write_fnumber_into_sprite` shows the way around it.
- Task stacks are small (2 to 4 KB) and trimmed on purpose. The log prints their high water marks once a minute. A mark
  only covers what has been used since the start.
- The build has no exceptions, so a failed `new` ends in a restart.
- The app partition is 2 MB, and version 0.4.0 fills 81 % of it. Pictures are the easiest way to run out.

## Settings

A setting is one line in a field list in `src/config/config.h`. The screen, storage, limits and log come from it. The
README explains how to add one. What goes wrong most often:

- Shrink `reserved` by the exact size, padding included. `static_assert` checks the total. **Never change the size of a
  section**, because the stored settings would be lost.
- A new section has to be added in many places: `config.h`, `load`, `store` and `print` in `config.cpp`, the lists and
  switches in `settings.cpp`, and `register_command` in `Controller::begin()`. Search for `FEEDING_SETTINGS`,
  `Feeding()` and `DYNAMIC_FEEDING`, and repeat each place.
- Tuning values belong here and not in a `#define`, so that the operator can change them at the saw.

## Tests and what they miss

`test/` compiles the unchanged firmware against fakes and simulates time. Use what an operator sees and touches, so that
tests survive a rewrite. Add a new test file to `test/CMakeLists.txt`, and a new Arduino or ESP32 function to
`test/fakes/`. Test names may only have letters, digits, spaces, dots and hyphens.

Code takes no time in the simulation, tasks do not interrupt each other, and there is no noise, real load or memory
shortage. Reason about these by hand: races between the cores, the largest free block and stack use. The firmware also
runs in Espressif's QEMU with inputs and touch stubbed, which has found memory faults that the tests cannot.

## Known gaps

- A stall does not slow or stop the feed.
- Homing has no time limit. A home switch that never closes is not noticed. The travel is 4 inches (101.6 mm).
- A handwheel move stops about 20 steps early (`DEAD_BAND`), and fast turns drop steps. A fix changes how the wheel
  feels, so ask first.
