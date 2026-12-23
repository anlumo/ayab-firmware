/*!
 * \file test_display_ui.cpp
 * \brief Tests of the display screens. Saves an image of each one.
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

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include <display/ui.h>

// The same way as on the board: LVGL renders parts of the landscape layout, they
// are rotated and copied to the frame buffer of the portrait panel.
constexpr int32_t PANEL_WIDTH = UI_HEIGHT;
constexpr int32_t PANEL_HEIGHT = UI_WIDTH;
static std::vector<uint16_t> panel(PANEL_WIDTH *PANEL_HEIGHT);
static std::vector<DisplayCommand> commands;
static uint32_t now = 0U;
static lv_point_t touchPoint;
static bool touched = false;

static void run(uint32_t ms) {
  for (uint32_t end = now + ms; now < end; now += 5U) {
    lv_timer_handler();
  }
}

// The panel is turned to the left: its top left corner is at the bottom left
static int32_t panelX(int32_t, int32_t y) { return y; }
static int32_t panelY(int32_t x, int32_t) { return PANEL_HEIGHT - 1 - x; }

static uint16_t pixelAt(int32_t x, int32_t y) { return panel[panelY(x, y) * PANEL_WIDTH + panelX(x, y)]; }

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  static uint8_t rotated[UI_WIDTH * 24 * 2];
  const lv_area_t panelArea = uiRotate(display, area, pixels, rotated);
  const auto *source = reinterpret_cast<const uint16_t *>(rotated);
  for (int32_t y = panelArea.y1; y <= panelArea.y2; y++) {
    for (int32_t x = panelArea.x1; x <= panelArea.x2; x++) {
      panel.at(y * PANEL_WIDTH + x) = *source++;
    }
  }
  lv_display_flush_ready(display);
}

static void click(int32_t x, int32_t y) {
  touchPoint = {panelX(x, y), panelY(x, y)};
  touched = true;
  run(100U);
  touched = false;
  run(100U);
}

static void save(const std::string &name) {
  run(200U);
  FILE *file = fopen((name + ".ppm").c_str(), "wb");
  ASSERT_NE(file, nullptr);
  fprintf(file, "P6 %d %d 255\n", static_cast<int>(UI_WIDTH), static_cast<int>(UI_HEIGHT));
  for (int32_t i = 0; i < UI_WIDTH * UI_HEIGHT; i++) {
    const uint16_t pixel = pixelAt(i % UI_WIDTH, i / UI_WIDTH);
    const uint8_t rgb[3] = {static_cast<uint8_t>((pixel >> 11) * 255 / 31),
                            static_cast<uint8_t>(((pixel >> 5) & 63) * 255 / 63),
                            static_cast<uint8_t>((pixel & 31) * 255 / 31)};
    fwrite(rgb, 1, sizeof(rgb), file);
  }
  fclose(file);
}

static DisplayStatus job(DisplayView view, uint32_t row) {
  DisplayStatus status = {};
  status.view = view;
  status.machine = Machine_t::Kh930;
  status.numNeedles = 200U;
  status.row = row;
  status.carriage = Carriage_t::Knit;
  status.direction = Direction_t::Right;
  status.carriageNeedle = 72;
  for (int i = 40; i < 160; i++) {
    const int wave = (i + static_cast<int>(row)) % 12;
    status.needles[i] = wave < 3 || wave == 6 ? NeedleState::selected : NeedleState::idle;
  }
  return status;
}

TEST(DisplayUiTest, test_images) {
  DisplayStatus status = {};
  status.machine = Machine_t::NoMachine;
  status.carriage = Carriage_t::NoCarriage;
  uiUpdate(status);
  save("idle");
  status.error = ErrorCode::needle_value_invalid;
  uiUpdate(status);
  save("refused");

  status = job(DisplayView::findCarriage, 0U);
  for (NeedleState &needle : status.needles) {
    needle = NeedleState::unused;
  }
  status.carriage = Carriage_t::NoCarriage;
  uiUpdate(status);
  save("find_carriage");

  uiUpdate(job(DisplayView::knitting, 42U));
  save("knitting");

  status = job(DisplayView::knitting, 1287U);
  status.severalColors = true;
  status.color = 1U;
  status.direction = Direction_t::Left;
  status.carriageNeedle = 215;
  uiUpdate(status);
  save("knitting_colors");

  uiUpdate(job(DisplayView::waitingForLine, 43U));
  save("waiting_for_line");
  uiUpdate(job(DisplayView::lastPass, 120U));
  save("last_pass");
  uiUpdate(job(DisplayView::finished, 120U));
  save("finished");

  status = job(DisplayView::knitting, 7U);
  status.machine = Machine_t::Kh270;
  status.numNeedles = 112U;
  uiUpdate(status);
  save("knitting_kh270");

  status = {};
  status.view = DisplayView::test;
  status.hardware = {0x8421U, 512U, 730U, true, false, true, false, true};
  uiUpdate(status);
  save("test");
}

TEST(DisplayUiTest, test_only_changes_are_redrawn) {
  uiUpdate(job(DisplayView::knitting, 42U));
  run(200U);
  std::fill(panel.begin(), panel.end(), 0x1234U);
  uiUpdate(job(DisplayView::knitting, 42U));
  run(200U);
  EXPECT_EQ(std::count(panel.begin(), panel.end(), 0x1234U), UI_WIDTH * UI_HEIGHT);
}

static void expectCommand(int32_t x, int32_t y, DisplayAction action, uint8_t value) {
  commands.clear();
  click(x, y);
  ASSERT_EQ(commands.size(), 1U) << "at " << x << ", " << y;
  EXPECT_EQ(commands[0].action, action);
  EXPECT_EQ(commands[0].value, value);
}

TEST(DisplayUiTest, test_buttons) {
  DisplayStatus status = {};
  uiUpdate(status);
  run(100U);
  expectCommand(220, 380, DisplayAction::startTest, 0U);

  status.view = DisplayView::test;
  uiUpdate(status);
  run(100U);
  for (uint8_t i = 0U; i < 16U; i++) {
    expectCommand(98 + i * 115, 176, DisplayAction::toggleSolenoid, i);
  }
  expectCommand(150, 288, DisplayAction::allSolenoids, 1U);
  expectCommand(390, 288, DisplayAction::allSolenoids, 0U);
  expectCommand(620, 288, DisplayAction::alternate, 0U);
  expectCommand(1520, 64, DisplayAction::beep, 0U);
  expectCommand(1760, 64, DisplayAction::quitTest, 0U);
}

TEST(DisplayUiTest, test_no_buttons_while_knitting) {
  uiUpdate(job(DisplayView::knitting, 42U));
  run(100U);
  commands.clear();
  for (int32_t x = 20; x < UI_WIDTH; x += 50) {
    for (int32_t y = 20; y < UI_HEIGHT; y += 50) {
      click(x, y);
    }
  }
  EXPECT_TRUE(commands.empty());
}

int main(int argc, char *argv[]) {
  ::testing::InitGoogleTest(&argc, argv);
  lv_init();
  lv_tick_set_cb([]() { return now; });
  lv_display_t *display = lv_display_create(PANEL_WIDTH, PANEL_HEIGHT);
  lv_display_set_rotation(display, UI_ROTATION);
  alignas(64) static uint8_t buffer[UI_WIDTH * 24 * 2];
  lv_display_set_buffers(display, buffer, nullptr, sizeof(buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush);
  lv_indev_t *touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, [](lv_indev_t *, lv_indev_data_t *data) {
    data->point = touchPoint;
    data->state = touched ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  });
  uiCreate([](const DisplayCommand &command) { commands.push_back(command); });
  return RUN_ALL_TESTS();
}
