/*!
 * \file panel.h
 * \brief Driver for the Waveshare 8.8-DSI-TOUCH-A display.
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

#ifndef DISPLAY_PANEL_H_
#define DISPLAY_PANEL_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <Arduino.h>

// The panel is a portrait one
constexpr int32_t PANEL_WIDTH = 480;
constexpr int32_t PANEL_HEIGHT = 1920;

struct TouchPoint {
  int32_t x;
  int32_t y;
  bool pressed;
};

// All functions must be called from the same task.
bool panelInit();
void panelDraw(int32_t x, int32_t y, int32_t width, int32_t height, const void *pixels);
TouchPoint panelReadTouch();

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_PANEL_H_
