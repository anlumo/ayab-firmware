# User guide

How to knit with the AYAB-ESP32-P4 board and its touch display. The screenshots of all screens are in the [README](../README.md#display).

> [!NOTE]
> The board and the firmware have not been tried on a knitting machine yet. This guide describes what the firmware does in the simulation.

## Knit with the AYAB app

1. Connect the USB-C port of the module to the computer.
2. Start knitting in the AYAB app, with the machine type of your machine.
3. The display shows *Move the carriage*. Start outside a turn mark and move the carriage inwards.
4. The display shows the row, the selected needles and the carriage. If the app uses several colors, it also shows the yarn as A, B and so on.
5. After the last row, *Pattern complete* asks for one more pass, which knits the needles that were selected last.

The display cannot stop a job of the computer. Use the AYAB app for that.

## Knit a stored pattern

1. Tap *Patterns* and choose one: *My patterns*, *Two colors*, *Tuck*, *Slip* or *SD card*.
2. Set up the job:

   | Setting | Meaning |
   | --- | --- |
   | Machine type | KH910/950, KH900/930/940/965 or KH270. Tap to change it. |
   | *From needle*, *To needle* | Needles in work, counted from the center: L 1 and R 1 are the middle ones. |
   | *Rows* | Length of the whole piece, 1 to 9999. The pattern repeats upwards. |
   | *Start at row* | 1 for a new piece, or the row where you want to continue. |
   | *Repeat across* / *Once in the center* | Fill all needles in work, or knit the pattern only once. |
   | *Image: purl side* / *Image: knit side* | Which side of the fabric shows the pattern as it is drawn. Use *knit side* for letters. |
   | *Single bed* / *With ribber* | Only for two colors. |

3. Set the carriage as the note on the page says: for two colors, tuck or slip.
4. Tap *Show knitted* if you want to see the result first.
5. Tap *Knit*. Start outside a turn mark and move the carriage to the other side. **This pass only selects the needles of the first row.** The next pass knits them, and selects the second row.
6. After the last row, move across once more. The display shows *Finished*.

The machine type, the needles, the repeat, the side and the ribber setting are remembered. *Rows* and *Start at row* are not: each time you choose a pattern, it starts at row 1, with whole repeats up to at least 100 rows, or with a single repeat for *Once in the center*.

### Stop and continue

*Stop* ends the job at once and switches off all solenoids. The page of the pattern opens, with *Start at row* already set. Tap *Knit* to continue.

The row is only kept on this page. Write it down before you go back to the list, start another job or switch the board off, and enter it at *Start at row* later.

With the ribber, a row needs two passes. If you stopped at the right side, continue there with the yarn that the page names.

### Two colors with the ribber

- Start at the left side with yarn A, the background.
- Change the yarn when the display says *Change to yarn A* or *Change to yarn B*. This is always at the left side.
- The board does not control the ribber or the color changer. Press the button of the color changer yourself.
- Carriage settings: KC and both part buttons on the main carriage, lili on the ribber carriage. Use an even number of needles.

## Make a pattern

- *New* starts with an empty grid. *Edit* on a ready-made pattern creates a copy when you save it.
- Draw with a finger. The first stitch decides whether you draw or erase.
- *Zoom* shows more stitches at once. The orange frame in the overview shows which part you see.
- *Size* changes the pattern at the right and at the top, with *Empty* or *Repeated* new stitches.
- *Mirror*, *Flip*, *Invert*, *Move* and *Clear* change the whole pattern. *Undo* goes back up to 50 steps.
- The bottom row is knitted first.

Images from a computer are easier with an SD card, see [Patterns](patterns.md#sd-card).

## Warnings on the page of a pattern

The pattern can be knitted anyway.

| Warning | Shown when | What helps |
| --- | --- | --- |
| *Floats up to N stitches.* | a yarn skips more than 7 stitches | add stitches in between, or use the ribber |
| *Rows with only one color.* | one yarn floats across the whole row | add stitches of the other color, or use the ribber |
| *N needles side by side tuck.* | more than 2 needles tuck side by side | add knitted stitches in between |
| *N needles side by side slip.* | more than 7 needles slip side by side | add knitted stitches in between |
| *Some needles tuck in N rows.* (or *slip*) | a needle holds its stitch for more than 4 rows | add a knitted row |
| *Some needles always tuck.* (or *slip*) | a needle never knits | change the pattern |

## Messages on the display

| Message | Meaning |
| --- | --- |
| *Ready to knit* | Nobody uses the machine. |
| *Move the carriage* | The board does not know where the carriage is. Pass a turn mark, moving inwards. |
| *Ready* | The carriage was found. The AYAB app has to start the job. |
| *Stop*, *The computer has not sent the next row* | Do not move the carriage. The answer took longer than 0.7 seconds, so check the cable and the app. |
| *Pattern complete* | One more pass is needed. |
| *The computer sent a damaged message* | Try again, or use another USB cable. |
| *The pattern does not fit on the needle bed* | Check the needles in the AYAB app. |
| *Choose the machine type in the AYAB app* | The app did not send a machine type. |
| *The machine was not ready for the computer* | For example, a stored pattern is being knitted. Stop it, then start again in the app. |

## Troubleshooting

| Problem | Try this |
| --- | --- |
| The display stays dark | Check the DSI cable and the 5V supply of the display, then restart the board. The board looks for the display only when it starts, and works without one, too. |
| The picture is upside down | Change `UI_ROTATION` in `src/ayab/display/ui.h` and build the firmware again. |
| *Move the carriage* does not disappear | Open *Hardware test* and move the carriage past the sensors, see below. Check the machine type. |
| Letters are mirrored in the knitted piece | Switch *Image: purl side* to *Image: knit side*. |
| *No readable SD card* | The card needs the format FAT32. Most cards with 64 GB or more have exFAT. |
| Images on the card are missing | Only PNG and PBM images with up to 200 x 1000 pixels can be used, and 100 for each folder. |
| *The pattern could not be saved* | The memory is full, or there are 200 patterns already. Delete some. |

### Hardware test

*Hardware test* on the start screen shows every signal of the machine and switches each solenoid.

- **Buttons 0 to 15:** one solenoid each, green when it is on. *Alternate* switches between even and odd ones every half second. *Exit* switches all of them off.
- **Left sensor:** the bar passes the upper mark when the K carriage is in front of it, and the lower one for the L carriage.
- **Right sensor:** the same, but **not for KH910/950**. These machines use the signals *KH910 K* (goes dark for the K carriage) and *KH910 L* (lights up for the L carriage).
- **Encoder A, Encoder B:** change with every needle while the carriage moves.
- **Belt phase:** changes while the carriage moves.
