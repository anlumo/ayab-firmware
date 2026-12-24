/*!
 * \file ui_widgets.h
 * \brief Parts that all screens use.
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

#ifndef DISPLAY_UI_WIDGETS_H_
#define DISPLAY_UI_WIDGETS_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <Arduino.h>
#include <lvgl.h>

#include <functional>
#include <string>
#include <vector>

static const lv_font_t *const FONT_SMALL = &lv_font_montserrat_28;
static const lv_font_t *const FONT_MEDIUM = &lv_font_montserrat_36;
static const lv_font_t *const FONT_LARGE = &lv_font_montserrat_48;

constexpr uint32_t COLOR_BACKGROUND = 0x0F1417U;
constexpr uint32_t COLOR_SURFACE = 0x263038U;
constexpr uint32_t COLOR_TEXT = 0xF2F5F7U;
constexpr uint32_t COLOR_MUTED = 0xA3B0BAU;
constexpr uint32_t COLOR_GOOD = 0x43D787U;
constexpr uint32_t COLOR_ATTENTION = 0xFFB52EU;
constexpr uint32_t COLOR_BAD = 0xFF6B5EU;
constexpr uint32_t COLOR_INFO = 0x6CB8FFU;
constexpr uint32_t COLOR_NEEDLE_IDLE = 0x5A6872U;
constexpr uint32_t COLOR_NEEDLE_UNUSED = 0x2B353DU;

constexpr int32_t MARGIN = 48;

// LVGL redraws an object whenever a property is set, so these only set the ones
// that change.
bool setText(lv_obj_t *label, const char *text);
void setTextColor(lv_obj_t *obj, uint32_t color);
void setBackground(lv_obj_t *obj, uint32_t color);
void setVisible(lv_obj_t *obj, bool visible);

lv_obj_t *createScreen();
lv_obj_t *createLabel(lv_obj_t *parent, const lv_font_t *font, int32_t x, int32_t y, const char *text = "");
lv_obj_t *createBox(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t color);
lv_obj_t *createButton(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, const char *text,
                       const lv_font_t *font, lv_event_cb_t callback, void *userData = nullptr);
void setButtonText(lv_obj_t *button, const char *text);
void setButtonActive(lv_obj_t *button, bool active);

/// A number with buttons to change it. Holding a button changes it faster.
class Stepper {
public:
  static constexpr int32_t WIDTH = 288;
  static constexpr int32_t HEIGHT = 116;

  using Format = std::string (*)(int32_t value);

  void create(lv_obj_t *parent, int32_t x, int32_t y, const char *caption, void (*changed)(), Format format = nullptr);
  void set(int32_t value, int32_t min, int32_t max);
  int32_t value() const { return m_value; }

private:
  static void onEvent(lv_event_t *event);
  void change(int32_t difference);
  void show();

  lv_obj_t *m_label = nullptr;
  lv_obj_t *m_minus = nullptr;
  void (*m_changed)() = nullptr;
  Format m_format = nullptr;
  int32_t m_value = 0;
  int32_t m_min = 0;
  int32_t m_max = 0;
  int32_t m_repeats = 0;
};

/// Stitches as small squares
class StitchImage {
public:
  StitchImage(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t color);
  ~StitchImage();
  StitchImage(const StitchImage &) = delete;
  StitchImage &operator=(const StitchImage &) = delete;

  /// \param opacity Called for every stitch, 0 = background.
  void draw(int32_t cellSize, const std::function<uint8_t(int32_t x, int32_t y)> &opacity);

private:
  lv_obj_t *m_image;
  lv_image_dsc_t m_descriptor;
  std::vector<uint8_t> m_pixels;
};

/// Create a dialog in front of a screen. Delete it with `closeDialog()`.
lv_obj_t *createDialog(lv_obj_t *screen, int32_t width, int32_t height);
void closeDialog(lv_obj_t *dialog);
/// \param confirmed Called if the user chooses the right button, can be `nullptr`.
/// \param cancel Text of the left button, `nullptr` = no button
lv_obj_t *showQuestion(lv_obj_t *screen, const char *text, const char *cancel, const char *confirm,
                       void (*confirmed)());

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_UI_WIDGETS_H_
