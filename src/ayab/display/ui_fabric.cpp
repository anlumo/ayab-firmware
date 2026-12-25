/*!
 * \file ui_fabric.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "ui_fabric.h"

#include <algorithm>
#include <memory>

#include "../patterns/fabric.h"
#include "../patterns/texture.h"
#include "ui.h"
#include "ui_widgets.h"

constexpr int32_t FABRIC_HEIGHT = UI_HEIGHT;

static const uint32_t YARNS[] = {
    0xF4EFE4U, // natural white
    0xB0B5B9U, // gray
    0x26272AU, // black
    0x7A4B2EU, // brown
    0xC4262EU, // red
    0xE8772EU, // orange
    0xF2C12EU, // yellow
    0xE88FA8U, // pink
    0x7B4B94U, // purple
    0x3F8F4FU, // green
    0x7DB7DEU, // light blue
    0x1F3A70U, // dark blue
};
constexpr int32_t NUM_YARNS = sizeof(YARNS) / sizeof(YARNS[0]);

// Plain knitting has about 5 stitches in the width of 7 rows
struct Zoom {
  int32_t width;
  int32_t height;
};
static const Zoom ZOOMS[] = {{14, 10}, {28, 20}, {7, 5}};
constexpr size_t NUM_ZOOMS = sizeof(ZOOMS) / sizeof(ZOOMS[0]);

static PatternStore *s_store = nullptr;
static void (*s_back)() = nullptr;
static lv_obj_t *s_screen;
static lv_obj_t *s_image;
static lv_image_dsc_t s_descriptor = {};
static std::vector<uint16_t> s_pixels;
static lv_obj_t *s_side;
static lv_obj_t *s_yarnLabels[2];
static lv_obj_t *s_yarnButtons[2][NUM_YARNS];

static std::unique_ptr<Fabric> s_fabric;
static size_t s_zoom = 0U;
static int32_t s_left = 0;
static int32_t s_bottom = 0;
static YarnColors s_yarns = {YARNS[0], YARNS[NUM_YARNS - 1]};
static YarnColors s_savedYarns;

static lv_point_t s_dragStart;
static int32_t s_dragLeft;
static int32_t s_dragBottom;

static void drawFabric() {
  const Zoom &zoom = ZOOMS[s_zoom];
  s_fabric->draw({zoom.width, zoom.height, s_left, s_bottom, s_yarns, COLOR_BACKGROUND}, s_pixels.data(), FABRIC_WIDTH,
                 FABRIC_HEIGHT);
  lv_image_cache_drop(&s_descriptor);
  lv_obj_invalidate(s_image);
}

/// A small piece is in the center, a large one always fills the image
static int32_t limitPosition(int32_t position, int32_t size, int32_t visible) {
  return size <= visible ? (size - visible) / 2 : LV_CLAMP(0, position, size - visible);
}

static void setPosition(int32_t left, int32_t bottom) {
  s_left = limitPosition(left, s_fabric->width(ZOOMS[s_zoom].width), FABRIC_WIDTH);
  s_bottom = limitPosition(bottom, s_fabric->height(ZOOMS[s_zoom].height), FABRIC_HEIGHT);
}

static void onDrag(lv_event_t *event) {
  lv_point_t point;
  lv_indev_get_point(lv_indev_active(), &point);
  if (lv_event_get_code(event) == LV_EVENT_PRESSED) {
    s_dragStart = point;
    s_dragLeft = s_left;
    s_dragBottom = s_bottom;
    return;
  }
  const int32_t left = s_left;
  const int32_t bottom = s_bottom;
  setPosition(s_dragLeft - (point.x - s_dragStart.x), s_dragBottom + (point.y - s_dragStart.y));
  if (s_left != left || s_bottom != bottom) {
    drawFabric();
  }
}

static void onZoom(lv_event_t *) {
  const Zoom before = ZOOMS[s_zoom];
  s_zoom = (s_zoom + 1U) % NUM_ZOOMS;
  const Zoom &after = ZOOMS[s_zoom];
  // The same stitch stays in the center
  setPosition((s_left + FABRIC_WIDTH / 2) * after.width / before.width - FABRIC_WIDTH / 2,
              (s_bottom + FABRIC_HEIGHT / 2) * after.height / before.height - FABRIC_HEIGHT / 2);
  drawFabric();
}

static void updateYarnButtons() {
  for (int32_t i = 0; i < NUM_YARNS; i++) {
    lv_obj_set_style_outline_width(s_yarnButtons[0][i], YARNS[i] == s_yarns.background ? 3 : 0, 0);
    lv_obj_set_style_outline_width(s_yarnButtons[1][i], YARNS[i] == s_yarns.pattern ? 3 : 0, 0);
  }
}

static void onYarn(lv_event_t *event) {
  const auto number = static_cast<int32_t>(reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
  (number < NUM_YARNS ? s_yarns.background : s_yarns.pattern) = YARNS[number % NUM_YARNS];
  updateYarnButtons();
  drawFabric();
}

static void onBack(lv_event_t *) {
  // The flash memory is only written if it is necessary
  if (s_yarns.background != s_savedYarns.background || s_yarns.pattern != s_savedYarns.pattern) {
    s_store->saveYarns(s_yarns);
    s_savedYarns = s_yarns;
  }
  s_back();
}

static void createYarnButtons(int32_t yarn) {
  s_yarnLabels[yarn] = createLabel(s_screen, FONT_SMALL, YARN_X, YARN_Y[yarn] - 38, "Yarn B");
  for (int32_t i = 0; i < NUM_YARNS; i++) {
    lv_obj_t *button = createButton(s_screen, YARN_X + i % YARN_COLUMNS * (YARN_BUTTON_WIDTH + YARN_GAP),
                                    YARN_Y[yarn] + i / YARN_COLUMNS * (YARN_BUTTON_HEIGHT + YARN_GAP),
                                    YARN_BUTTON_WIDTH, YARN_BUTTON_HEIGHT, "", FONT_SMALL, onYarn,
                                    reinterpret_cast<void *>(static_cast<intptr_t>(yarn * NUM_YARNS + i)));
    setBackground(button, YARNS[i]);
    // Black is almost the same as the background of the screen
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_border_color(button, lv_color_hex(COLOR_NEEDLE_IDLE), 0);
    lv_obj_set_style_outline_pad(button, 2, 0);
    lv_obj_set_style_outline_color(button, lv_color_hex(COLOR_TEXT), 0);
    s_yarnButtons[yarn][i] = button;
  }
}

void fabricCreate(PatternStore *store, void (*back)()) {
  s_store = store;
  s_back = back;
  s_store->loadYarns(&s_yarns);
  s_savedYarns = s_yarns;

  s_screen = createScreen();
  s_pixels.resize(static_cast<size_t>(FABRIC_WIDTH * FABRIC_HEIGHT));
  s_descriptor.header.magic = LV_IMAGE_HEADER_MAGIC;
  s_descriptor.header.cf = LV_COLOR_FORMAT_RGB565;
  s_descriptor.header.w = FABRIC_WIDTH;
  s_descriptor.header.h = FABRIC_HEIGHT;
  s_descriptor.header.stride = FABRIC_WIDTH * sizeof(uint16_t);
  s_descriptor.data_size = static_cast<uint32_t>(s_pixels.size() * sizeof(uint16_t));
  s_descriptor.data = reinterpret_cast<const uint8_t *>(s_pixels.data());
  s_image = lv_image_create(s_screen);
  lv_image_set_src(s_image, &s_descriptor);
  lv_obj_set_pos(s_image, 0, 0);
  lv_obj_set_clickable(s_image, true);
  for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING}) {
    lv_obj_add_event_cb(s_image, onDrag, code, nullptr);
  }

  createYarnButtons(0);
  createYarnButtons(1);
  constexpr int32_t PANEL_WIDTH = YARN_COLUMNS * (YARN_BUTTON_WIDTH + YARN_GAP) - YARN_GAP;
  s_side = createLabel(s_screen, FONT_SMALL, YARN_X + PANEL_WIDTH / 2, YARN_Y[0] - 38);
  lv_obj_set_width(s_side, PANEL_WIDTH / 2);
  lv_obj_set_style_text_align(s_side, LV_TEXT_ALIGN_RIGHT, 0);
  setTextColor(s_side, COLOR_MUTED);

  constexpr int32_t BUTTON_WIDTH = (PANEL_WIDTH - YARN_GAP) / 2;
  createButton(s_screen, YARN_X, 380, BUTTON_WIDTH, 84, "Zoom", FONT_MEDIUM, onZoom);
  createButton(s_screen, YARN_X + BUTTON_WIDTH + YARN_GAP, 380, BUTTON_WIDTH, 84, "Back", FONT_MEDIUM, onBack);
}

lv_obj_t *fabricOpen(const KnitRequest &request, Technique technique) {
  // The side that is usually worn
  const bool twoColors = technique == Technique::twoColors;
  if (twoColors) {
    s_fabric.reset(new ColorFabric(request));
  } else {
    s_fabric.reset(new TextureFabric(request, technique));
  }
  setText(s_side, twoColors ? "Knit side" : "Purl side");
  setText(s_yarnLabels[0], twoColors ? "Yarn A" : "Yarn");
  setVisible(s_yarnLabels[1], twoColors);
  for (lv_obj_t *button : s_yarnButtons[1]) {
    setVisible(button, twoColors);
  }
  s_zoom = twoColors ? 0U : 1U; // the texture needs larger stitches
  setPosition((s_fabric->width(ZOOMS[s_zoom].width) - FABRIC_WIDTH) / 2, 0); // the first row
  updateYarnButtons();
  drawFabric();
  return s_screen;
}

#endif // ARDUINO_AYAB_ESP32P4
