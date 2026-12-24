/*!
 * \file editor.h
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

#ifndef PATTERNS_EDITOR_H_
#define PATTERNS_EDITOR_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <deque>

#include "pattern.h"

/// What to put into the new stitches of a larger pattern
enum class Fill : uint8_t { empty, repeat };

/// Change the size at the right and at the top: the row that is knitted first stays the same.
Pattern resized(const Pattern &pattern, uint16_t width, uint16_t height, Fill fill);
Pattern mirrored(const Pattern &pattern);
Pattern flipped(const Pattern &pattern);
Pattern inverted(const Pattern &pattern);
/// Move the stitches, the ones that leave the pattern come back at the other side.
Pattern shifted(const Pattern &pattern, int32_t right, int32_t down);

/// Longest float with two colors when the pattern is repeated across: the
/// number of stitches that one of the yarns has to skip. A row with only one
/// color counts as `MAX_PATTERN_WIDTH`.
uint16_t longestFloat(const Pattern &pattern);

struct PatternCheck {
  uint16_t across; // two colors: `longestFloat()`, otherwise not selected needles side by side
  uint16_t up;     // rows in which the same needle is not selected, one after the other, 0 with two colors
  bool ok;         // can be knitted without problems
};

/// Is the pattern suitable for the technique when it is repeated in both directions?
PatternCheck checkPattern(const Pattern &pattern, Technique technique);

constexpr size_t MAX_UNDO_STEPS = 50U;

class PatternEditor {
public:
  void open(const Pattern &pattern);
  const Pattern &pattern() const { return m_pattern; }
  bool isChanged() const { return m_pattern != m_saved; }
  void markSaved() { m_saved = m_pattern; }

  // Drawing with the finger: the first stitch is toggled, all others get the
  // same value.
  void beginStroke(int32_t x, int32_t y);
  void continueStroke(int32_t x, int32_t y);
  void endStroke();

  void apply(const Pattern &pattern);

  bool canUndo() const { return !m_undo.empty(); }
  bool canRedo() const { return !m_redo.empty(); }
  void undo();
  void redo();

private:
  bool isSelected(int32_t x, int32_t y) const;
  void draw(int32_t x, int32_t y);
  void addUndoStep(const Pattern &before);
  void move(std::deque<Pattern> *from, std::deque<Pattern> *to);

  Pattern m_pattern;
  Pattern m_saved;
  Pattern m_beforeStroke;
  bool m_drawing = false;
  bool m_value = false;
  int32_t m_lastX = 0;
  int32_t m_lastY = 0;
  std::deque<Pattern> m_undo;
  std::deque<Pattern> m_redo;
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_EDITOR_H_
