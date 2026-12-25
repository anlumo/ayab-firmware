/*!
 * \file ui_patterns.h
 * \brief The screens for stored patterns: library, knitting settings and editor.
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

#ifndef DISPLAY_UI_PATTERNS_H_
#define DISPLAY_UI_PATTERNS_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <lvgl.h>

#include "../patterns/card.h"
#include "../patterns/request.h"
#include "../patterns/store.h"

// Stitches in the editor, in the normal zoom level
constexpr int32_t EDITOR_GRID_X = 48;
constexpr int32_t EDITOR_GRID_Y = 44;
constexpr int32_t EDITOR_GRID_WIDTH = 1260;
constexpr int32_t EDITOR_GRID_HEIGHT = 420;
constexpr int32_t EDITOR_CELL = 42;

// All needles, with the part that is shown in the editor
constexpr int32_t EDITOR_OVERVIEW_X = 1320;
constexpr int32_t EDITOR_OVERVIEW_WIDTH = 600;
constexpr int32_t EDITOR_OVERVIEW_HEIGHT = 150;

/// Called when the user starts to knit a pattern
using StartKnitting = void (*)(const KnitRequest &request);

/// \param screenChanged Called when `patternsScreen()` returns a different screen.
void patternsCreate(PatternStore *store, CardReader *card, StartKnitting startKnitting, void (*screenChanged)());
/// Show the list of all patterns.
void patternsOpen();
void patternsClose();
/// Show the pattern of the last job again, to continue with this row (starts with 1).
/// \param secondPass With the ribber: continue with the second color of the row.
void patternsContinue(uint32_t row, bool secondPass);
/// The screen to show, or `nullptr` if they are closed
lv_obj_t *patternsScreen();
/// Name of the last pattern that was started
const char *patternsJobName();

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_UI_PATTERNS_H_
