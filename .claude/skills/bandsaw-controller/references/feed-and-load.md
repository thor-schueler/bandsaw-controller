# Feed speed and motor load

## Numbers

One step pulse moves the carriage 0.00125 mm (200 steps, 4 microsteps, 20T:80T belt, 4 mm lead).

- **IPM = step frequency in Hz × 0.00295.** 400 Hz is 1.18 IPM.
- Feed: starts at 48 Hz, default 400 Hz, at most 1000 Hz (2.95 IPM). One wheel click is 8 Hz.
- Homing: 3200 Hz. Handwheel: 48 to 2000 Hz.

The constants are in `src/motion/motion.h`. They are macros without outer parentheses, such as
`GEAR_RATIO 20.0f / 80.0f`, so do not divide by one or put it in a larger expression without adding parentheses.

## Driver modes

The SPREAD pin of the TMC2209 module is high, which inverts `en_spreadCycle`:

| Movement | Call | Real mode | Why |
| --- | --- | --- | --- |
| Feed | `en_spreadCycle(true)` | StealthChop | StallGuard only works there, and feed speeds are low |
| Homing, handwheel | `en_spreadCycle(false)` | SpreadCycle | Smooth and quiet at higher speeds |

The operator confirmed that this is intended. The `MODE` log line reads `stealth=1` during a feed. During the feed
`pwm_autoscale` is off. The baseline below was recorded that way, so changing it makes the baseline useless.

The driver forgets its setup when the 24 V supply goes off while USB keeps the ESP32 on. `ensure_driver_configured()`
repairs that before each movement. Keep it if you add a new way to move.

## Load readings

- `SG_RESULT` is **lower under more load**.
- Without stock it is about 0.24 × the frequency, so a fixed limit cannot work. `get_unloaded_reading()` holds the
  baseline from the saw: 104 Hz: 19, 208: 53, 400: 101, 608: 153, 816: 198, 1000: 233.
- Below 200 Hz (0.6 IPM) the readings are too small and noisy. Stall detection is off there.
- At a steady 208 Hz or more, the average of 5 samples stays within about 10 % of its mean.
- `SGTHRS` signals a stall when the reading is not above **twice** its value. Hence the `/ 200` for a percentage.
- Record the baseline again after a change to the motor, its current, the microsteps, the supply voltage or the
  mechanics.

STALL RISK appears at **Stall Limit Percent** (70) of the baseline. It clears once the average has stayed above
**Stall Clear Percent** (85) for **Stall Clear Time** (2000 ms). The 70 % is a guess until there is a log of a real cut.

## Reading a log from the saw

**Log Feed Load** in the Jobs settings writes these lines, about 20 a second:

```
SG,ms,hz,raw,smooth,period_ms,diag,blade,read_error,limit,risk
```

- Compare `smooth` with the baseline **at the same `hz`**. A falling number while `hz` falls is not load.
- Ignore the first samples and the ramp from 48 to 400 Hz. Skip lines with `read_error` 1.
- `limit` is the reading that triggers the signal, `risk` is what the screen shows.

## Automatic feed control

The goal is a smooth cut: slow the feed down when the load rises, as the operator does by hand today while watching
the chart. What is agreed:

- A model of material, blade and height gives the starting feed and a ceiling. Load readings trim below it.
- Tuning values belong in the settings on the screen, not in a header.
- It is built with the present carriage, one bearing block per rail. The baseline is recorded again after a second
  block is fitted on the far rail, away from the leadscrew.

Slowing down fast, recovering slowly and stopping feed and blade as a last resort has been proposed, not approved.

The leadscrew pulls one side only. Feeding too fast skews the fence: the far side lags and can bind. So a high load
can come from the slide and not from the blade.

## Feed setup (branch `feat/feed-setup`, not in 0.4.0)

`src/feed/feed_model.*` takes the slowest of four limits: chip load, widest gap of a mixed pitch blade, gullet space and
feed force. Know what is measured and what is not:

- **From the saw, aluminum:** 1" at 0.8 IPM cut with thin chips and could go a little faster. A 2" round bar deflected at
  1.5 IPM and finished at 0.8. The operator expects binding and blade drift at 2.4 IPM.
- **From blade charts:** chip loads of metals. Use bandsaw blade charts, not turning tables.
- **Guesses:** feed force of every material except aluminum, scaling with 1/height, gullet fill, chip load of plastic.
- **Not measured:** the blade speed. The motor has one speed, and a conversion kit slows the saw down by 1:4. If the
  saw is a BS904G with 2,460 ft/min, that gives about 615 ft/min. Treat this as an estimate until it is measured. The
  setup gives no feed until a speed is entered, so do not add a default.

The ceiling is not enforced on the handwheel yet, and nothing slows the feed on its own.
