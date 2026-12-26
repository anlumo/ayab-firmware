# Patterns

How stored patterns are saved, converted to needles, checked and drawn. The code is in [`src/ayab/patterns`](../src/ayab/patterns).

## Limits

| | |
| --- | --- |
| Size | 1 x 1 to 200 x 1000 stitches |
| Name | up to 24 bytes, one line |
| Own patterns | up to 200. The memory has 3.4 MB, enough for about 120 patterns of the largest size (calculated). |
| Undo | 50 steps |
| Piece | up to 9999 rows |

## Techniques

A drawn stitch means that the needle is selected, and it always knits. The technique says what the other needles do.

| Technique | Name in the file | Selected needles | Other needles |
| --- | --- | --- | --- |
| Two colors | `colors` | knit yarn B | knit yarn A |
| Tuck | `tuck` | knit | hold the stitch, the yarn lies on the needle |
| Slip | `slip` | knit | hold the stitch, the yarn passes in front of it |

The firmware only selects needles. The buttons on the carriage decide what the needles do, so the technique must match them.

## File format

Own patterns are binary PBM images (`P4`), which the AYAB app and most graphics programs can open. Black pixels are drawn stitches. The first comment is the name and the second one the technique. If there is no technique, it is `colors`.

The ready-made pattern *Check* as a file:

```text
50 34 0A                          P4
23 20 43 68 65 63 6B 0A           # Check
23 20 63 6F 6C 6F 72 73 0A        # colors
34 20 34 0A                       4 4
C0 C0 30 30                       XX.. XX.. ..XX ..XX
```

- Each row starts with a new byte, and the highest bit is the leftmost stitch.
- The first row in the file is the top one. The last row is knitted first.

Files in the flash memory (LittleFS, in the partition `spiffs`):

| File | Content |
| --- | --- |
| `<number>.pbm` | one pattern, numbers from 1 to 65535 |
| `settings.txt` | machine, first needle, last needle, repeat across, mirrored, ribber: six numbers |
| `yarns.txt` | colors for the preview: background and pattern, as `RRGGBB` |
| `new.tmp` | exists only while a file is being written |

A new file is written completely before it replaces the old one, so a power failure cannot damage a saved pattern. Damaged files are skipped, and their number is not used again.

## From a pattern to needles

`selectNeedles()` works out one row, `selectPass()` one pass of the carriage.

- **Row:** row `r` of the piece uses the image row `height - 1 - r % height`.
- **Position:** the pattern is centered on the needles in work. If that is not possible, it is one needle further to the right, like in the AYAB app.
- **Across:** *Repeat across* continues the pattern to both sides from there.
- **Side:** *Image: knit side* mirrors each repeat, because the purl side faces the knitter.

### Passes

The machine selects needles in one pass and knits them in the next one. So a piece with 100 rows needs 101 passes: the first one only selects, and the last one only knits. Like the AYAB app, the firmware adds an empty line for this at the end.

### Two colors with the ribber

Each row has one pass for each color. The needles are the same as with *Ribber: Classic* with two colors in the AYAB app. This was compared with its Python code for 288 random patterns with 8478 passes, without any difference.

| Pass that selects | Needles | Row |
| --- | --- | --- |
| 1 | yarn A | 1 |
| 2 | yarn B | 1 |
| 3 | yarn B | 2 |
| 4 | yarn A | 2 |
| 5 | yarn A | 3 |

Because of this order, the yarn always changes at the side where the job started. The KRC-830 is at the left, so the job has to start there.

One difference: the AYAB app uses the most frequent color as yarn A. Here it is always the background.

Three or more colors, and the other ribber modes of the app, need the computer.

## Ready-made patterns

| Technique | Patterns |
| --- | --- |
| Two colors (18) | Fine check, Check, Seeds, Pinstripe, Stripes, Diagonal, Houndstooth, Zigzag, Diamonds, Hearts, Fir trees, Star, Flowers, Waves, Greek key, Bricks, Crosses, Lattice |
| Tuck (5) | Fine honeycomb, Honeycomb, Mock rib, Bubbles, Tuck diamonds |
| Slip (5) | Slip check, Slip rib, Small tweed, Slip bricks, Blisters |

They are in [`library.cpp`](../src/ayab/patterns/library.cpp) as text, so new ones are easy to add. See [Development](development.md#add-a-ready-made-pattern).

## SD card

- **Card:** microSD in the slot of the module, format FAT32. exFAT cannot be read. The board never writes to the card.
- **Images:** PNG with one pixel for each stitch, or binary PBM. PNG images with 16 bits per color cannot be used. Files can have up to 1 MB.
- **Other image types** (BMP, GIF, JPG, TIF, WebP) are counted and reported, but not read.
- **Colors:** the brightness limit is halfway between the darkest and the brightest pixel. Darker pixels are drawn stitches, transparent ones count as white. So an image with two colors works, whatever they are, but one with more colors gives poor results.
- **Technique:** *Two colors*, unless a PBM file names another one. It can be changed on the page of the pattern.
- **Name:** the file name without its ending. The display has no umlauts, so `ä` becomes `ae`. Other special characters become `_`.
- **Folders:** shown in alphabetical order, with up to 100 patterns each. Hidden files are skipped.

The card can be removed as soon as all patterns are shown.

## Warnings

`checkPattern()` assumes that the pattern repeats in both directions. The limits are in [`editor.cpp`](../src/ayab/patterns/editor.cpp).

| Technique | Side by side | One above the other |
| --- | --- | --- |
| Two colors | up to 7 stitches without a change of the yarn | no limit |
| Tuck | up to 2 needles | up to 4 rows |
| Slip | up to 7 needles | up to 4 rows |

There are no warnings with the ribber, because it leaves no floats. The limits are common rules of thumb and not from a manual.

## Previews

Both use the needles and rows of the settings. They are drawn from geometric shapes, and nothing was compared with real swatches.

| | Two colors | Tuck and slip |
| --- | --- | --- |
| Class | `ColorFabric` in `fabric.cpp` | `TextureFabric` in `texture.cpp` |
| Side | knit side, mirrored compared to the needles | purl side, like at the machine |
| Yarns | 2 | 1 |
| Stitch sizes in pixels | 7 x 5, 14 x 10, 28 x 20 | the same |

Assumptions:

- 5 stitches are as wide as 7 rows are high. That is usual for plain knitting. Two-color fabric is often closer to square.
- Tuck and slip: a held stitch ends at the next row that its needle knits, but is drawn at most 8 rows long. It pulls the rows around it together by 0.22 rows for each additional row.
- The real fabric also changes its width and length. The preview does not show that.

`TextureFabric` calculates each shape of a stitch once and reuses it, with up to about 8 MB of memory.
