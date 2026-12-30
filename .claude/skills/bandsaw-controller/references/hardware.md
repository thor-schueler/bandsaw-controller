# Hardware

The guides are `docs/electrical`, `docs/mechanical` and `docs/assembly`. If they are not on `master` yet, look on the
branch `docs`. The pin tables are in `README.md`. **Where a sketch and the firmware disagree on a pin, the firmware is
right**, because that is what runs on the saw: the emergency stop is P15, SDA is GPIO 26 and SCL is GPIO 27.

## What is on the saw

As stated by the builder in December 2026. This wins over older sketches, models and guide text.

| Part | Fitted |
| --- | --- |
| Saw | Ryobi benchtop bandsaw, probably a BS904, with a 1:4 speed reduction kit, because it is made for wood and runs too fast for metal |
| Feed motor | Standard NEMA 17, 2 A, no gearbox. An earlier geared motor was too slow. |
| Leadscrew | 8 mm, 4 mm lead (TR8x4). The 6 mm in the sketches was the first plan. |
| Belt | 20T to 80T. The length is not known, and the motor mount adjusts it. |
| Carriage travel | 4 inches |
| Machined parts | 6061 aluminum, all milled on an Anolex 3030 Evo Pro |
| Valves | Two SMC VQD1151 on a 2-port manifold, 24 V, switched by BC337 transistors |
| Diodes across the valves | 1N4148 |
| Bulk capacitor, 24 V rail | 1000 µF. Recommend 35 V, not the 25 V of the sketch. |
| Motor supply | Schottky diode (any generic type) and 27 V Zener, both fitted |
| Limit switches | 10K pull-up and 100 nF each, fitted |
| Handwheel encoder | Runs on 3.3 V |
| Boards | 40 × 60 mm double-sided perforated boards with plated holes |
| Display | See below |

**Display power:** the backlight runs from 5 V to spare the 3.3 V rail. The display board has its own
3.3 V regulator. Its 5 V trace to the display was cut and joined to 3.3 V after that regulator, so that the logic runs
on 3.3 V. Check a replacement display for the same change before you connect it.

**Not fitted or not known:** a mains fuse is recommended but was not on the saw. Its 5 A rating assumes a 2.5 A motor
at 120 V. The exact ESP32 module is not recorded. It must not use GPIO 16 and 17 for PSRAM.

## How it fails

- **Motor and blade noise:** pulses of about 8 µs on the limit switch wires. The filter alone is not enough, so the
  firmware reads twice.
- **Blade switching** corrupts the display while it is being drawn. Foil and a snubber helped little. Timing does.
- **Turning the leadscrew by hand** makes the motor a generator. Without the Schottky diode it wakes the 5 V supply.
- **Emergency stop wiring:** the normally closed contact cuts the blade motor, and the normally open one pulls P15 low.
  If the P15 wire breaks, the blade stops, but the feed goes on and the blade restarts on release. The firmware
  cannot see that. After any wiring change, check that the screen turns red.
- **USB keeps the ESP32 on** when the master switch is off. "I power cycled it" may mean that only the driver restarted.
  **Restart Controller** in the General settings restarts the ESP32.

## Working on the documents

- Mains voltage runs through the control box. Keep the warnings, and say when a step needs someone qualified.
- Mark what no source settles as **(open)** or **(guess)**. Remove the mark once the builder has answered.
- Redraw a schematic when a connection changes, so that drawing, parts list and text agree.
- Most screenshots in the README are rendered by the firmware itself, not photographed.
- Strip location data from photos and look for license plates and addresses. The repository is public.
- Do not edit the `.nc` files. They come from the Fusion models.
