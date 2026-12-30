# Assembly

This guide puts the machined parts, the drive and the control box together on the saw. Make the parts from
the [mechanical build](../mechanical/README.md) and the [electrical build](../electrical/README.md) first.
The [main guide](../../README.md) covers the firmware.

> **Before you start:** unplug the saw and take the blade off. Fit the blade again only for the
> [last checks](#7-check-everything).

Fit the [speed reduction kit](../mechanical/README.md#blade-speed) to the saw first if you want to cut metal.

The order was worked out from the models, the sketches and the photos. It was not written down during the
original build, so treat it as a suggestion. Torques and tolerances are not recorded.

## Overview

| Concept | Built |
| --- | --- |
| <img src="concept.jpg" width="380" alt="Concept sketch of the complete saw"> | <img src="../images/bandsaw-cutout.png" width="380" alt="Finished saw"> |

1. [Table and rails](#1-table-and-rails)
2. [Carriages and links](#2-carriages-and-links)
3. [Fence](#3-fence)
4. [Leadscrew and motor](#4-leadscrew-and-motor)
5. [Limit switches](#5-limit-switches)
6. [Control box, air, coolant and lights](#6-control-box-air-coolant-and-lights)
7. [Check everything](#7-check-everything)

## 1. Table and rails

1. Work with the new table upside down on a soft surface.
2. Screw the two linear rails to the underside, one on each side of the blade slot. Tighten the first rail
   and leave the second one slightly loose.
3. Slide the bearing carriages on. Take care that they do not run off the ends of the rails, because they
   can lose their balls.
4. Bolt the saw's tilt bracket to the table.

## 2. Carriages and links

1. Screw the left and right lower carriages to the bearing carriages.
2. Join the two carriages with the center link. The spacer goes on the right side.
3. Push the carriages from end to end. If they bind, adjust the loose rail until they run freely, then
   tighten it.

The center link keeps both sides in step, so there must be no play in its screws.

## 3. Fence

<img src="../images/slide-on-table.jpg" width="640" alt="Fence on the table">

1. Put the rollers into their pockets in the rails.
2. Stack the bottom, middle and top rail of each half. Use the alignment pins, then screw the jaw to the
   blade side.
3. Turn the table over and mount it on the saw.
4. Lay both halves on the table and join them with the slide busbar. Its curve goes around the blade.
5. Bolt the slide links to the carriages below and to the outer ends of the fence above.
6. Square the fence to the blade slot, then tighten the slide links.

The blade passes through the gap between the two halves. Check the gap with the saw's table at every tilt
angle that you want to use.

<img src="../images/slide-and-blade.jpg" width="640" alt="Blade, insert and fence">

## 4. Leadscrew and motor

| Leadscrew, early build with the gearbox motor | Belt drive, current build |
| --- | --- |
| <img src="../images/leadscrew-assembly.jpg" width="380" alt="Leadscrew under the table"> | <img src="../images/slide-drive.jpg" width="380" alt="Belt drive under the table"> |

1. Press the ball bearings into the two leadscrew blocks. Screw each block into the slot of its mounting
   foot.
2. Screw the flange nut to the carriage block, and the carriage block to the right carriage.
3. Thread the leadscrew through the nut. Fit one bearing block at each end and screw the feet to the table
   loosely.
4. Move the carriage close to one block and tighten that block. Move it to the other end and tighten the
   other one. This lines the screw up with the nut.
5. Fit the shaft collars so that the leadscrew turns freely but does not move lengthwise.
6. Fit the large pulley at the back and the handwheel at the front.
7. Screw the motor to its bracket, the bracket to the tensioning plate, and the plate to the table. Fit the
   small pulley and the belt.
8. Move the motor along the slots until the belt is tight, then tighten it.
9. Turn the handwheel through the full travel. It should turn evenly.

## 5. Limit switches

1. Screw each switch to its endstop mount and the mounts to the underside of the table.
2. The **home** switch must close when the fence is farthest from the blade. The **feed** switch must close
   when the fence has reached the end of the cut.
3. Set both so that they close before the carriage hits anything. Leave some room, because the carriage
   needs a short distance to stop.
4. Tie the wires to the table so that they cannot touch the leadscrew or the belt. Keep them away from the
   motor wires as far as you can, because they
   [pick up noise](../electrical/README.md#noise-on-the-limit-switch-lines).
5. Lead the motor and limit switch wires to the connector housing at the table.

## 6. Control box, air, coolant and lights

<img src="../images/control-box-back.jpg" width="420" alt="Control box from the back">

1. Screw the swing arm to the saw's column and the control box to the arm.
2. Fix the coolant bottle holder to the back of the column.
3. Screw the valve block to the side of the upper housing and fit the two nozzles. Point both at the
   place where the blade enters the stock.
4. Connect the air supply to the box. Run the two air hoses from the box over the top of the saw. The
   solenoids in the box switch air only, so never run coolant through them. The coolant joins the air
   afterwards, in the mixing valve. The valve block sets the flow.
5. Mount the work light at the top.
6. Plug in the blade motor, the feed motor and the limit switches. Leave enough slack for the arm to swing,
   and tie the cables to it.

<img src="airblast%20mount%20and%20screen%20concept.jpg" width="420" alt="Sketch of the valve block and nozzles">

## 7. Check everything

1. Go through [First power-up](../electrical/README.md#first-power-up) with the blade motor disconnected.
2. Go through [First start](../../README.md#first-start). Check the feed direction, both limit switches and
   the emergency stop.
3. Turn the leadscrew ten turns by hand with the power off. The fence should move 40 mm.
4. Unplug the saw and fit the blade. Set the tension, tracking and guides as in the saw's manual.
5. Move the fence through its full travel by hand. Nothing may touch the blade.
6. Close both doors and connect the blade motor. Run the blade without stock and test the emergency stop.
7. Run one automatic feed without stock, then make a first cut in a scrap piece.

## Files

| File | Shows |
| --- | --- |
| [`bandsaw assembled.jpg`](bandsaw%20assembled.jpg), [`bandsaw assembled.1.jpg`](bandsaw%20assembled.1.jpg) | Finished saw |
| [`concept.jpg`](concept.jpg) | Concept sketch |
| [`airblast mount and screen concept.jpg`](airblast%20mount%20and%20screen%20concept.jpg) | Valve block and first screen design |
| [`control box.jpg`](control%20box.jpg), [`control box back.jpg`](control%20box%20back.jpg), [`connectors.jpg`](connectors.jpg) | Control box |
| [`slide on table.jpg`](slide%20on%20table.jpg), [`slide and blade.jpg`](slide%20and%20blade.jpg), [`slide guide.jpg`](slide%20guide.jpg), [`slide guide right.jpg`](slide%20guide%20right.jpg) | Fence and links |
| [`leadscrew-assembly.jpg`](../images/leadscrew-assembly.jpg), [`slide drive.jpg`](slide%20drive.jpg) | Drive under the table |

The guides use smaller copies of these pictures from [`../images`](../images).
