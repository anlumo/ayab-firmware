/*!
 * \file library.h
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

#ifndef PATTERNS_LIBRARY_H_
#define PATTERNS_LIBRARY_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "pattern.h"

struct LibraryPattern {
  const char *name;
  Technique technique;
  uint16_t width;
  uint16_t height;
  const char *stitches; // all rows from the top to the bottom, X = selected
};

extern const LibraryPattern LIBRARY[];
extern const size_t LIBRARY_SIZE;

Pattern loadLibraryPattern(size_t index);

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_LIBRARY_H_
