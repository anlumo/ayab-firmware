/*!
 * \file pattern.h
 * \brief A stitch pattern that is stored on the device.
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

#ifndef PATTERNS_PATTERN_H_
#define PATTERNS_PATTERN_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <cstddef>
#include <cstdint>
#include <vector>

constexpr uint16_t MAX_PATTERN_WIDTH = 200U;
constexpr uint16_t MAX_PATTERN_HEIGHT = 1000U;

/// What the needles do that are not selected. The selected ones always knit.
enum class Technique : uint8_t {
  twoColors, // they knit the other yarn
  tuck,
  slip
};

/// A grid of stitches. Row 0 is at the top, the way it is drawn on the
/// display. The machine knits the bottom row first.
class Pattern {
public:
  explicit Pattern(uint16_t width = 1U, uint16_t height = 1U);

  uint16_t width() const { return m_width; }
  uint16_t height() const { return m_height; }

  /// Is the needle selected? `false` outside of the pattern.
  bool get(uint16_t x, uint16_t y) const;
  /// Does nothing outside of the pattern.
  void set(uint16_t x, uint16_t y, bool selected);

  bool operator==(const Pattern &other) const;
  bool operator!=(const Pattern &other) const { return !(*this == other); }

private:
  size_t bytesPerRow() const { return (m_width + 7U) / 8U; }

  uint16_t m_width;
  uint16_t m_height;
  std::vector<uint8_t> m_bits;
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_PATTERN_H_
