/*!
 * \file request.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "request.h"

#include "../com.h"

/*!
 * \brief Work out the needles of one row.
 * \param request Pattern and settings of the job.
 * \param row Row of the piece, 0 is knitted first.
 * \param line Result with `MAX_LINE_BUFFER_LEN` bytes, bit = 0: selected.
 */
void selectNeedles(const KnitRequest &request, uint32_t row, uint8_t *line) {
  const Pattern &pattern = request.pattern;
  const JobSettings &settings = request.settings;
  const int width = pattern.width();
  const auto y = static_cast<uint16_t>(pattern.height() - 1U - row % pattern.height());

  // Same position as in the AYAB app: in the center, or one needle to the
  // right of it if that is not possible
  const int space = settings.lastNeedle - settings.firstNeedle + 1 - width;
  const int start = settings.firstNeedle + (space >= 0 ? (space + 1) / 2 : -(-space / 2));

  memset(line, 0xFF, MAX_LINE_BUFFER_LEN);
  for (int needle = settings.firstNeedle; needle <= settings.lastNeedle; needle++) {
    int x = needle - start;
    if (settings.repeatAcross) {
      x = (x % width + width) % width;
    } else if (x < 0 || x >= width) {
      continue;
    }
    if (pattern.get(static_cast<uint16_t>(settings.mirrored ? width - 1 - x : x), y)) {
      line[needle / 8] = static_cast<uint8_t>(line[needle / 8] & ~(1U << (needle % 8)));
    }
  }
}

static uint32_t passesPerRow(const JobSettings &settings) { return settings.ribber ? 2U : 1U; }

uint32_t numPasses(const JobSettings &settings) { return settings.rows * passesPerRow(settings); }

uint32_t startPass(const JobSettings &settings) {
  return settings.startRow * passesPerRow(settings) + (settings.ribber && settings.secondPass ? 1U : 0U);
}

uint8_t passColor(const JobSettings &settings, uint32_t pass) {
  return settings.ribber ? static_cast<uint8_t>((pass + pass / 2U) % 2U) : 0U;
}

uint8_t startColor(const JobSettings &settings) {
  // If a piece is continued, the needles are still selected
  const uint32_t pass = startPass(settings);
  return passColor(settings, pass > 0U ? pass - 1U : 0U);
}

/*!
 * \brief Work out the needles of one pass.
 * \param request Pattern and settings of the job.
 * \param pass Pass of the piece, starts with 0.
 * \param line Result with `MAX_LINE_BUFFER_LEN` bytes, bit = 0: selected.
 *
 * With the ribber, each row needs one pass per color. This is the same as
 * "Ribber: Classic" with two colors in the AYAB app: the order is A B B A, so
 * the yarn is always changed at the side where the job has been started.
 */
void selectPass(const KnitRequest &request, uint32_t pass, uint8_t *line) {
  const JobSettings &settings = request.settings;
  selectNeedles(request, pass / passesPerRow(settings), line);
  if (settings.ribber && passColor(settings, pass) == 0U) {
    // The background, also beside the pattern
    for (int needle = settings.firstNeedle; needle <= settings.lastNeedle; needle++) {
      line[needle / 8] = static_cast<uint8_t>(line[needle / 8] ^ (1U << (needle % 8)));
    }
  }
}

Err_t checkSettings(const JobSettings &settings) {
  const auto machine = static_cast<uint8_t>(settings.machine);
  if (machine >= NUM_MACHINES) {
    return ErrorCode::no_machine_type;
  }
  if (settings.firstNeedle >= settings.lastNeedle || settings.lastNeedle >= NUM_NEEDLES[machine]) {
    return ErrorCode::needle_value_invalid;
  }
  return settings.startRow < settings.rows ? ErrorCode::success : ErrorCode::argument_invalid;
}

#endif // ARDUINO_AYAB_ESP32P4
