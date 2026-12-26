# Serial protocol

The connection between the AYAB app and the firmware, AYAB API version 6. It is the protocol of the original firmware. Parts that only apply to the ESP32-P4 board are marked with **P4**.

| | |
| --- | --- |
| Describes | firmware commit `de2ceb2`, [`com.cpp`](../src/ayab/com.cpp) and [`tester.cpp`](../src/ayab/tester.cpp) |
| Other side | [ayab-desktop](https://github.com/AllYarnsAreBeautiful/ayab-desktop), `engine/communication.py`, checked with commit `ab36260` |
| Normative | sections 1 to 5 |
| Examples | section 6, recorded from the code of both sides, not from a real device |

## 1. Transport

- Serial port with 115200 baud, 8 data bits, no parity, 1 stop bit.
- Each message is one [SLIP](https://www.rfc-editor.org/rfc/rfc1055) frame. `C0` ends a frame. Inside of a frame, `C0` is sent as `DB DC` and `DB` as `DB DD`.
- The firmware also sends `C0` at the start of a frame. Receivers must ignore empty frames.
- The first byte is the message ID. The other tables show the bytes without SLIP.

**Checksum:** `reqInit`, `reqStart` and `cnfLine` end with a CRC-8 of all bytes before it. It is the Dallas/Maxim CRC: polynomial `31` reflected (`8C`), start value 0. The answers of the firmware and the test commands have no checksum.

```python
def crc8(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0x8C if crc & 1 else crc >> 1
    return crc
```

## 2. Messages

| ID | Name | From | Bytes | Answer |
| --- | --- | --- | --- | --- |
| `03` | `reqInfo` | app | 1 | `cnfInfo` |
| `C3` | `cnfInfo` | board | 22 | |
| `05` | `reqInit` | app | 3 | `cnfInit` |
| `C5` | `cnfInit` | board | 2 | |
| `01` | `reqStart` | app | 5 | `cnfStart` |
| `C1` | `cnfStart` | board | 2 | |
| `82` | `reqLine` | board | 3 | `cnfLine` |
| `42` | `cnfLine` | app | 30, KH270: 19 | none, or `reqLine` if it is damaged |
| `84` | `indState` | board | 10 | none |
| `04` | `reqTest` | app | 1 | `cnfTest` |
| `C4` | `cnfTest` | board | 2 | |
| `25` to `2F` | test commands | app | 1 to 3 | `testRes` |
| `EE` | `testRes` | board | variable | |
| `9F` | `debug` | board | variable | only in debug builds |

Unknown messages are ignored without an answer.

### 2.1 `cnfInfo`

| Byte | Content |
| --- | --- |
| 1 | API version, 6 |
| 2, 3, 4 | firmware version: major, minor, patch |
| 5 to 20 | suffix of the version, ASCII, filled with zeros. With 16 characters there is no zero at the end. |
| 21 | undefined, ignore it |

### 2.2 `reqInit`

| Byte | Content |
| --- | --- |
| 1 | machine: 0 = KH910/950, 1 = KH900/930/940/965, 2 = KH270 |
| 2 | CRC |

The board then waits for the carriage. **P4:** a job that is still running is ended first. The Uno refuses the message with `EF` unless it is in the state `wait_for_machine`.

### 2.3 `reqStart`

| Byte | Content |
| --- | --- |
| 1 | first needle, counted from the left, starts with 0 |
| 2 | last needle, larger than the first one |
| 3 | bit 0: send `indState` for every needle, bit 1: use the buzzer |
| 4 | CRC |

Only possible in the state `ready`, after an `indState` with the error 0.

### 2.4 `reqLine`

| Byte | Content |
| --- | --- |
| 1 | line number, 0 to 255, then starting at 0 again |
| 2 | error, always 0 |

### 2.5 `cnfLine`

| Byte | Content |
| --- | --- |
| 1 | line number from `reqLine` |
| 2 | color, 0 = yarn A. Only shown on the display (**P4**), ignored on the Uno. |
| 3 | bit 0: last line |
| 4 to 28 | needles, 25 bytes (KH270: 14). Bit 0 of the first byte is the leftmost needle, 1 = selected. |
| 29 | CRC (KH270: byte 18) |

### 2.6 `indState`

| Byte | Content |
| --- | --- |
| 1 | error, 0 = ready. `FF` during the hardware test. |
| 2 | state: 0 = `wait_for_machine`, 1 = `init`, 2 = `ready`, 3 = `knit`, 4 = `test`, 5 = `error` |
| 3, 4 | left sensor, 0 to 1023, high byte first |
| 5, 6 | right sensor. **P4** with the KH910: 1023 or 0 = K carriage. |
| 7 | carriage: 0 = K, 1 = L, 2 = G, `FF` = unknown |
| 8 | position, 28 = left turn mark. Only the lower 8 bits. |
| 9 | direction: 0 = left, 1 = right, `FF` = unknown |

It is sent when the carriage has been found (with the state `init`, because the change follows directly after it), for every needle if `reqStart` asked for it, and for every needle during the hardware test.

## 3. Errors

The app must only check for 0 or not 0. The other values are for finding faults, and may change.

| Code | Meaning | Sent in |
| --- | --- | --- |
| `00` | success | all |
| `01` | message too short | `cnfInit`, `cnfStart` |
| `04` | wrong checksum | `cnfInit`, `cnfStart` |
| `11` | invalid needles | `cnfStart` |
| `20` | no machine type (`FF`) | `cnfInit` |
| `EF` | wrong state, or **P4:** a stored pattern is being knitted | `cnfInit`, `cnfStart`, `cnfTest` |
| `FF` | no error, only marks the hardware test | `indState` |

[`fsm.h`](../src/ayab/fsm.h) defines more codes that are not sent.

## 4. A knitting job

```text
app                                   board
 │ reqInfo ─────────────────────────────► │
 │ ◄───────────────────────────── cnfInfo │
 │ reqInit ─────────────────────────────► │
 │ ◄───────────────────────────── cnfInit │  carriage passes a turn mark
 │ ◄──────────────────────────── indState │
 │ reqStart ────────────────────────────► │
 │ ◄──────────────────────────── cnfStart │
 │ ◄─────────────────────────── reqLine 0 │
 │ cnfLine 0 ───────────────────────────► │  first pass
 │ ◄─────────────────────────── reqLine 1 │  carriage has left the needles
 │ cnfLine 1 ───────────────────────────► │
 │                  ...                   │
 │ cnfLine n, last line ────────────────► │  last pass
 │ ◄──────────────────────────── indState │
```

- The board asks for the next line as soon as the needle being selected is more than 12 needles outside the needles in work (KH270: 6). The answer must arrive before the carriage comes back to the needles.
- If a line is too short, or has a wrong checksum or another number, the board refuses it and repeats `reqLine`. The needles of the line before stay active until a correct line arrives.
- A line that was not requested is refused without an answer.
- The board has no time limit: if the answer is lost completely, it does not ask again. **P4:** the display shows a warning after 700 ms.
- The app marks an empty line after the pattern as the last one, because needles are knitted one pass after they were selected.
- After the last line, the board goes back to `init`. When the carriage has been found again, it sends another `indState`.

**P4, while a stored pattern is being knitted:** `reqInfo` works normally. `reqInit`, `reqStart` and `reqTest` get the error `EF`. Everything else is ignored.

## 5. Hardware test

`reqTest` works in the states `wait_for_machine`, `init` and `ready`. The answers are texts in `testRes`, often several messages for one command. A list of the commands is sent before `cnfTest`.

| ID | Command | Bytes after the ID |
| --- | --- | --- |
| `25` | help | |
| `26` | send: sends the bytes `31 32 33` | |
| `27` | beep | |
| `28` | set one solenoid | number 0 to 15, then 0 = off or 1 = on |
| `29` | set all solenoids | 16 bits, high byte first |
| `2A` | read the carriage sensors | |
| `2B` | read the encoder signals | |
| `2C` | read all signals every 500 ms | |
| `2D` | switch between even and odd solenoids every 500 ms | |
| `2E` | stop `2C` and `2D` | |
| `2F` | quit, back to `wait_for_machine` | |

The firmware does not check the state for these commands, so the app must only send them during the test.

## 6. Examples

`>` is from the app, `<` from the board, with SLIP. The frames of the board were recorded with the ESP32-P4 code in the test environment, with a simulated KH910. The frames of the app are from its own Python code, except for the ones with mistakes. The app does not send `C0` at the start.

**Version.** The last byte before `C0` is the undefined one.

```text
> 03 C0
< C0 C3 06 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 7F C0
```

**Mistakes.** Wrong checksum, message too short, start without a machine, first and last needle swapped:

```text
> 05 00 FE C0
< C0 C5 04 C0
> 05 00 C0
< C0 C5 01 C0
> 01 50 77 02 90 C0
< C0 C1 EF C0
> 01 77 50 02 D1 C0
< C0 C1 11 C0
```

**Start of a job.** KH910, the K carriage passes the left turn mark, needles 80 to 119 with buzzer:

```text
> 05 00 FF C0
< C0 C5 00 C0
< C0 84 00 01 01 FF 03 FF 00 1F 01 C0
> 01 50 77 02 90 C0
< C0 C1 00 C0
< C0 82 00 00 C0
```

**Lines.** Line 0, then the empty last line with number 2:

```text
> 42 00 00 00 00 00 00 00 00 00 00 00 00 00 0F 0F 0F 0F 0F 00 00 00 00 00 00 00 00 00 00 4E C0
< C0 82 01 00 C0
> 42 02 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 A5 C0
```

**Damaged line.** The checksum has to be `4E`. The board repeats its request, and accepts the correct line without an answer:

```text
> 42 00 00 00 00 00 00 00 00 00 00 00 00 00 0F 0F 0F 0F 0F 00 00 00 00 00 00 00 00 00 00 4F C0
< C0 82 00 00 C0
> 42 00 00 00 00 00 00 00 00 00 00 00 00 00 0F 0F 0F 0F 0F 00 00 00 00 00 00 00 00 00 00 4E C0
```

**Position reports.** KH930, three needles:

```text
< C0 84 00 03 01 FF 01 FF 00 04 01 C0
< C0 84 00 03 01 FF 01 FF 00 05 01 C0
< C0 84 00 03 01 FF 01 FF 00 06 01 C0
```

**A stored pattern is being knitted.** `reqInit`, `reqStart` and `reqTest`:

```text
> 05 00 FF C0
< C0 C5 EF C0
> 01 50 77 02 90 C0
< C0 C1 EF C0
> 04 C0
< C0 C4 EF C0
```

## 7. Known issues

These are also in the original firmware (`main`, commit `33c8dd6`):

1. **The machine type is not checked.** Only `FF` is refused. Other values above 2 read outside of the tables.
2. **Byte 21 of `cnfInfo` is not initialized.**
3. **The state `error` is never used**, so byte 2 of `indState` is never 5.

Fixed in this version, but not in the original firmware: a refused line still changed the needles, and a damaged line was not requested again.

The AYAB app limits what the repeated request can repair. This follows from its code and was not tried:

- If the last row of a pattern is damaged, the app answers the second request with the empty last line. The piece is then one row short.
- If the empty last line is damaged, the app has already finished and does not answer any more. The job on the board stays open until the next `reqInit`.
