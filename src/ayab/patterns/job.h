/*!
 * \file job.h
 * \brief Knits a stored pattern without the PC.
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

#ifndef PATTERNS_JOB_H_
#define PATTERNS_JOB_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <memory>

#include "../fsm.h"
#include "request.h"

// The job answers the line requests of `Knitter` in place of the PC. These
// functions must be called from the main loop only.

Err_t startPatternJob(std::unique_ptr<const KnitRequest> request);
void stopPatternJob();
void updatePatternJob();
bool isPatternJobActive();
bool isMachineFree();

struct PatternProgress {
  bool active;
  bool ribber;        // two passes per row, one for each color
  uint8_t color;      // of the current line, see `passColor()`
  uint8_t startColor;
  uint32_t startPass; // first pass of this job
  uint32_t rows;      // of the whole piece
};
PatternProgress getPatternProgress();

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_JOB_H_
