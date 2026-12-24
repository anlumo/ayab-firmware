/*!
 * \file library.cpp
 * \brief Ready-made stitch patterns.
 *
 * This file is part of AYAB.
 *
 *    AYAB is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    AYAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with AYAB.  If not, see <http://www.gnu.org/licenses/>.
 *
 *    http://ayab-knitting.com
 */

#ifdef ARDUINO_AYAB_ESP32P4

#include "library.h"

// All of them can be repeated in both directions. The limits of
// `checkPattern()` apply, and no two needles side by side may tuck.
const LibraryPattern LIBRARY[] = {
    {"Fine check", Technique::twoColors, 2U, 2U,
     "X."
     ".X"},
    {"Check", Technique::twoColors, 4U, 4U,
     "XX.."
     "XX.."
     "..XX"
     "..XX"},
    {"Seeds", Technique::twoColors, 4U, 2U,
     "X..."
     "..X."},
    {"Pinstripe", Technique::twoColors, 2U, 1U,
     "X."},
    {"Stripes", Technique::twoColors, 4U, 1U,
     "XX.."},
    {"Diagonal", Technique::twoColors, 4U, 4U,
     "XX.."
     ".XX."
     "..XX"
     "X..X"},
    {"Houndstooth", Technique::twoColors, 4U, 4U,
     "XX.X"
     ".XXX"
     "XXX."
     ".X.."},
    {"Zigzag", Technique::twoColors, 8U, 4U,
     "XX....XX"
     ".XX..XX."
     "..XXXX.."
     "X..XX..X"},
    {"Diamonds", Technique::twoColors, 12U, 12U,
     "XX...XXX...X"
     "X...XXXXX..."
     "...XXX.XXX.."
     "..XXX...XXX."
     ".XXX.....XXX"
     "XXX...X...XX"
     "XX...XXX...X"
     "XXX...X...XX"
     ".XXX.....XXX"
     "..XXX...XXX."
     "...XXX.XXX.."
     "X...XXXXX..."},
    {"Hearts", Technique::twoColors, 12U, 12U,
     ".XX.XX......"
     "XXXXXXX....."
     "XXXXXXX....."
     ".XXXXX......"
     "..XXX...X.X."
     "...X.....X.."
     ".......XX.XX"
     "X.....XXXXXX"
     "X.....XXXXXX"
     ".......XXXXX"
     "..X.X...XXX."
     "...X.....X.."},
    {"Fir trees", Technique::twoColors, 12U, 12U,
     "...X.....X.."
     "..XXX....X.."
     ".XXXXX......"
     "..XXX....X.."
     ".XXXXX......"
     "XXXXXXX....."
     "...X.....X.."
     "...X....XXX."
     ".......XXXXX"
     "...X....XXX."
     ".......XXXXX"
     "X.....XXXXXX"},
    {"Star", Technique::twoColors, 18U, 18U,
     "..XXX...X...XXX..."
     "..XXXX.....XXXX..."
     "XX.XXXX...XXXX.XXX"
     "XXX.XXXX.XXXX.XXX."
     "XXXX.XXXXXXX.XXXX."
     ".XXXX.XX.XX.XXXX.."
     "..XXXX.X.X.XXXX..X"
     "...XXXX...XXXX...."
     "X...X...X...X...X."
     "...XXXX...XXXX...."
     "..XXXX.X.X.XXXX..X"
     ".XXXX.XX.XX.XXXX.."
     "XXXX.XXXXXXX.XXXX."
     "XXX.XXXX.XXXX.XXX."
     "XX.XXXX...XXXX.XXX"
     "..XXXX.....XXXX..."
     "..XXX...X...XXX..."
     "..X...X...X...X..."},
    {"Flowers", Technique::twoColors, 10U, 8U,
     "..X....X.."
     ".XXX......"
     "XX.XX....."
     ".XXX......"
     "..X....X.."
     "......XXX."
     ".....XX.XX"
     "......XXX."},
    {"Waves", Technique::twoColors, 8U, 6U,
     "XXXX..XX"
     "XXX....X"
     "XX......"
     "....XX.."
     "...XXXX."
     "..XXXXXX"},
    {"Greek key", Technique::twoColors, 8U, 8U,
     "XXXXXXX."
     "X.....X."
     "X.XXX.X."
     "X.X.X.X."
     "X.X...X."
     "X.XXXXX."
     "X......."
     "X.XXXXXX"},
    {"Bricks", Technique::twoColors, 8U, 6U,
     "XXXXXXX."
     "XXXXXXX."
     "X......."
     "XXX.XXXX"
     "XXX.XXXX"
     "....X..."},
    {"Crosses", Technique::twoColors, 6U, 6U,
     ".X...."
     "XXX..."
     ".X...."
     "....X."
     "...XXX"
     "....X."},
    {"Lattice", Technique::twoColors, 8U, 8U,
     "XX......"
     "XXX....X"
     "..XX..XX"
     "...XXXX."
     "....XX.."
     "...XXXX."
     "..XX..XX"
     "XXX....X"},
    {"Fine honeycomb", Technique::tuck, 2U, 4U,
     ".X"
     ".X"
     "X."
     "X."},
    {"Honeycomb", Technique::tuck, 4U, 8U,
     ".XXX"
     ".XXX"
     ".XXX"
     "XXXX"
     "XX.X"
     "XX.X"
     "XX.X"
     "XXXX"},
    {"Mock rib", Technique::tuck, 3U, 4U,
     ".XX"
     ".XX"
     ".XX"
     "XXX"},
    {"Bubbles", Technique::tuck, 6U, 12U,
     ".XXXXX"
     ".XXXXX"
     ".XXXXX"
     ".XXXXX"
     "XXXXXX"
     "XXXXXX"
     "XXX.XX"
     "XXX.XX"
     "XXX.XX"
     "XXX.XX"
     "XXXXXX"
     "XXXXXX"},
    {"Tuck diamonds", Technique::tuck, 8U, 16U,
     "XXXX.XXX"
     "XXXX.XXX"
     "XXX.X.XX"
     "XXX.X.XX"
     "XX.XXX.X"
     "XX.XXX.X"
     "X.XXXXX."
     "X.XXXXX."
     ".XXX.XXX"
     ".XXX.XXX"
     "X.XXXXX."
     "X.XXXXX."
     "XX.XXX.X"
     "XX.XXX.X"
     "XXX.X.XX"
     "XXX.X.XX"},
    {"Slip check", Technique::slip, 2U, 4U,
     "X."
     "X."
     ".X"
     ".X"},
    {"Slip rib", Technique::slip, 3U, 2U,
     "XX."
     "XXX"},
    {"Small tweed", Technique::slip, 2U, 4U,
     "X."
     "XX"
     ".X"
     "XX"},
    {"Slip bricks", Technique::slip, 4U, 8U,
     "XXX."
     "XXX."
     "XXXX"
     "XXXX"
     "X.XX"
     "X.XX"
     "XXXX"
     "XXXX"},
    {"Blisters", Technique::slip, 4U, 6U,
     "XX.."
     "XX.."
     "XXXX"
     "..XX"
     "..XX"
     "XXXX"},
};

const size_t LIBRARY_SIZE = sizeof(LIBRARY) / sizeof(LIBRARY[0]);

Pattern loadLibraryPattern(size_t index) {
  const LibraryPattern &entry = LIBRARY[index];
  Pattern pattern(entry.width, entry.height);
  for (uint16_t y = 0U; y < entry.height; y++) {
    for (uint16_t x = 0U; x < entry.width; x++) {
      pattern.set(x, y, entry.stitches[y * entry.width + x] == 'X');
    }
  }
  return pattern;
}

#endif // ARDUINO_AYAB_ESP32P4
