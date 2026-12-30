# Mechanical build

This guide covers the powered feed: the table, the fence that carries the stock, the carriages under the
table and the drive. It belongs to the [main guide](../../README.md), next to the
[electrical build](../electrical/README.md) and the [assembly](../assembly/README.md).

## Contents

- [Where this comes from](#where-this-comes-from)
- [How it works](#how-it-works)
- [Blade speed](#blade-speed)
- [Subassemblies](#subassemblies)
- [Machined parts](#machined-parts)
- [Bought parts](#bought-parts)
- [Machining](#machining)
- [Values the firmware depends on](#values-the-firmware-depends-on)
- [Changes from the first design](#changes-from-the-first-design)
- [Open points](#open-points)
- [Files](#files)

## Where this comes from

This was written from the concept sketches, the photos, the names and previews in the Fusion models and the
CNC programs. The Fusion models are the reference for dimensions. Sizes in this guide were read from the
CNC programs, so treat them as stock sizes, not as tolerances. Points that the sources do not settle are
marked **(open)**.

## How it works

![Model of the complete material feed](../images/cad-material-feed.png)

The saw is a Ryobi 9" benchtop bandsaw, probably a BS904, with a new, larger table and a
[slower blade](#blade-speed). A fence lies across the table and pushes the
stock into the blade. It has a left and a right half, with a gap for the blade.

```mermaid
flowchart LR
    M[Feed motor] -- belt, 20T to 80T --> S[Leadscrew]
    H[Handwheel on the leadscrew] --> S
    S --> N[Flange nut in the carriage block]
    N --> R[Right carriage]
    R -- center link under the table --> L[Left carriage]
    R -- slide link --> FR[Right fence half]
    L -- slide link --> FL[Left fence half]
    FR -- busbar bracket --- FL
```

- Two linear rails are screwed to the underside of the table, one on each side of the blade.
- A carriage rides on each rail. A link under the table joins the two, so they move as one.
- Slide links at the outer edges of the table connect each carriage to its fence half on top.
- The fence halves roll on small ball bearings, so they do not drag on the table.
- A bracket on top, the slide busbar, joins the two halves and curves around the blade.
- The carriage travels 4" (about 100 mm).
- The leadscrew drives the right carriage only. The links have to be stiff enough to keep the left side in
  step.

| From the left | From the right, with the leadscrew |
| --- | --- |
| <img src="../images/slide-guide-left.jpg" width="440" alt="Left side of the slide"> | <img src="../images/slide-guide-right.jpg" width="300" alt="Right side with leadscrew and handwheel"> |

## Blade speed

These bandsaws are made for wood, and their blade runs far too fast for metal. This saw has a conversion kit
that slows the blade to a quarter: a [4:1 speed reduction kit](https://www.ebay.com/itm/156090796124) with a
7" pulley, a timing belt and mounting bolts. The seller lists it for the Ryobi BS904G and similar 9" saws
with a 62" blade.

Fit it before you cut metal. The firmware cannot change the blade speed, it only switches the motor on and off.

## Subassemblies

| Model | Preview | Purpose |
| --- | --- | --- |
| [Bandsaw Worktable](design/Bandsaw%20Worktable.f3z) | <img src="../images/cad-worktable.png" width="200" alt="Worktable model"> | Table plate with the blade slot, the round insert, and the holes for rails, leadscrew and motor |
| [Worktable Slides](design/Worktable%20Slides.f3z) | <img src="../images/cad-slides.png" width="200" alt="Fence model"> | The two fence halves and the busbar bracket |
| [Carriages and Links](design/Carriages%20and%20Links.f3z) | <img src="../images/cad-carriages.png" width="200" alt="Carriages model"> | Lower carriages, center link, slide links and spacer |
| [Lead Screw Assembly](design/Lead%20Screw%20Assembly.f3z) | <img src="../images/cad-leadscrew.png" width="200" alt="Leadscrew model"> | Leadscrew, two bearing blocks with feet, carriage block with the nut, large pulley and hand crank |
| [Feed Motor Mount](design/Feed%20Motor%20Mount.f3z) | <img src="../images/cad-motor-mount.png" width="200" alt="Motor mount model"> | Motor bracket on a slotted plate that sets the belt tension |
| [Endstop Mount](design/Endstop%20Mount.f3z) | <img src="../images/cad-endstop-mount.png" width="200" alt="Limit switch mount model"> | Adjustable mount for a lever limit switch |
| [Valve Mount](design/Valve%20Mount.f3z) | <img src="../images/cad-valve-mount.png" width="200" alt="Valve mount model"> | Air and coolant valve block with flow adjustment and two flexible nozzles |
| [Coolant Holder](design/Coolant%20Holder.f3d) | <img src="../images/cad-coolant-holder.png" width="200" alt="Coolant holder model"> | Bracket for the coolant bottle |
| [Worktable Connector Housing](design/Worktable%20Connector%20Housing.f3d) | <img src="../images/cad-connector-housing.png" width="200" alt="Connector housing model"> | Housing for the cable connector at the table |

[Assembled Material Feed](design/Assembled%20Material%20Feed.f3z) puts the table, slides, carriages, drive
and limit switches together. Start with it.

## Machined parts

All metal parts are 6061 aluminum. The thickness is the depth of the
outline cut, without the extra depth for breaking through.

### Table

| Part | Thickness | Notes |
| --- | --- | --- |
| Worktable | 6 mm | The CNC cuts the center opening with a ledge for the insert, and the blade slot. A second set of programs drills the holes in two setups. |

### Fence

Each half is a stack: a bottom and a top rail around a middle rail, with a tall jaw on the
blade side that the stock rests against. The rollers sit in pockets in the rails. The left half is about 206 mm long and the right half
about 210 mm.

| Part | Thickness | Qty |
| --- | --- | --- |
| Slide rail, bottom | 4 mm | 1 left, 1 right |
| Slide rail, middle | 12 mm | 1 left, 1 right |
| Slide rail, top | 4 mm | 1 left, 1 right |
| Slide rail, jaw | 6 mm | 1 left, 1 right |
| Slide busbar | 10 mm | 1 |

After the stack is screwed together, the "Assembly - Skim" programs clean up its outside in one piece. This
makes the jaw flat and square to the table.

### Carriages and links

| Part | Thickness | Qty | Notes |
| --- | --- | --- | --- |
| Lower carriage left | 10 mm | 1 | Pocket for the bearing carriage |
| Lower carriage right | 10 mm | 1 | Pocket for the bearing carriage, holes for the carriage block |
| Carriage center link left | 10 mm | 1 | |
| Carriage center link right | 10 mm | 1 | Has a pocket |
| Carriage slide link left | 6 mm | 1 | Carriage to fence |
| Carriage slide link right | 6 mm | 1 | Carriage to fence |
| Carriage spacer right | 10 mm | 1 | |

### Leadscrew and motor

| Part | Thickness | Qty | Notes |
| --- | --- | --- | --- |
| Leadscrew block | 10 mm | 2 | Bearing seat |
| Leadscrew block mounting foot | 10 mm | 2 | Slot for the block, 5 mm deep |
| Carriage block | See model | 1 | Holds the flange nut. The CNC only rounds its edges. |
| Motor tensioning plate | 6 mm | 1 | Two slots for moving the motor |

The endstop mounts, the coolant holder, the connector housing and the mounts in the control box have no
CNC programs. They look 3D printed **(guess)**.

## Bought parts

The names and part numbers come from the Fusion models. Numbers in brackets are McMaster-Carr part numbers.
Quantities are from the models and photos, so check them before you order.

| Qty | Part | Used for |
| --- | --- | --- |
| 2 | Linear rail with one bearing carriage (6725K601) | Table to carriages |
| 1 | Leadscrew, 8 mm, 4 mm lead (TR8x4) | Feed. The model has 7549K71. |
| 1 | Precision flange nut (7549K16 in the model) | Carriage block. It must match the leadscrew. |
| 2 | Ball bearing (5972K222) | Leadscrew blocks |
| 1 | GT timing pulley, large (3764N119), 80 teeth | Leadscrew |
| 1 | GT timing pulley, small (3684N14), 20 teeth | Motor |
| 1 | GT timing belt | Length not recorded. Measure it around both pulleys, with the motor in the middle of its slots. |
| 1 | Stepper motor, NEMA 17, 2 A, 200 steps, no gearbox | Feed |
| 1 | Speed reduction kit, 4:1 | [Blade speed](#blade-speed) |
| 1 | ST-M8 motor bracket | Motor mount |
| 1 | Handwheel with a scale | Replaced the crank handle (6544N11) of the model |
| 12 | Small ball bearing (7804K119) | Fence rollers, six in each half |
| 2 | Lever limit switch | Home and feed limits |
| 2 | Push-to-connect fitting (5225K501, 5225K502) | Air and coolant lines |
| 2 | Flexible nozzle (1251K81 in the model) | The saw has one metal and one segmented plastic nozzle |

The sketch describes each roller as three small bearings, 5 mm across and 2 mm wide, on a 2 mm stainless
pin.

Screws in the models:

| Size | Head | Model |
| --- | --- | --- |
| M2 × 8 with nuts | Pan head | Endstop mounts |
| M2.5 × 10, M3 × 10 | Socket cap | Feed motor mount |
| M3 × 12 | Button | Leadscrew assembly |
| M3 × 45 | Socket cap | Leadscrew assembly |
| M4 × 25, M5 × 50 | Socket cap | Valve mount |
| M5 × 12, M5 × 16 | Button | Carriages and links |
| M6 × 10, M6 × 12, M6 × 16 | Button | Worktable slides |

## Machining

All parts were milled on an Anolex 3030 Evo Pro, a hobby CNC router. The programs are in
[`manufacturing`](manufacturing). All programs are in millimeters.

- **Two-part files:** a name such as `Drill Pilot_1_T1.nc` holds the motion for tool 1. The file without
  `_1_T1` is a short main program. If its header says `THIS FILE DOES NOT CONTAIN NC CODE`, it only tells
  you which tool to load. Run the second file.
- **Tool numbers change between parts.** T1 is a 2 mm drill in one part and a ball end mill in another.
  Always read the comment at the top of the file, such as `(T6 D=6.35 CR=0 - ZMIN=-10 - flat end mill)`.
- **Check the zero point and the clamps** in the Fusion setup first. The programs do not describe them.
- **Slow rapid moves are normal.** The Fusion personal license limits them.

A part usually goes in this order:

1. Face the stock.
2. Drill the pilot holes. The programs only drill pilots, so enlarge and tap the holes by hand after that.
3. Rough and finish the pockets.
4. Rough and finish the outline, one side at a time. Move the clamps between the sides.

Files named `Fix`, `Cleanup`, `0.25`, `#2` or `Tune` are repair or finishing passes from the original build.
Leave them out unless your part needs them.

| Folder | Parts |
| --- | --- |
| `Carriage Block` | Rounded edges of the carriage block |
| `Carriages and Links` | One folder for each carriage, link and spacer |
| `Leadscrew/Block`, `Leadscrew/Block Footer` | Bearing blocks and their feet |
| `Motor Tensioning Plate` | Motor plate and its mounting hole |
| `Slides` | Left rail, right rail and busbar |
| `Table Adjustments` | Holes in the table, in two setups |
| `worktable - *.nc` | Center opening, ledge and blade slot |

## Values the firmware depends on

| Value | Firmware | Setting in `src/motion/motion.h` |
| --- | --- | --- |
| Motor steps | 200 per revolution | `MOTOR_STEPS_PER_REV` |
| Belt reduction | 20T to 80T | `GEAR_RATIO` |
| Leadscrew lead | 4 mm | `LEADSCREW_LEAD_MM` |
| Motor current | 2000 mA RMS | `MOTOR_CURRENT` |

If you change the pulleys or the leadscrew, change these too. Otherwise the feed rate on the screen is
wrong. The motor current must suit your motor.

To check the lead, turn the leadscrew ten full turns and measure how far the fence moves. It should be
40 mm.

## Changes from the first design

The sketches and the Fusion models still show parts of the first design:

- **Feed motor:** the model has a 17HS13-0316S with a 50:1 planetary gearbox. It was too slow, so a standard
  2 A NEMA 17 without a gearbox replaced it.
- **Leadscrew:** the sketches say TR6. An 8 mm screw replaced it, because it is more rigid.

## Open points

- **Belt length:** not recorded. The motor mount has some adjustment.

## Files

| Path | Contents |
| --- | --- |
| [`concept.1.jpg`](concept.1.jpg) | Table and fence from above |
| [`concept.2.jpg`](concept.2.jpg) | Rails, carriages, leadscrew and motor from below |
| [`concept.3.jpg`](concept.3.jpg) | Sections through the carriage and slide link |
| [`concept.4.jpg`](concept.4.jpg) | Fence and roller details |
| [`design`](design) | Fusion models. `.f3z` files include the parts they link to. |
| [`manufacturing`](manufacturing) | CNC programs |
