/*!
 * \file editor.cpp
 * \brief Changes to a pattern, with undo.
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

#include "editor.h"

#include <algorithm>
#include <cstdlib>

constexpr uint16_t MAX_FLOAT = 7U;       // stitches
constexpr uint16_t MAX_TUCK_ACROSS = 2U; // needles
constexpr uint16_t MAX_TUCK_UP = 4U;     // rows

/// Create a pattern of this size from `get(x, y)`
template <typename Get> static Pattern build(uint16_t width, uint16_t height, Get get) {
  Pattern result(width, height);
  for (uint16_t y = 0U; y < result.height(); y++) {
    for (uint16_t x = 0U; x < result.width(); x++) {
      result.set(x, y, get(x, y));
    }
  }
  return result;
}

static uint16_t wrap(int32_t value, uint16_t size) {
  return static_cast<uint16_t>((value % size + size) % size);
}

Pattern resized(const Pattern &pattern, uint16_t width, uint16_t height, Fill fill) {
  const int32_t newRows = Pattern(width, height).height() - pattern.height(); // at the top
  return build(width, height, [&](uint16_t x, uint16_t y) {
    const int32_t oldY = y - newRows;
    if (fill == Fill::repeat) {
      return pattern.get(wrap(x, pattern.width()), wrap(oldY, pattern.height()));
    }
    return oldY >= 0 && pattern.get(x, static_cast<uint16_t>(oldY));
  });
}

Pattern mirrored(const Pattern &pattern) {
  return build(pattern.width(), pattern.height(), [&](uint16_t x, uint16_t y) {
    return pattern.get(static_cast<uint16_t>(pattern.width() - 1U - x), y);
  });
}

Pattern flipped(const Pattern &pattern) {
  return build(pattern.width(), pattern.height(), [&](uint16_t x, uint16_t y) {
    return pattern.get(x, static_cast<uint16_t>(pattern.height() - 1U - y));
  });
}

Pattern inverted(const Pattern &pattern) {
  return build(pattern.width(), pattern.height(), [&](uint16_t x, uint16_t y) { return !pattern.get(x, y); });
}

Pattern shifted(const Pattern &pattern, int32_t right, int32_t down) {
  return build(pattern.width(), pattern.height(), [&](uint16_t x, uint16_t y) {
    return pattern.get(wrap(x - right, pattern.width()), wrap(y - down, pattern.height()));
  });
}

/// Longest run of `value` in `get(0)` to `get(size - 1)` when it is repeated,
/// or `unlimited` if there is nothing else.
template <typename Get> static uint16_t longestRun(uint16_t size, bool value, uint16_t unlimited, Get get) {
  uint16_t longest = 0U;
  uint16_t run = 0U;
  for (uint32_t i = 0U; i < 2U * size; i++) {
    run = get(static_cast<uint16_t>(i % size)) == value ? run + 1U : 0U;
    longest = std::max(longest, run);
  }
  return longest >= 2U * size ? unlimited : longest;
}

static uint16_t longestRunAcross(const Pattern &pattern, bool value) {
  uint16_t longest = 0U;
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    longest = std::max(longest, longestRun(pattern.width(), value, MAX_PATTERN_WIDTH,
                                           [&](uint16_t x) { return pattern.get(x, y); }));
  }
  return longest;
}

uint16_t longestFloat(const Pattern &pattern) {
  return std::max(longestRunAcross(pattern, false), longestRunAcross(pattern, true));
}

PatternCheck checkPattern(const Pattern &pattern, Technique technique) {
  if (technique == Technique::twoColors) {
    const uint16_t across = longestFloat(pattern);
    return {across, 0U, across <= MAX_FLOAT};
  }
  uint16_t up = 0U;
  for (uint16_t x = 0U; x < pattern.width(); x++) {
    up = std::max(up, longestRun(pattern.height(), false, MAX_PATTERN_HEIGHT,
                                 [&](uint16_t y) { return pattern.get(x, y); }));
  }
  const uint16_t across = longestRunAcross(pattern, false);
  const uint16_t maxAcross = technique == Technique::tuck ? MAX_TUCK_ACROSS : MAX_FLOAT;
  return {across, up, across <= maxAcross && up <= MAX_TUCK_UP};
}

void PatternEditor::open(const Pattern &pattern) {
  m_pattern = pattern;
  m_saved = pattern;
  m_drawing = false;
  m_undo.clear();
  m_redo.clear();
}

void PatternEditor::beginStroke(int32_t x, int32_t y) {
  endStroke();
  m_beforeStroke = m_pattern;
  m_drawing = true;
  m_value = !isSelected(x, y);
  m_lastX = x;
  m_lastY = y;
  draw(x, y);
}

/*!
 * \brief Draw a line from the last stitch to this one.
 *
 * The touch screen reports only some points of a fast movement.
 */
void PatternEditor::continueStroke(int32_t x, int32_t y) {
  if (!m_drawing) {
    return;
  }
  const int32_t steps = std::max(std::abs(x - m_lastX), std::abs(y - m_lastY));
  for (int32_t i = 1; i <= steps; i++) {
    // Rounded to the nearest stitch
    const auto position = [&](int32_t from, int32_t to) {
      const int32_t distance = 2 * (to - from) * i;
      return from + (distance + (distance < 0 ? -steps : steps)) / (2 * steps);
    };
    draw(position(m_lastX, x), position(m_lastY, y));
  }
  m_lastX = x;
  m_lastY = y;
}

void PatternEditor::endStroke() {
  if (m_drawing) {
    m_drawing = false;
    addUndoStep(m_beforeStroke);
  }
}

/*!
 * \brief Replace the whole pattern. This can be undone.
 */
void PatternEditor::apply(const Pattern &pattern) {
  endStroke();
  const Pattern before = m_pattern;
  m_pattern = pattern;
  addUndoStep(before);
}

void PatternEditor::undo() { move(&m_undo, &m_redo); }

void PatternEditor::redo() { move(&m_redo, &m_undo); }

// private methods

bool PatternEditor::isSelected(int32_t x, int32_t y) const {
  return x >= 0 && y >= 0 && x < m_pattern.width() && y < m_pattern.height() &&
         m_pattern.get(static_cast<uint16_t>(x), static_cast<uint16_t>(y));
}

void PatternEditor::draw(int32_t x, int32_t y) {
  if (x >= 0 && y >= 0 && x < m_pattern.width() && y < m_pattern.height()) {
    m_pattern.set(static_cast<uint16_t>(x), static_cast<uint16_t>(y), m_value);
  }
}

void PatternEditor::addUndoStep(const Pattern &before) {
  if (before == m_pattern) {
    return;
  }
  m_redo.clear();
  m_undo.push_back(before);
  if (m_undo.size() > MAX_UNDO_STEPS) {
    m_undo.pop_front();
  }
}

void PatternEditor::move(std::deque<Pattern> *from, std::deque<Pattern> *to) {
  endStroke();
  if (from->empty()) {
    return;
  }
  to->push_back(m_pattern);
  m_pattern = from->back();
  from->pop_back();
}

#endif // ARDUINO_AYAB_ESP32P4
