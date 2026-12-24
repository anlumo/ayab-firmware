/*!
 * \file pattern.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "pattern.h"

static uint16_t limitSize(uint16_t size, uint16_t max) { return size < 1U ? 1U : size > max ? max : size; }

/*!
 * \brief Create an empty pattern.
 * \param width Number of stitches, limited to `MAX_PATTERN_WIDTH`.
 * \param height Number of rows, limited to `MAX_PATTERN_HEIGHT`.
 */
Pattern::Pattern(uint16_t width, uint16_t height)
    : m_width(limitSize(width, MAX_PATTERN_WIDTH)), m_height(limitSize(height, MAX_PATTERN_HEIGHT)),
      m_bits(bytesPerRow() * m_height, 0U) {}

bool Pattern::get(uint16_t x, uint16_t y) const {
  if (x >= m_width || y >= m_height) {
    return false;
  }
  return (m_bits[y * bytesPerRow() + x / 8U] & (1U << (x % 8U))) != 0U;
}

void Pattern::set(uint16_t x, uint16_t y, bool selected) {
  if (x >= m_width || y >= m_height) {
    return;
  }
  uint8_t &byte = m_bits[y * bytesPerRow() + x / 8U];
  const auto mask = static_cast<uint8_t>(1U << (x % 8U));
  byte = static_cast<uint8_t>(selected ? byte | mask : byte & ~mask);
}

bool Pattern::operator==(const Pattern &other) const {
  return m_width == other.m_width && m_height == other.m_height && m_bits == other.m_bits;
}

#endif // ARDUINO_AYAB_ESP32P4
