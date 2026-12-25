/*!
 * \file ui.h
 * \brief The screens, made with LVGL.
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

#ifndef DISPLAY_UI_H_
#define DISPLAY_UI_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "model.h"
#include "ui_patterns.h"

#include <lvgl.h>

// Size of the landscape layout
constexpr int32_t UI_WIDTH = 1920;
constexpr int32_t UI_HEIGHT = 480;

// The panel is a portrait one. Use `LV_DISPLAY_ROTATION_270` if it is mounted
// the other way round.
constexpr lv_display_rotation_t UI_ROTATION = LV_DISPLAY_ROTATION_90;

/// Called when a button is touched
using SendCommand = void (*)(const DisplayCommand &command);

// An LVGL display has to exist before. Both must be called from the task that
// runs `lv_timer_handler()`.
void uiCreate(SendCommand sendCommand, StartKnitting startKnitting, PatternStore *store, CardReader *card);
void uiUpdate(const DisplayStatus &status);

lv_area_t uiRotate(lv_display_t *display, const lv_area_t *area, const uint8_t *pixels, uint8_t *rotated);

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_UI_H_
