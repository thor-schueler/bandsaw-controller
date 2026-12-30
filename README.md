# Bandsaw Controller

ESP32 firmware for a bandsaw with a motorized feed carriage. It switches the blade, feeds the
stock, homes the carriage, controls air blast and coolant, and shows the machine state on a
480x320 touch screen.

![Cutting with automatic feed](docs/images/cutting.png)

> **Safety:** the emergency stop must cut power to the blade in hardware. The firmware
> is not a substitute: its emergency stop input only disables the feed motor, releases the blade relay
> and closes the air and coolant valves. Read the [known issues](#known-issues) before you run the
> machine. Some of them affect automatic stops.

## Contents

- [About this guide](#about-this-guide)
- [What it does](#what-it-does)
- [How it fits together](#how-it-fits-together)
- [Hardware](#hardware)
- [Pin wiring](#pin-wiring)
- [Mechanical build](#mechanical-build)
- [Build](#build)
- [Flash](#flash)
- [First start](#first-start)
- [Using the controller](#using-the-controller)
- [Settings](#settings)
- [Messages and troubleshooting](#messages-and-troubleshooting)
- [Changing the firmware](#changing-the-firmware)
- [Known issues](#known-issues)
- [License](#license)

## About this guide

This guide was written from the source code, not from a schematic or the machine. Anything the code
does not state is marked **(guess)**. Check those items against your hardware before you wire it.

The screenshots are rendered, not photographed. The firmware's own code drew them on a PC with
simulated switches, handwheel and motor driver. The layout is what the firmware draws, but the version
number and the feed and load values are examples.

## What it does

| Function | Behavior |
| --- | --- |
| Blade | A button or the screen turns the blade on and off. |
| Automatic feed | Starts the blade if needed and feeds toward the blade until the feed limit. The screen charts feed rate and motor load. |
| Manual feed | The handwheel moves the carriage. The screen plots the speed. |
| Homing | Moves the carriage away from the blade to the home limit. |
| Air and coolant | Each has Off, On and Auto. Auto follows the blade. |
| Lights | Shows the state of the warm and cold work lights and can switch a separate light strip with them. |
| Alerts and settings | Keeps a list of recent alerts, and stores settings in flash memory. |

## How it fits together

```mermaid
flowchart LR
    subgraph Operator
        BTN[Buttons and switches]
        EMS[Emergency stop contact]
        WHEEL[Handwheel encoder]
        TFT[Touch screen]
    end
    subgraph Machine
        LIM[Home and feed limit switches]
        MOTOR[Feed motor]
        BLADE[Blade relay]
        SOL[Air and coolant solenoids]
        STRIP[Light strip]
    end
    EXP[PCF8575 input expander]
    TMC[TMC2209 driver]
    ESP[ESP32]
    BTN --> EXP
    EMS --> EXP
    EXP -- I2C --> ESP
    WHEEL --> ESP
    TFT <-- SPI --> ESP
    LIM --> ESP
    ESP -- step, direction, UART --> TMC
    TMC -- stall signal --> ESP
    TMC --> MOTOR
    ESP --> BLADE
    ESP --> SOL
    ESP --> STRIP
```

In the firmware, `Controller` connects three parts: `Inputs` reads the expander and the handwheel,
`Motion` runs the outputs and the feed motor, and `Display` draws the screens and handles touch. Each
part runs its own FreeRTOS tasks. Display tasks run on core 0, and motion and input tasks on core 1.

## Hardware

| Part | Details |
| --- | --- |
| Controller | ESP32 (the original ESP32, not S2, S3 or C3) with 4 MB flash. The build targets the generic "ESP32 Dev Module". The exact board is not named in the code. |
| Display | 320x480 SPI panel with an ST7796 controller and an XPT2046 touch controller on the same bus |
| Feed motor driver | TMC2209 with UART, address 0, configured for 2000 mA RMS and a 0.10 ohm sense resistor |
| Feed motor | 200 step/rev stepper motor |
| Input expander | PCF8575, I2C address `0x20` |
| Handwheel | Quadrature encoder |
| Limit switches | Two, active low |
| Blade relay | One, active low |
| Air and coolant | Two solenoid outputs, active high. They need a driver stage such as a MOSFET or relay **(guess)**. |
| Light strip | One output, active high. It needs a driver stage **(guess)**. |

Supply voltages, the wiring of the power side and the part numbers of the relay, solenoids, motor
and encoder are not in the repository.

## Pin wiring

### ESP32

| GPIO | Connects to | Direction | Notes |
| --- | --- | --- | --- |
| 18 | Display and touch SCLK | Out | Shared SPI bus |
| 23 | Display and touch MOSI | Out | Shared SPI bus |
| 19 | Display and touch MISO | In | Shared SPI bus |
| 21 | Display DC | Out | |
| 5 | Display CS | Out | |
| 4 | Touch CS | Out | |
| 22 | Touch IRQ | In | Internal pull-up, active low |
| 17 | TMC2209 PDN_UART (ESP32 TX) | Out | Through a 1K resistor |
| 16 | TMC2209 PDN_UART (ESP32 RX) | In | Conflicts with PSRAM on some modules, see below |
| 2 | TMC2209 STEP | Out | |
| 15 | TMC2209 DIR | Out | High moves toward the blade |
| 0 | TMC2209 EN | Out | Active low |
| 13 | TMC2209 DIAG | In | Internal pull-up, stall on rising edge |
| 33 | Home limit switch | In | Active low |
| 35 | Feed limit switch | In | Active low |
| 25 | Blade relay | Out | Active low |
| 12 | Air solenoid | Out | Active high |
| 14 | Coolant solenoid | Out | Active high |
| 32 | Light strip | Out | Active high |
| 26 | PCF8575 SDA | In/out | |
| 27 | PCF8575 SCL | Out | |
| 34 | PCF8575 INT | In | Falling edge |
| 39 | Handwheel channel A | In | Swap A and B if the direction is reversed |
| 36 | Handwheel channel B | In | |

The display's reset pin is not driven. Tie it high. How the display backlight is powered is not in
the code.

Notes that follow from the ESP32 itself:

- GPIO 34, 35, 36 and 39 have no internal pull-ups, and the firmware does not enable one on
  GPIO 33. Use external pull-ups for the limit switches, the expander interrupt and the encoder,
  unless your modules already have them **(guess)**.
- GPIO 0, 2, 5, 12 and 15 set the boot mode. Whatever you connect must not pull GPIO 0 low or
  GPIO 12 high at power-up. If the board fails to boot or flash, disconnect these pins first.
- ESP32-WROVER modules use GPIO 16 and 17 for PSRAM. The build enables PSRAM, but the firmware also
  uses those pins for the TMC2209. Use a module without PSRAM on these pins, such as an ESP32-WROOM
  **(guess)**. The firmware checks for PSRAM and has a path for running without it.

### PCF8575 expander

All inputs are active low: each switch connects its pin to ground when closed. The expander numbers
its pins P0 to P15 here. Many boards label P8 to P15 as P10 to P17.

| Pin | Input | Type |
| --- | --- | --- |
| P0 | Engage feed | Momentary button |
| P1 | Blade start/stop | Momentary button |
| P2 | Cold light | Maintained switch |
| P3 | Warm light | Maintained switch |
| P4 | Air On | Maintained switch |
| P5 | Air Auto | Maintained switch |
| P6 | Coolant On | Maintained switch |
| P7 | Coolant Auto | Maintained switch |
| P8 | Home | Momentary button |
| P9 to P14 | Unused | |
| P15 | Emergency stop | Low means stopped |

The switch types are inferred from how the firmware reacts to press and release **(guess)**. P15
must be high for normal operation, so the emergency stop contact has to close to ground when the
button is pressed.

## Mechanical build

_To be added: the feed carriage, drive train, mounts and enclosure._

Until then, these are the mechanical values the firmware assumes. They set the feed rate shown on
the screen. If yours differ, change them in `src/motion/motion.h`.

| Value | Firmware default | Setting |
| --- | --- | --- |
| Motor | 200 steps per revolution | `MOTOR_STEPS_PER_REV` |
| Microsteps | 4 | `MOTOR_MICROSTEPS` |
| Pulley reduction | 20T:80T (4:1) | `GEAR_RATIO` |
| Leadscrew lead | 4 mm (TR8x4) | `LEADSCREW_LEAD_MM` |

With these values, one motor step pulse moves the carriage 0.00125 mm. The step rates in the same
file give these speeds:

| Motion | Default | Range with the handwheel |
| --- | --- | --- |
| Automatic feed | 1.18 IPM | 0.14 to 2.95 IPM |
| Homing | 9.4 IPM | 0.3 to 17.7 IPM |
| Manual feed | Follows the wheel | 0.14 to 5.9 IPM |

## Build

You need [Arduino CLI](https://docs.arduino.cc/arduino-cli/installation/). The commands below use
Bash. The folder must be named `bandsaw-controller`, like the `.ino` file. That file is empty on
purpose: the program starts in `main.cpp`.

1. Install the ESP32 core:

   ```bash
   ESP32_INDEX=https://espressif.github.io/arduino-esp32/package_esp32_index.json
   arduino-cli core update-index --additional-urls "$ESP32_INDEX"
   arduino-cli core install esp32:esp32@3.3.11 --additional-urls "$ESP32_INDEX"
   ```

   The repository does not pin a core version. 3.3.11 is the version the automatic build uses. An
   earlier revision of the VS Code settings named it **(guess)**.

2. Install the libraries listed in `sketch.yaml`:

   ```bash
   arduino-cli lib install "PCF8575 library@2.0.1" ArduinoJson@6.21.0 LovyanGFX@1.2.21 TMCStepper@0.7.3
   ```

3. Compile from the repository folder. The first line works out the build number, so run it before
   every build. It needs Python and a full git clone:

   ```bash
   python3 build_number.py
   FQBN=esp32:esp32:esp32:JTAGAdapter=default,PSRAM=enabled,PartitionScheme=default,CPUFreq=240,FlashMode=qio,FlashFreq=80,FlashSize=4M,UploadSpeed=921600,LoopCore=1,EventsCore=1,DebugLevel=error,EraseFlash=none,ZigbeeMode=default
   arduino-cli compile --fqbn "$FQBN" \
     --build-property "compiler.cpp.extra_flags=-DARDUINO_LOOP_STACK_SIZE=3052 -DARDUINOJSON_USE_PSRAM=1 -MMD -c -fno-exceptions" \
     --build-property build.partitions=partitions \
     --build-property upload.maximum_size=2097152 \
     --output-dir build .
   ```

These are the settings from `.vscode/arduino.json`, except the maximum size. That file allows 4 MB,
but the app partition in `partitions.csv` holds 2 MB.

In VS Code, the Arduino extension reads the same file. It also runs `build_number.py` before each
build. The port is set to `COM3`, so change it to yours.

GitHub Actions compiles the firmware on every push and pull request. See
`.github/workflows/build.yml`.

## Flash

1. Connect the ESP32 over USB and find its port with `arduino-cli board list`.
2. In the same shell, upload the build. Replace the port with yours, such as `COM3` or
   `/dev/ttyUSB0`:

   ```bash
   arduino-cli upload --fqbn "$FQBN" --port /dev/ttyUSB0 --input-dir build .
   ```

3. Open the serial log. It should start with the firmware version:

   ```bash
   arduino-cli monitor --port /dev/ttyUSB0 --config baudrate=115200
   ```

If the upload does not start, hold the board's BOOT button while it connects **(guess)**.

## First start

Do this with the blade motor disconnected from power.

1. Open the serial log and restart the board. Check the firmware version and the "Total PSRAM" line.
   Anything above 0 means that the module has PSRAM, which can conflict with GPIO 16 and 17.
2. On a new board, the log shows three errors about the length of the settings sections. They are
   expected, because no settings are stored yet. The defaults are used until you save.
3. The screen should show Manual Feeding Mode. Move the carriage to the middle of its travel. Start
   homing with your hand on the emergency stop, and stop it again after a moment. The carriage must
   move away from the blade. If it moves toward the blade, reverse one motor coil.
4. Turn the handwheel. If one direction feels reversed, swap the encoder channels. Close each limit
   switch by hand and check that the carriage stops moving toward it.
5. Turn air and coolant on, then press the emergency stop while the handwheel is moving the carriage.
   Check that the carriage stops, the red screen appears and both valves close. Release it and check that
   the main screen returns and the carriage stays still.
6. Check that the blade relay stays off while the board starts. The relay is active low, so its input
   needs an external pull-up to hold it off until the firmware takes over.
7. Home the carriage, then run an automatic feed without a blade or stock.

## Using the controller

### Main screen

![Main screen](docs/images/main-idle.png)

The buttons on the left, from top to bottom:

| Button | Touch | What it does |
| --- | --- | --- |
| Blade | Yes | Turns the blade on or off |
| Feed | Yes | Starts or stops a cut with automatic feed |
| Home | Yes | Starts or stops homing |
| Coolant | No | Shows the state of the coolant switch |
| Air | No | Shows the state of the air switch |
| Light | No | Shows the state of the light switch |
| Settings | Yes | Opens the settings |

Blade, Feed and Home also have hardware buttons. The panel on the right shows the feed rate in inches
per minute (IPM). Touch **Alerts** to open the alerts list. It turns red when there is a new alert.
Touch the gears above **Auto** to open the [feed setup](#feed-setup).

The bar at the bottom shows what is running: blade, feed, coolant and air, in that order.

### Moving the carriage by hand

![Manual feed](docs/images/manual-feed.png)

Turn the handwheel when the machine is idle. Each click moves the carriage 0.125 mm, and faster
clicks raise the speed. The round plot shows the speed over about the last 18 seconds. The distance from
the center is the speed, and the outer edge is 6 IPM. Turning the wheel the other way stops the
current move first.

### Homing

![Homing](docs/images/homing.png)

Touch **Home** or press its button. The carriage speeds up and runs to the home limit. Turn the
handwheel to change the speed, or press Home again to stop. Homing is refused while the blade is
running.

### Running the blade

![Blade running](docs/images/blade-running.png)

Touch **Blade** or press its button to start or stop the blade. It does not start while homing, at
the feed limit, or while the alerts or settings are open. In this picture, coolant and air are set to
Auto, so they started with the blade.

### Feed setup

![Feed setup](docs/images/feed-setup.png)

This works out a feed to start a cut with. Touch **Material** or **Blade** to pick from a list, and
**Height** to set the height of the stock along the blade with the handwheel, in steps of 1/16 inch. For
round stock, use the diameter. Set **Blade Speed** in the [settings](#settings) once before the first use.

- **Use** starts the next cuts with this feed, and the bar at the bottom of the main screen shows it.
- **Reset** goes back to the default of 1.18 IPM.
- **Return** leaves without a change.

The feed stays the same for every cut until you change it here. After a restart, it is the default
again, but the feed setup still shows your last choices. The handwheel changes the feed during a cut as
before, also above the calculated one.

The feed is the slowest of these, and the line below it says which one it was:

| Limit | Calculation |
| --- | --- |
| Chip load | chip load x average TPI x blade speed x 12 |
| Widest tooth gap | The tooth behind the widest gap of a mixed pitch blade cuts at most 1.5 times the chip load (Widest Gap Percent) |
| Space in the gullets | The chip of a tooth, over the whole height, fills at most 3% (Gullet Fill Percent) of the square of the smallest pitch before it curls |
| Feed force | Aluminum Feed / height in inches / feed force of the material. For 1 inch of aluminum it is Aluminum Feed, 1.60 IPM by default |
| Top speed of the saw | 2.95 IPM |

It also warns about a blade that is fast for the material, fewer than 3 teeth in the cut, thin
chips, and feeds below 0.6 IPM, where the stall warning does not work. All limits except the top speed
are in the [settings](#settings).

**These are starting points, so watch the first cut.** The chip loads of the metals are worked out from
the cutting rates in the charts of [Sawblade.com](https://sawblade.com/tech-tips/band-saw-blade-speed-and-feed-chart)
and [Starrett](https://www.starrett.com/docs/default-source/user-guides/band-saw-blades/starrett-band-saw-blade-reference-guide_bulletin-1037.pdf),
with the Starrett rates scaled down from production saws. The chip load of plastic, the feed force
of the materials, the gullet limit and the limits for the warnings are estimates. **Aluminum Feed X100**
in the settings is what the saw itself can take: the fastest feed that cuts aluminum of 1 inch without
the slide binding or the blade drifting. The calculation is in `src/feed/feed_model.cpp`.

### Cutting with automatic feed

1. Set coolant and air to On or Auto if you want them.
2. Touch **Feed** or press its button. The blade starts first, then the carriage feeds toward it.
3. Turn the handwheel to change the feed rate. Each click changes it by about 0.02 IPM.
4. At the feed limit, the feed and blade stop, and a message says that the cut is complete. The chart
   stays on the screen. Press Feed again to return to manual mode.

To stop a cut early, press **Feed** again. The Blade button is ignored during a cut.

![Cutting](docs/images/cutting-stall-risk.png)

- The top chart is the feed rate.
- The bottom chart is the motor load from the TMC2209's StallGuard reading. Orange is the smoothed
  reading, gray is the raw reading and blue is how fast it changes. **A lower reading means more
  load.** Readings also change with the feed rate. Each line is scaled to its own highest value.
- **Stall Margin** is the smoothed reading. The label next to it is SAFE until the raw reading falls to
  the stall limit, then STALL RISK. It goes back to SAFE once the smoothed reading has stayed high
  enough for two seconds. The firmware does not slow or stop the feed, so reduce it yourself. Below
  about 0.6 IPM the readings are too small to detect a stall, so the stall margin is not shown. It
  starts again at SAFE when the feed is faster.

The stall limit follows the feed rate. It is a share of the reading without stock at that rate, 70% by
default, see **Stall Limit Percent** in the [settings](#settings). Higher means an earlier warning.
The readings without stock are in `get_unloaded_reading` in `src/motion/motion.cpp`. Record them again
after changes to the feed motor or the mechanics.

### Air, coolant and lights

| Switch | Off | On | Auto |
| --- | --- | --- | --- |
| Air | Valve closed | Valve open | Open while the blade runs |
| Coolant | Valve closed | Valve open | Open while the blade runs |

The light switches power the work lights directly. The firmware only reads them. It can turn on the
light strip with either light, as chosen in the settings.

### Alerts

![Message](docs/images/toast.png)

Messages slide in at the bottom for about three seconds. Refused actions are also added to the alerts
list.

![Alerts](docs/images/alerts.png)

Turn the handwheel to select an alert and read its full text. The arrows change the page. The list
keeps the last 23 alerts and is lost at power-off. **Clear Alerts** asks first:

![Confirmation](docs/images/dialog.png)

### Emergency stop

![Emergency stop](docs/images/emergency-stop.png)

Pressing the emergency stop turns off the feed motor and the blade relay, closes the air and coolant
valves and ignores the other buttons. This happens within about 0.02 seconds, also while the blade or
the feed is just starting. It also ends a handwheel move and drops any handwheel clicks that
are still waiting. Releasing it returns to the main screen. The blade and feed do not restart on their
own from the firmware's side, and the carriage stays still until you turn the handwheel again.

## Settings

![Settings menu](docs/images/settings-menu.png)

Open the settings from the main screen when nothing is running. Touch a section to open it. **Save**
stores the changes, and **Return** goes back. If you leave without saving, the controller asks
whether to discard the changes. **Defaults** restores the defaults in all sections, but you still
need to save them.

| Section | Setting | Default | What it does |
| --- | --- | --- | --- |
| General | Activate Backlight With Cold Light | On | Turns on the light strip with the cold light |
| General | Activate Backlight With Warm Light | Off | Turns on the light strip with the warm light |
| Jobs | Use Task For Manual Feeding | Off | Uses a separate task to calculate the speed shown during manual feed |
| Jobs | Log Feed Load | Off | Writes the load readings to the serial log during a feed, and the motor driver's mode during a feed or homing |
| Dynamic Feeding | Stall Limit Percent | 70 | Shows STALL RISK when the load reading falls to this share of the reading without stock. From 30 to 90, in steps of 5. |
| Dynamic Feeding | Stall Clear Percent | 85 | The smoothed reading must stay above this share before STALL RISK goes away. From 40 to 95, in steps of 5. The stall limit is used if it is higher. |
| Dynamic Feeding | Stall Clear Time | 2000 | How long it must stay there, in milliseconds. From 500 to 10000, in steps of 500. |
| Dynamic Feeding | Blade Speed | 0 | Speed of the blade in feet per minute, for the feed setup. From 0 to 5000, in steps of 5. 0 means not set. It is the wheel diameter in inches x 0.262 x the wheel's revolutions per minute. |
| Dynamic Feeding | Aluminum Feed X100 | 160 | Fastest feed that cuts aluminum of 1 inch without the slide binding or the blade drifting, in 1/100 IPM. From 15 to 295, in steps of 5. The feed setup uses it for the feed force of all cuts. |
| Dynamic Feeding | Gullet Fill Percent | 3 | How much of the square of the tooth pitch the chip of one tooth can fill before it curls. From 1 to 20. Lower it if tall stock packs the gullets. |
| Materials | Chip Load Millionths | By material | What a tooth should cut, in millionths of an inch |
| Materials | Max Blade Speed | By material | The feed setup warns above this speed, in feet per minute. 0 means no limit. |
| Materials | Feed Force Percent | By material | Force to push the stock for the same cut, compared with aluminum |
| Materials | Min Chip Millionths | By material | The feed setup warns below this chip, in millionths of an inch |
| Blades | Teeth Per Inch Min and Max | By blade | Pitch of the blade. The same value twice for an even pitch, 10 and 14 for a 10/14 blade. |
| Blades | Widest Gap Percent | 150 | How large the chip behind the widest gap of a mixed pitch blade may be, compared with the chip load |
| Blades | Min Teeth In Cut | 3 | The feed setup warns below this |
| Timeouts | Task Shutdown Timeout | 2000 | How long to wait for a task to stop, in milliseconds. From 1500 to 10000, in steps of 100. |

| General | Jobs |
| --- | --- |
| ![General](docs/images/settings-general.png) | ![Jobs](docs/images/settings-jobs.png) |

| Timeouts | Dynamic Feeding |
| --- | --- |
| ![Timeouts](docs/images/settings-timeouts.png) | ![Dynamic Feeding](docs/images/settings-dynamic-feeding.png) |

| Materials | Blades |
| --- | --- |
| ![Materials](docs/images/settings-materials.png) | ![Blades](docs/images/settings-blades.png) |

**Materials** and **Blades** are libraries. Pick an entry at the top, then change its values. There are
11 materials and 3 custom ones, and 8 blades. A blade is named after its number and its teeth.

**Restart Controller** in the General section restarts the ESP32 after a confirmation, without
unplugging anything. Use it to see the startup lines in the serial log, which stays connected.

Touch a check box to change it. For a number, touch it and turn the handwheel. Each click changes it by
one step, and it stops at its limits. If a stored value is not valid when the controller starts,
the default is used and the serial log shows an error until you save the settings.

## Messages and troubleshooting

| What you see | Cause |
| --- | --- |
| Cannot start homing operation while blade is running | Stop the blade first |
| Cannot stop blade during cutting or feeding | Press Feed to end the cut |
| Cannot engage feeding when already at feed limit | Move the carriage back or home it |
| Blade stopped due to safety criteria | The feed limit was reached, or another stop condition applied |
| Unable to start the blade. Cannot proceed feeding. | The feed limit is closed, or another stop condition applies |
| Cannot view settings (or alerts) while ... | Finish or stop the current operation first |
| Red screen at all times | The emergency stop input P15 is low. Check the contact and the pull-up. |
| Buttons do nothing | Check the expander's address (`0x20`), SDA, SCL and interrupt wiring |
| The feed rate is shown but the motor does not move | Check the driver's enable, step and power wiring. |
| The motor moves much too slowly, and the log says "TMC2209 does not accept its configuration" | The driver does not answer. Check its power and the UART wiring. |
| The log says "TMC2209 has lost its configuration" | The driver was without power while the ESP32 kept running, for example from USB. The firmware sets it up again before the next movement. |
| The board does not start or flash | Check what is connected to GPIO 0, 2, 5, 12 and 15 |

The serial log runs at 115200 baud and records each action. It also prints free memory and task stack
use about once a minute.

To record the motor load, turn on **Log Feed Load** in the Jobs settings and save. The next feed then
writes about 20 `SG` lines a second, with the step rate in Hz, the raw and smoothed reading, whether
the blade is running, the stall limit and whether STALL RISK is shown. The first `SG` line names the columns. `MODE` lines show which mode the motor
driver is using, during a feed and once in each homing run.

## Changing the firmware

| Path | Contents |
| --- | --- |
| `main.cpp` | Startup and main loop |
| `src/controller` | Connects the inputs, motion and display |
| `src/motion` | Blade, feed motor, solenoids, limits and emergency stop |
| `src/inputs` | Expander inputs and handwheel |
| `src/display` | Screens, touch handling and images |
| `src/config` | Stored settings |
| `src/logging` | Serial log |
| `assets` | Source images for the screens |
| `docs/images` | Screenshots for this README |
| `test` | Tests that run on a PC, see [Tests](#tests) |

To add a setting, add it to the field list in `src/config/config.h` with its default, minimum, maximum
and step, and shrink the `reserved` array of that structure by the same number of bytes. A check box
uses 0, 1 and 1 for the last three. The settings screen builds its controls from that list. The
build fails if the structure changes size, because the stored settings would no longer load.

### Tests

The firmware can be tested on a PC, without an ESP32 or a saw. You need CMake, Ninja, Python 3 and GCC:

```
cd test
cmake --workflow --preset test
```

GitHub runs the tests on Linux and Windows for every pull request. [`test/README.md`](test/README.md)
explains how to install the tools and how the tests work. It also has the checklist for what can only
be tested on the saw.

### Versions and releases

A version looks like `0.3.12.12+a1b2c3d`. The main screen and the serial log show it. The screen leaves
out the commit if it does not fit.

- `0.3.12` is the major, minor and patch version from `version.h`. Only a release changes it.
- The second `12` is the build number: the number of git commits since that version was set. The commit
  that sets the version is build 0. The same commit always gives the same number. Two branches can
  share a number, so check the commit as well.
- `a1b2c3d` is the git commit. A `*` after it means that the build had uncommitted changes.

`build_number.py` writes the build number and commit to `version_build.h`, which git ignores.

`release.py` sets the version. It raises the part you name, sets the parts after it to 0 and commits
`version.h` with a message such as `chore(release): 0.4.0`. It never pushes.

To release through a pull request:

1. Run `python3 release.py minor` on a branch, or `patch` or `major`. It does not create a tag there,
   because merging can create a different commit.
2. Merge the pull request, update `master` and run `python3 release.py tag`. It tags the commit that
   brought the new version into `master`, such as `v0.4.0`.
3. Push the tag with the command that it prints.

To release straight from `master`, run the first command there. It also creates the tag. Then push the
commit and the tag with the command that it prints.

To build a release, check out its tag first, such as `git checkout v0.4.0`.

## Known issues

These come from reviewing the code in December 2026 and from the [tests](#tests), which run it in a
simulation. They have not been confirmed on the machine.

**Affects automatic stops**

- **A stall does not stop the feed.** It only changes the label on the screen.

## License

The source files are marked MIT in their headers. The image files in `src/display` also carry a
third-party notice from a display library. The repository has no license file yet.
