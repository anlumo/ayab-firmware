/*!
 * \file ui_fabric.h
 * \brief Screen that shows a pattern as it looks after knitting.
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

#ifndef DISPLAY_UI_FABRIC_H_
#define DISPLAY_UI_FABRIC_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <lvgl.h>

#include "../patterns/request.h"
#include "../patterns/store.h"

constexpr int32_t FABRIC_WIDTH = 1400; // pixels, the rest of the screen is for the yarns

// Two groups of buttons for the yarns
constexpr int32_t YARN_COLUMNS = 6;
constexpr int32_t YARN_X = 1424;
constexpr int32_t YARN_Y[] = {50, 234};
constexpr int32_t YARN_BUTTON_WIDTH = 66;
constexpr int32_t YARN_BUTTON_HEIGHT = 60;
constexpr int32_t YARN_GAP = 10;

/// \param back Called when the user leaves the screen.
void fabricCreate(PatternStore *store, void (*back)());
/// \return The screen to show.
lv_obj_t *fabricOpen(const KnitRequest &request, Technique technique);

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_UI_FABRIC_H_
