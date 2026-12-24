/*!
 * \file ui_widgets.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "ui_widgets.h"

#include <algorithm>

bool setText(lv_obj_t *label, const char *text) {
  if (strcmp(lv_label_get_text(label), text) == 0) {
    return false;
  }
  lv_label_set_text(label, text);
  return true;
}

void setTextColor(lv_obj_t *obj, uint32_t color) {
  if (!lv_color_eq(lv_obj_get_style_text_color(obj, LV_PART_MAIN), lv_color_hex(color))) {
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
  }
}

void setBackground(lv_obj_t *obj, uint32_t color) {
  if (!lv_color_eq(lv_obj_get_style_bg_color(obj, LV_PART_MAIN), lv_color_hex(color))) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
  }
}

void setVisible(lv_obj_t *obj, bool visible) {
  if (visible == lv_obj_is_hidden(obj)) {
    lv_obj_set_hidden(obj, !visible);
  }
}

lv_obj_t *createScreen() {
  lv_obj_t *screen = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(screen, lv_color_hex(COLOR_BACKGROUND), 0);
  lv_obj_set_style_text_color(screen, lv_color_hex(COLOR_TEXT), 0);
  lv_obj_set_scrollable(screen, false);
  return screen;
}

lv_obj_t *createLabel(lv_obj_t *parent, const lv_font_t *font, int32_t x, int32_t y, const char *text) {
  lv_obj_t *label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_set_pos(label, x, y);
  lv_label_set_text(label, text);
  return label;
}

lv_obj_t *createBox(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t color) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, width, height);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(box, lv_color_hex(color), 0);
  lv_obj_set_scrollable(box, false);
  lv_obj_set_clickable(box, false);
  return box;
}

lv_obj_t *createButton(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, const char *text,
                       const lv_font_t *font, lv_event_cb_t callback, void *userData) {
  lv_obj_t *button = createBox(parent, x, y, width, height, COLOR_SURFACE);
  lv_obj_set_clickable(button, true);
  lv_obj_set_style_radius(button, 12, 0);
  lv_obj_set_style_outline_width(button, 4, LV_STATE_PRESSED);
  lv_obj_set_style_outline_color(button, lv_color_hex(COLOR_TEXT), LV_STATE_PRESSED);
  lv_obj_center(createLabel(button, font, 0, 0, text));
  if (callback != nullptr) {
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, userData);
  }
  return button;
}

void setButtonText(lv_obj_t *button, const char *text) { setText(lv_obj_get_child(button, 0), text); }

void setButtonActive(lv_obj_t *button, bool active) {
  setBackground(button, active ? COLOR_GOOD : COLOR_SURFACE);
  setTextColor(button, active ? COLOR_BACKGROUND : COLOR_TEXT);
}

// Stepper

constexpr int32_t Stepper::WIDTH;
constexpr int32_t Stepper::HEIGHT;

void Stepper::create(lv_obj_t *parent, int32_t x, int32_t y, const char *caption, void (*changed)(), Format format) {
  constexpr int32_t BUTTON_WIDTH = 80;
  constexpr int32_t BUTTON_HEIGHT = 76;
  constexpr int32_t BUTTON_Y = HEIGHT - BUTTON_HEIGHT;
  m_changed = changed;
  m_format = format;
  setTextColor(createLabel(parent, FONT_SMALL, x, y, caption), COLOR_MUTED);
  m_minus = createButton(parent, x, y + BUTTON_Y, BUTTON_WIDTH, BUTTON_HEIGHT, "-", FONT_LARGE, nullptr);
  lv_obj_t *plus = createButton(parent, x + WIDTH - BUTTON_WIDTH, y + BUTTON_Y, BUTTON_WIDTH, BUTTON_HEIGHT, "+",
                                FONT_LARGE, nullptr);
  for (lv_obj_t *button : {m_minus, plus}) {
    for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED_REPEAT}) {
      lv_obj_add_event_cb(button, onEvent, code, this);
    }
  }
  m_label = createLabel(parent, FONT_MEDIUM, x + BUTTON_WIDTH, y + BUTTON_Y + 18);
  lv_obj_set_width(m_label, WIDTH - 2 * BUTTON_WIDTH);
  lv_obj_set_style_text_align(m_label, LV_TEXT_ALIGN_CENTER, 0);
}

void Stepper::set(int32_t value, int32_t min, int32_t max) {
  m_min = min;
  m_max = std::max(min, max);
  m_value = LV_CLAMP(m_min, value, m_max);
  show();
}

void Stepper::onEvent(lv_event_t *event) {
  auto *stepper = static_cast<Stepper *>(lv_event_get_user_data(event));
  const int32_t direction = lv_event_get_current_target_obj(event) == stepper->m_minus ? -1 : 1;
  switch (lv_event_get_code(event)) {
  case LV_EVENT_PRESSED:
    stepper->m_repeats = 0;
    break;
  case LV_EVENT_SHORT_CLICKED:
    stepper->change(direction);
    break;
  default:
    stepper->m_repeats++;
    stepper->change(stepper->m_repeats > 10 ? 10 * direction : direction);
    break;
  }
}

void Stepper::change(int32_t difference) {
  const int32_t value = LV_CLAMP(m_min, m_value + difference, m_max);
  if (value != m_value) {
    m_value = value;
    show();
    if (m_changed != nullptr) {
      m_changed();
    }
  }
}

void Stepper::show() {
  setText(m_label, m_format != nullptr ? m_format(m_value).c_str() : std::to_string(m_value).c_str());
}

// StitchImage

StitchImage::StitchImage(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t color)
    : m_image(lv_image_create(parent)), m_descriptor(), m_pixels(static_cast<size_t>(width * height), 0U) {
  m_descriptor.header.magic = LV_IMAGE_HEADER_MAGIC;
  m_descriptor.header.cf = LV_COLOR_FORMAT_A8;
  m_descriptor.header.w = static_cast<uint16_t>(width);
  m_descriptor.header.h = static_cast<uint16_t>(height);
  m_descriptor.header.stride = static_cast<uint16_t>(width);
  m_descriptor.data_size = static_cast<uint32_t>(m_pixels.size());
  m_descriptor.data = m_pixels.data();
  lv_image_set_src(m_image, &m_descriptor);
  lv_obj_set_pos(m_image, x, y);
  lv_obj_set_style_image_recolor(m_image, lv_color_hex(color), 0);
  lv_obj_set_style_image_recolor_opa(m_image, LV_OPA_COVER, 0);
}

StitchImage::~StitchImage() { lv_image_cache_drop(&m_descriptor); }

void StitchImage::draw(int32_t cellSize, const std::function<uint8_t(int32_t x, int32_t y)> &opacity) {
  const auto width = static_cast<int32_t>(m_descriptor.header.w);
  const auto height = static_cast<int32_t>(m_descriptor.header.h);
  for (int32_t y = 0; y < height; y += cellSize) {
    uint8_t *firstLine = &m_pixels[static_cast<size_t>(y * width)];
    for (int32_t x = 0; x < width; x += cellSize) {
      std::fill(firstLine + x, firstLine + std::min(x + cellSize, width), opacity(x / cellSize, y / cellSize));
    }
    for (int32_t line = 1; line < cellSize && y + line < height; line++) {
      std::copy(firstLine, firstLine + width, firstLine + line * width);
    }
  }
  lv_image_cache_drop(&m_descriptor);
  lv_obj_invalidate(m_image);
}

// Dialogs

lv_obj_t *createDialog(lv_obj_t *screen, int32_t width, int32_t height) {
  // Covers the whole screen, so that nothing behind it can be touched
  lv_obj_t *cover = createBox(screen, 0, 0, lv_pct(100), lv_pct(100), 0x000000U);
  lv_obj_set_style_bg_opa(cover, LV_OPA_70, 0);
  lv_obj_set_clickable(cover, true);
  lv_obj_t *dialog = createBox(cover, 0, 0, width, height, COLOR_BACKGROUND);
  lv_obj_set_style_radius(dialog, 16, 0);
  lv_obj_set_style_border_width(dialog, 2, 0);
  lv_obj_set_style_border_color(dialog, lv_color_hex(COLOR_NEEDLE_IDLE), 0);
  lv_obj_center(dialog);
  return dialog;
}

void closeDialog(lv_obj_t *dialog) {
  // Mostly called by a button of the dialog, which cannot delete itself
  lv_obj_t *cover = lv_obj_get_parent(dialog);
  lv_obj_set_hidden(cover, true);
  lv_obj_delete_async(cover);
}

lv_obj_t *showQuestion(lv_obj_t *screen, const char *text, const char *cancel, const char *confirm,
                       void (*confirmed)()) {
  constexpr int32_t WIDTH = 960;
  constexpr int32_t HEIGHT = 300;
  constexpr int32_t BUTTON_WIDTH = 400;
  lv_obj_t *dialog = createDialog(screen, WIDTH, HEIGHT);
  lv_obj_t *label = createLabel(dialog, FONT_MEDIUM, MARGIN, 40, text);
  lv_obj_set_width(label, WIDTH - 2 * MARGIN);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  const auto close = [](lv_event_t *event) {
    closeDialog(lv_obj_get_parent(lv_event_get_current_target_obj(event)));
  };
  if (cancel != nullptr) {
    createButton(dialog, MARGIN, HEIGHT - 124, BUTTON_WIDTH, 88, cancel, FONT_MEDIUM, close);
  }
  lv_obj_t *button =
      createButton(dialog, WIDTH - MARGIN - BUTTON_WIDTH, HEIGHT - 124, BUTTON_WIDTH, 88, confirm, FONT_MEDIUM, close);
  if (confirmed != nullptr) {
    lv_obj_add_event_cb(
        button, [](lv_event_t *event) { reinterpret_cast<void (*)()>(lv_event_get_user_data(event))(); },
        LV_EVENT_CLICKED, reinterpret_cast<void *>(confirmed));
  }
  return dialog;
}

#endif // ARDUINO_AYAB_ESP32P4
