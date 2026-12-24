/*!
 * \file request.h
 * \brief How a stored pattern is to be knitted.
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

#ifndef PATTERNS_REQUEST_H_
#define PATTERNS_REQUEST_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "../encoders.h"
#include "../fsm.h"
#include "pattern.h"

struct JobSettings {
  Machine_t machine;
  uint8_t firstNeedle; // needles in work, counted from the left, starts with 0
  uint8_t lastNeedle;
  bool repeatAcross; // on all needles in work, otherwise once in their center
  bool mirrored;     // the image shows the knit side, not the purl side
  uint32_t rows;     // of the whole piece, the pattern is repeated upwards
  uint32_t startRow; // to continue a piece, 0 = from the beginning
};

struct KnitRequest {
  Pattern pattern;
  JobSettings settings;
};

/// Work out the needles of one row, in the format of the line buffer of
/// `Knitter`: bit = 0 for a selected needle.
void selectNeedles(const KnitRequest &request, uint32_t row, uint8_t *line);

/// \return Error code (0 = success, other values = error).
Err_t checkSettings(const JobSettings &settings);

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_REQUEST_H_
