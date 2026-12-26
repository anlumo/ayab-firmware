# Architecture

The firmware is the original AYAB firmware with additions for the ESP32-P4. They are inside `#ifdef ARDUINO_AYAB_ESP32P4`, so the version for the Arduino Uno stays the same. The only exception is a fix for all boards: [damaged lines](serial-protocol.md#7-known-issues) from the computer are not used any more.

## Overview

```text
 AYAB app ── USB ── com ─────┐
                             ├── knitter ── solenoids ── I2C ── MCP23017 ── ULN2003A ── needles
 stored pattern ─── job ─────┘      │
        │                       encoders ── encoder, belt phase, carriage sensors
        │
     display (touch) ── library, editor, SD card, previews
```

`Knitter` asks for one line after another. Either the AYAB app or `patterns/job.cpp` answers. So a stored pattern uses the same code for the needles as a job of the computer.

| Part | Files in `src/ayab` | Task |
| --- | --- | --- |
| Serial connection | `com` | AYAB API, see [Serial protocol](serial-protocol.md) |
| State machine | `fsm` | states of the machine |
| Carriage | `encoders` | position, direction, type of the carriage, belt shift |
| Knitting | `knitter` | which solenoid to switch, end of a line |
| Outputs | `solenoids`, `beeper` | port expander, buzzer |
| Hardware test | `tester` | commands of the hardware test |
| Board | `board.h`, `board_esp32p4.cpp` | pins, LEDs, encoder task |
| Stored patterns | `patterns/` | see [Patterns](patterns.md) |
| Display logic | `display/model`, `display/machine` | what to show, and commands of the touch screen |
| Screens | `display/ui*` | LVGL 9.6.1 |
| Display drivers | `display/panel`, `display/display` | MIPI DSI, touch, display task |

## Tasks

| Core | Task | Priority | Work |
| --- | --- | --- | --- |
| 1 | encoder | 20 | runs `Knitter::isr()` at each edge of encoder signal A |
| 1 | main loop | 1 | states, serial connection, solenoids, stored patterns |
| 0 | display | 1 | screens, touch, files |

The encoder handler reads analog sensors, which is not allowed in an interrupt on the ESP32. The interrupt therefore only wakes up the encoder task. This task suspends the main loop, like the interrupt on the Uno.

The display has its own core, so that drawing never delays the needles. Both sides only exchange copies, with three queues:

| Queue | Direction | Content |
| --- | --- | --- |
| samples | to the display | state of the machine, every 20 ms, only the newest one |
| commands | from the display | buttons of the hardware test, *Stop* |
| requests | from the display | pattern and settings of a new job |

**Rules for changes:**

- The display task must not call `Knitter`, `Fsm` or the job directly.
- Nothing may write to the flash memory while the machine is knitting, because this stops the program for some time. Settings are saved before a job starts.
- Every sample is a copy. Do not keep pointers to the line buffer.

## States

| From | To | When |
| --- | --- | --- |
| `wait_for_machine` | `init` | the app sends `reqInit`, or a stored pattern is started |
| `init` | `ready` | the carriage has passed a turn mark, moving inwards |
| `ready` | `knit` | the app sends `reqStart`, or automatically for a stored pattern |
| `knit` | `init` | the last line has been worked |
| `wait_for_machine`, `init`, `ready` | `test` | the app sends `reqTest`, or *Hardware test* is tapped |
| `test` | `wait_for_machine` | `quitCmd`, or *Exit* |

- The state `error` exists, but nothing switches to it.
- [`doc/finite_state_machine.md`](../doc/finite_state_machine.md) is older and differs from the code: it has no `wait_for_machine`, and other states after `knit` and `test`.
- On the Uno, opening the serial port restarts the board. The ESP32-P4 board keeps running, so `reqInit` first resets the old job, in any state.

**Who controls the machine:** while a stored pattern is active, the board answers `reqInit`, `reqStart` and `reqTest` with the error `0xEF`. The other way round, a stored pattern or the hardware test can only be started while the computer has no job.

## Position of the carriage

- The position counts needles. It is set to 28 at the left turn mark and to 227 at the right one (KH270: 139).
- The needle being selected is not the one at the center of the carriage. The K carriage of the KH910 and KH930 selects 14 needles behind the center when it moves to the right, and 12 when it moves to the left. The offsets are in `START_OFFSET`.
- A line ends when this needle is more than 12 needles outside the needles in work (KH270: 6).

**Fixed only for the ESP32-P4:** the Uno stores the position in 8 bits. If the carriage moves far beyond the needle bed, the value wraps around, and the firmware skips a row. With all 200 needles in use, this starts about 44 needles beyond the end. A color changer needs that space, so the ESP32-P4 uses 16 bits. It was tested up to 120 needles beyond both ends.

## Solenoids

- A solenoid is **on** for a needle that is **not** selected. The line buffer has the same logic: bit = 0 means selected.
- Solenoids 0 to 7 are at the pins GPB7 to GPB0 of the MCP23017, 8 to 15 at GPA0 to GPA7.
- One change writes 4 bytes with 400 kHz, which takes about 0.1 ms (calculated).
- The KH270 has 12 solenoids, on the outputs 3 to 14.

## Sensors

`readHallSensor()` returns 0 to 1023 for 0 to 5 V at the sensor, like the Uno. The ESP32-P4 measures 0.6 times the voltage, and the firmware corrects that.

| Value | Carriage |
| --- | --- |
| below 200 | L |
| 200 to 600 | none |
| above 600 | K |

The right sensor of the KH910 and KH950 is different. It has two digital signals: *knit* is low and *lace* is high when the carriage is there.

## LEDs

| LED | Meaning |
| --- | --- |
| Green | the machine is knitting |
| Yellow | on as soon as the firmware runs |
| Red | not used |

During the hardware test, green and yellow show the encoder signals A and B. The user button is not used.

## Display

- The panel is a portrait one with 480 x 1920 pixels. LVGL draws a landscape layout with 1920 x 480, in parts of 24 lines, and `uiRotate()` turns them.
- Power, brightness and touch use the I2C bus in the display cable (GPIO7 and GPIO8). It is separate from the one of the solenoids.
- If no display answers at the start, the display task ends, and everything else works normally.
- `DisplayModel` has no LVGL code. It decides which view, row and yarn to show, so it can be tested without a screen.

## Memory

| Build | RAM | Program |
| --- | --- | --- |
| `ayab-esp32p4` | 30404 bytes (9.3 %) | 1230746 bytes (18.8 %) |
| `uno` | 1554 bytes (75.9 %) | 14422 bytes (44.7 %) |

The numbers are from commit `de2ceb2`. LVGL and the patterns use additional memory at run time.

The partition table is `default_16MB.csv` of the Arduino framework: two program areas with 6.25 MB each, and 3.4 MB for patterns.

## Differences from the Arduino Uno

| | Uno | ESP32-P4 |
| --- | --- | --- |
| Position | 8 bits | 16 bits |
| Encoder handler | interrupt | task that is woken up by an interrupt |
| Port expander | 2 x MCP23008 | MCP23017 |
| Right sensor of the KH910 | detects if the lace signal is connected | both signals are always connected |
| Buzzer | piezo | magnetic, 2700 Hz |
| LEDs | on when high | on when low |
| `reqInit` during a job | error `0xEF` | ends the job and starts again |
