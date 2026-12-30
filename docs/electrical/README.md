# Electrical build

This guide covers the control box, the two circuit boards and the wiring to the saw. It belongs to the
[main guide](../../README.md), next to the [mechanical build](../mechanical/README.md) and the
[assembly](../assembly/README.md).

> **Danger, mains voltage:** the control box switches the blade motor directly, so mains voltage runs
> through the master switch, the power supply, the relay board and the emergency stop. Unplug the saw before
> you open the box. The wires up to the master switch stay live when it is off. If you are not qualified to
> do mains wiring, have someone who is do it or check it.

## Contents

- [Where this comes from](#where-this-comes-from)
- [Overview](#overview)
- [Machine wiring](#machine-wiring)
- [Control board](#control-board)
- [Connectors](#connectors)
- [Parts](#parts)
- [Building the boards](#building-the-boards)
- [The control box](#the-control-box)
- [Lessons from the build](#lessons-from-the-build)
- [First power-up](#first-power-up)
- [Open points](#open-points)
- [Files](#files)

## Where this comes from

The schematics were redrawn from the hand sketches in this folder, the board layouts and the hardware
notes. Where a sketch and the firmware disagree on a pin, the drawing follows the firmware, because that is
what runs on the saw:

| Signal | Sketch | Firmware and new drawing |
| --- | --- | --- |
| Emergency stop on the PCF8575 | P9 | P15 |
| PCF8575 SDA and SCL | SDA on GPIO 27 | SDA on GPIO 26, SCL on GPIO 27 |

Anything that the sources do not settle is marked **(open)** and listed under [Open points](#open-points).

## Overview

A 24 V and 5 V supply feeds two hand-wired boards:

- The **main board** carries the ESP32, the TMC2209 stepper driver, the valve drivers and the light strip
  driver.
- **Board two** carries the PCF8575 input expander with its pull-ups, and the relay board that switches the
  blade motor.

| Rail | Source | Feeds |
| --- | --- | --- |
| +24 V | Power supply | Feed motor, air and coolant valves, light strip, 5 V regulator of the work light |
| +5 V | Power supply | ESP32, relay board, PCF8575 breakout, display |
| +3.3 V, main board | ESP32 board | TMC2209 logic, handwheel encoder, pull-ups of the encoder and the limit switches |
| +3.3 V, board two | Regulator on the PCF8575 breakout | Pull-ups of the operator inputs and INT, J8 |
| +5 V, work light | Separate regulator on the 24 V rail | Work light only |

## Machine wiring

![Machine wiring diagram](wiring-diagram.svg)

- **Fuse F1:** a recommended addition, drawn dashed because the original saw does not have it yet. See
  [Mains fuse](#mains-fuse).
- **Earth:** the metal control box, the saw frame and the blade motor connector are all connected to the earth
  of the mains lead. The drawing shows what is connected, not the route of the wires.
- **Master switch:** four poles. Two feed the power supply, and two feed the relay contacts.
- **Blade motor:** the relay board switches both mains conductors. The two relays are driven together.
- **Emergency stop:** two separate contacts. The normally closed one is in series with the blade motor, so
  it cuts the motor without the firmware. The normally open one pulls P15 low, which tells the firmware to
  stop the feed and release the relay.
- **Snubber:** 100 Ω in series with a 0.1 µF X2 capacitor between the two switched wires, on the motor side of
  the relay. It is fitted on the saw, see [Display corruption](#display-corruption-when-the-blade-switches).
- **Work light:** a double-pole switch. One pole powers the cold or warm light. The other tells the
  controller which one is on.
- **Limit switches:** each switch connects its input to ground when the carriage reaches it.

> **Check the P15 wire.** A normally open contact cannot report a broken wire. If the P15 wire is off,
> pressing the emergency stop still cuts the blade motor, but the feed keeps running and the blade starts
> again when you release the button. Test it after every change to the wiring: the screen must turn red.

### Mains fuse

Fit one **5 A, 250 V time-delay (slow-blow) fuse** in a touch-safe panel holder.

- **Where:** in L only, between the mains lead and the master switch, before the wires branch. It then protects
  both the power supply and the blade motor circuit. Never fuse N or earth.
- **Why 5 A:** Ryobi rates the 9" bandsaw at 2.5 A and 120 V (BS904G). The rest is for the power supply, an
  estimated 1.7 A at its full output, and for the starting current of the motor. Check the nameplate of your
  saw first. A motor for 230 V needs a smaller fuse.
- **Limits:** the wires, the master switch, the relay contacts, the emergency stop and the motor connector must
  all be rated for at least the fuse's current.
- **If it blows when the blade starts:** check that it is a time-delay type and that the blade turns freely.
  Do not simply fit a larger one.

The fuse protects the wiring against a short circuit. It does not protect the motor from a slow overload, and
it does not replace the earth connection. Unplug the saw before you fit it or change it.

## Control board

![Control board schematic](control-board-schematic.svg)

The [pin tables](../../README.md#pin-wiring) in the main guide list every ESP32 and PCF8575 pin.

| Block | How it works |
| --- | --- |
| Inputs | Each switch pulls its PCF8575 pin to ground against a 10K pull-up. The PCF8575 signals a change on its INT pin, which has its own 10K pull-up. |
| Stepper driver | Step, direction and enable are separate lines. The UART uses one wire: RX connects straight to the driver, and TX joins it through 1K. |
| Motor supply | A Schottky diode separates the driver from the 24 V rail, and a 27 V Zener limits the voltage when the leadscrew is turned by hand. See [Back-feeding](#back-feeding-when-you-turn-the-leadscrew). |
| Valves | A BC337 switches each valve to ground, with a diode across the coil. |
| Light strip | An NPN transistor pulls down the gate of an IRFL9014 P-channel MOSFET, which switches 24 V. With 33K and 47K, the gate sees about 14 V, inside its 20 V limit. |
| Limit switches | 10K pull-up and 100 nF to ground, a filter of about 1 ms. |
| Encoder | 10K pull-ups on A and B, because GPIO 36 and 39 have none inside. The encoder works from 3.3 V or 5 V, and this build uses 3.3 V. With 5 V, its outputs must not drive the inputs above 3.3 V. |
| PCF8575 supply | The breakout gets +5 V, and its own regulator makes the 3.3 V for the pull-ups on board two. |

With 3K, a BC337 gets a base current of about 0.9 mA. SMC lists 2 W for the standard VQD1151, which is
about 83 mA at 24 V, so the transistor needs a gain of about 95. The BC337 guarantees only 100. It works, but
with little margin, and a transistor at the low end may get warm. For a new build, 1K in place of 3K gives about
2.6 mA and enough margin.

### Display supply

The display runs from 5 V, so that its backlight does not load the 3.3 V rail. Its board has a 3.3 V
regulator. The display board needs a small change, so that the logic runs on 3.3 V:

1. Cut the trace that carries 5 V to the display itself.
2. Run a jumper from the output of the 3.3 V regulator to the display side of the cut.
3. Before you connect the ESP32, power the board and check that the logic supply measures 3.3 V.

## Connectors

| Connector | Pins, in schematic order | Goes to |
| --- | --- | --- |
| J1 | SDI/T_DIN, T_IRQ, DC, SDO/T_DO, CLK/T_CLK, CS, T_CS, GND, +5 V | Display |
| J2 | A−, A+, B+, B− | Feed motor |
| J3 | +5 V, GND, +24 V | Power supply |
| J4 | V+, A, B, GND | Handwheel encoder |
| J5 | +24 V, switched ground | Air valve |
| J6 | +24 V, switched ground | Coolant valve, switches the air for the coolant mix |
| J7 | C1, NO1, C2, NO2 | Blade motor circuit, **mains** |
| J8 | +3.3 V, P15, GND | Emergency stop |
| J10 | P3 to P8 | Warm light, Air On, Air Auto, Coolant On, Coolant Auto, Home |
| J11 | P0, P1, P2 | Engage feed, Blade start/stop, Cold light |
| J12 | Home, Feed | Limit switches |

There is no J9 in the sketches. The connector for the light strip has no number.

## Parts

### Boards

| Qty | Part | Notes |
| --- | --- | --- |
| 1 | ESP32 board, 38 pins | Without PSRAM on GPIO 16 and 17, see the [main guide](../../README.md#esp32) |
| 1 | TMC2209 module V1.3 | UART version |
| 1 | PCF8575 breakout board | Address `0x20`, with its own 3.3 V regulator |
| 1 | Relay board, 5 V, two relays | Active low, contacts rated for the blade motor |
| 2 | BC337 | Valve drivers |
| 2 | 1N4148 | Across the valve coils. The original sketches say 1N4140. |
| 1 | NPN signal transistor | Light strip |
| 1 | IRFL9014 | Light strip |
| 1 | Schottky diode | Motor supply. Any generic type, rated for at least 40 V and 3 A. |
| 1 | 27 V Zener diode | Motor supply |
| 1 | 1000 µF, 35 V | 24 V rail. The original sketch says 25 V, which leaves too little margin. A 35 V part can be larger, so check that it fits. |
| 2 | 1 µF | TMC2209 motor and logic supply |
| 2 | 100 nF | Limit switches |
| 15 | 10K | 10 inputs in use, INT, 2 encoder, 2 limit switches. The layout of board two has 16 input pull-ups, one for every expander pin. |
| 2 | 3K | Valve drivers. 1K gives more margin. |
| 1 each | 1K, 4.7K, 33K, 47K | UART, light strip |
| 1 | 5 V regulator, 24 V input | Work light |
| 1 | 0.1 µF, class X2, rated for mains | Snubber |
| 1 | 100 Ω, pulse-proof, rated for mains | Snubber |
| 2 | Perforated boards, double-sided, plated through | 70 × 90 mm, see [Building the boards](#building-the-boards) |

### Control box

These come from the notes and from the names in the Fusion model. Numbers in brackets are McMaster-Carr
part numbers.

| Qty | Part | Notes |
| --- | --- | --- |
| 1 | Bud CN-5712 enclosure | Diecast aluminum, 222 × 146 × 107 mm |
| 1 | 4.0" TFT, ST7796 with XPT2046 touch | 480 × 320 |
| 1 | Master switch, cam type (6958N14) | Four poles |
| 1 | Fuse, 5 A, 250 V, time-delay | [Mains fuse](#mains-fuse). Not on the original saw yet. |
| 1 | Panel fuse holder, touch-safe | Rated for mains voltage and at least 5 A, to fit the fuse |
| 1 | Emergency stop, AV16-ER2 | One contact normally closed, one normally open |
| 3 | Miniature toggle, spring return | Start, Engage, Home. The model uses 7347K22 and 7347K24 for the six toggles. |
| 3 | Miniature toggle, on-off-on, double pole | Light, Air, Coolant |
| 1 | Handwheel encoder | 100 clicks per turn **(guess)**, with A and B outputs |
| 1 | Turn-lock connector (7162K8) | Blade motor |
| 1 | Power supply module, 24 V 4 A and 5 V 1 A | [D-FLIFE](https://www.amazon.com/dp/B0C1FM6HBM), 120 W, 90 to 256 V input, sold in pairs |
| 2 | Solenoid valves, SMC VQD1151, 24 V | On a two-valve manifold, with a printed DIN rail mount. They are for clean, dry air only. Both switch air, and the coolant is added by a mixing valve after them. |
| 1 | DIN rail (8961K86) | Carries the boards, supply and valves |

## Building the boards

Both boards are 70 × 90 mm, double-sided, with plated holes: 26 columns (A to Z) by 31 rows. The drawings use
the same letters and numbers on both sides. The bottom is drawn as you see it when you turn the board over, so
column A is on the right.

**Main board**

| Top | Bottom |
| --- | --- |
| <a href="layout-main-top.svg"><img src="layout-main-top.svg" width="440" alt="Main board, top side"></a> | <a href="layout-main-bottom.svg"><img src="layout-main-bottom.svg" width="440" alt="Main board, bottom side"></a> |

**Board two**

| Top | Bottom |
| --- | --- |
| <a href="layout-board-two-top.svg"><img src="layout-board-two-top.svg" width="440" alt="Board two, top side"></a> | <a href="layout-board-two-bottom.svg"><img src="layout-board-two-bottom.svg" width="440" alt="Board two, bottom side"></a> |

They were redrawn from the original hand layouts of the [main board](bandsaw.control.board.jpg) and
[board two](bandsaw%2Cauxiliary%2Cboard.jpg). The main board includes these changes, marked in purple:

1. **GPIO 16 and 17 are swapped.** GPIO 16 goes straight to the RX pin of the TMC2209, and GPIO 17 goes to the
   same pin through the 1K resistor.
2. **GPIO 32 and 35 are swapped.** The light strip needs an output, and GPIO 35 is input only.
3. **VM and GND of the TMC2209 are swapped.** The hand layout has them the other way round. On the usual
   module, VM is the corner pin opposite EN. Compare this with the print on your module before you power it,
   because reversed supply destroys it.
4. **Schottky diode:** under the TMC2209, where it interrupts the 24 V trace. The Zener diode and the 1 µF
   capacitor are close to it. The capacitor is on the bottom, because the socket of the module is in the way.
5. **100 nF capacitors:** on the bottom, at the pins of the motor and limit switch connector, from each
   limit signal to ground.
6. **5 V regulator for the work light:** beside the 1000 µF capacitor. It is only three holes wide, with the
   pins 5 V, GND and 24 V. The capacitor is smaller than in the hand layout and turned by 90 degrees, which
   makes the room. Both reach to about the edge of the board.

The drawing shows roughly where these parts are on the finished board. The exact holes, the place of the work light connector and the routes of the swapped pins are approximate.

Some things to watch:

- The holes are plated. Where a trace on top crosses one on the bottom in the same hole, they are connected.
  That is what the insulated wires are for.
- On board two, the edge contacts carry 3.3 V on top and GND on the bottom. Check with a meter that the two
  sides are not connected before you use them.
- Match the inputs with the names printed on your PCF8575 breakout. The layout only fixes P15, the emergency
  stop.
- Keep the mains side of the relay board clear of everything else on board two.

## The control box

| Front | Back |
| --- | --- |
| <img src="../images/control-box.jpg" width="440" alt="Control box front"> | <img src="../images/connectors.jpg" width="280" alt="Control box back with connectors"> |

The box holds everything except the motors, the limit switches and the lights. The two boards and the power
supply sit on printed mounts that clip to a DIN rail.

| Assembly | Board mount | Power supply mount | Valve mount |
| --- | --- | --- | --- |
| <img src="../images/cad-control-box.png" width="240" alt="Control box model"> | <img src="../images/cad-mcu-mount.png" width="180" alt="Board mount model"> | <img src="../images/cad-power-supply-mount.png" width="180" alt="Power supply mount model"> | <img src="../images/cad-solenoid-mount.png" width="180" alt="Solenoid mount model"> |

The faceplate and the lid are cut on a CNC router. All programs are in millimeters. Fusion wrote each one
as a short main file and a second file with the tool number, such as `_1_T2`. The motion is in the second
file.

| Program | Tool | Deepest cut |
| --- | --- | --- |
| Faceplate - Labels Rough | 0.4 mm end mill | 0.15 mm |
| Faceplate - Labels Fine | 0.4 mm end mill | 0.15 mm |
| Faceplate - Cutout | 1/16" end mill | 1.3 mm |
| Lid Cutout | 1/16" end mill | 2.0 mm |
| Lid Cutout - Tune | 1/16" end mill | 2.6 mm |

The labels are engraved, so the faceplate is a two-color sheet, white on red **(guess)**.

## Lessons from the build

### Noise on the limit switch lines

The limit switch wires run next to the motor wires and pick up pulses of about 8 µs, about every 56 µs. The
firmware saw them as a closed switch. The 100 nF capacitors make a low-pass of about 1 ms with the 10K
pull-ups. That is not enough on its own, so the firmware also reads a limit switch twice before it believes
it.

### Back-feeding when you turn the leadscrew

A stepper motor that is turned by hand is a generator. With the power off, it put 3 to 5 V on the 24 V rail,
enough to wake the 5 V supply and make the display flicker. The Schottky diode keeps that energy out of the
24 V rail. The driver side can then reach 18 V when you crank hard, and the 27 V Zener limits it.

It would be better to put the diode before the 1000 µF capacitor, but the board layout does not allow it.

### Display corruption when the blade switches

Switching the blade motor causes a pulse that corrupts whatever is being drawn at that moment. Copper foil
over the display and its cable, connected to earth, helped a little. So did a snubber of 0.1 µF and 100 Ω
between the two switched wires.

What works is timing: the firmware leaves the display alone before and after it switches the relay. Keep
that pause if you change the firmware.

## First power-up

1. With the saw unplugged, check that L, N and the metal box have no connection to the low-voltage ground
   or to each other. Then check that the earth pin of
   the plug has a connection to the box, the saw frame and the earth contact of the motor connector.
2. Leave the ESP32, the TMC2209 and the display out. Switch on and measure 24 V and 5 V at J3.
3. Switch off, unplug, and fit the modules. Leave the blade motor connector off.
4. Continue with [First start](../../README.md#first-start) in the main guide. It checks the emergency stop,
   the limit switches and the direction of the feed.
5. Connect the blade motor last. Check that the emergency stop cuts it and that the screen turns red.

## Open points

- **Mains fuse:** not fitted yet.

## Files

| Path | Contents |
| --- | --- |
| [`wiring-diagram.svg`](wiring-diagram.svg), [`control-board-schematic.svg`](control-board-schematic.svg) | The drawings above |
| `layout-*.svg` | [Board layouts](#building-the-boards), top and bottom |
| [`bandsaw.wiring.jpg`](bandsaw.wiring.jpg), [`bandsaw.controlboard.schematics.jpg`](bandsaw.controlboard.schematics.jpg) | Original sketches |
| [`concept.1.jpg`](concept.1.jpg), [`concept.2.jpg`](concept.2.jpg) | Control list and panel sketch |
| `hardware.notes.1.jpg` to `hardware.notes.4.jpg` | Notes: [board changes](hardware.notes.1.jpg), [limit switch noise](hardware.notes.2.jpg), [back-feeding](hardware.notes.3.jpg), [display corruption](hardware.notes.4.jpg) |
| [`design`](design) | Fusion model of the control box |
| [`manufacturing`](manufacturing) | CNC programs for the faceplate and lid |
