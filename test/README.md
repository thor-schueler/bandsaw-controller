# Firmware tests

These tests run the real firmware on a PC, against a simulated ESP32, display, motor driver and saw. They need neither the controller nor the bandsaw.

## Running them

You need CMake 3.25 or newer, Ninja, Python 3 and GCC 13 or newer. Visual C++ cannot compile the firmware.

- **Windows:** `winget install BrechtSanders.WinLibs.POSIX.UCRT` installs GCC, CMake and Ninja. Open a new terminal afterwards.
- **Linux:** `sudo apt install g++ cmake ninja-build python3`

```
cd test
cmake --workflow --preset test
```

The first run downloads [doctest](https://github.com/doctest/doctest) and the PCF8575 library into `test/build`.

To run only some of the tests, use `ctest` after that:

```
ctest --preset test -R "emergency stop"
ctest --preset test --rerun-failed
```

GitHub runs the tests on Linux and Windows for every pull request, see `.github/workflows/tests.yml`.

## How it works

- `fakes/` replaces the Arduino, ESP32, display and motor driver headers. The firmware is compiled against these without any changes.
- `support/simulator.*` simulates time, pins, tasks and timers. Minutes pass in a fraction of a second, and every run gives the same result.
- `support/saw.*` is the bandsaw: the buttons, switches, handwheel and touch screen, the carriage with its limit switches, and what the outputs and the display show.
- `tests/` has the tests, one file per topic.

The tests use what an operator can see or touch, and sometimes the serial log or the stored settings. So the inside of the firmware can change without changing most of them:

```cpp
TEST_CASE("the blade does not start during an emergency stop")
{
    Saw saw;                        // switches on the controller
    saw.set_emergency_stop(true);
    saw.press(Button::Start);
    saw.run_ms(1000);
    CHECK_FALSE(saw.is_blade_on());
}
```

Every test that uses `Saw` also fails if one of these happens:

- The carriage keeps running into an end stop.
- The blade, feed motor, air or coolant are on 200 ms after the emergency stop was pressed. One test about its exact timing switches this off.
- The blade is on 200 ms after the carriage has reached the feed limit.

Use only one `Saw` per test. The firmware can only start once per process, so `ctest` runs every test in its own.

The Arduino build only compiles the main folder and `src`, so nothing in here ends up in the firmware. New files in `src` are picked up on their own. New test files must be added to `CMakeLists.txt`. If the firmware uses a new Arduino or ESP32 function, add it to `fakes/`.

## Known issues

A test for a bug that is not fixed yet describes the right behavior and is marked with `doctest::should_fail()`. It counts as passed while the bug is there. Once the bug is fixed, it turns red: remove the mark, and the test keeps the bug from coming back.

```
grep -A1 "Known issue" tests/*.cpp
```

One of them ends the whole program, so it is skipped instead. See the last test in `test_handwheel.cpp`.

## What they cannot show

Real electrical noise, the wiring, real motor load and stalls, whether the firmware is fast enough, and problems when tasks interrupt each other or run on both cores at once. In the simulation, code takes no time and only waiting does. Check this on the saw before each release, first without a blade and without material:

- [ ] Nothing starts while the controller is switched on or reset
- [ ] The emergency stop cuts the power of the blade and stops the feed, at rest, during a cut and while homing
- [ ] After the release, nothing starts on its own and the saw can be used again
- [ ] Homing stops at the home switch, and a cut stops the feed and the blade at the feed limit
- [ ] The handwheel moves the carriage in the right direction and stops at both limits
- [ ] Air and coolant follow the blade on Auto, and close when the blade stops
- [ ] The display stays complete while the blade switches on and off
- [ ] The touch buttons react where they are drawn, and settings are still there after a restart
- [ ] With material: the load chart reacts to the cut
