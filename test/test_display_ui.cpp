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
#include <display/ui_fabric.h>
#include <patterns/card.h>
#include <patterns/editor.h>
#include <patterns/library.h>

#include <sys/stat.h>
#include <unistd.h>

// The same way as on the board: LVGL renders parts of the landscape layout, they
// are rotated and copied to the frame buffer of the portrait panel.
constexpr int32_t PANEL_WIDTH = UI_HEIGHT;
constexpr int32_t PANEL_HEIGHT = UI_WIDTH;
static std::vector<uint16_t> panel(PANEL_WIDTH *PANEL_HEIGHT);
static std::vector<DisplayCommand> commands;
static std::vector<KnitRequest> requests;
static PatternStore *store;
static std::string directory;
static std::string cardDirectory;
static bool cardInserted = false;
static bool cardMounted = false;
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
  expectCommand(612, 380, DisplayAction::startTest, 0U);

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

// Stored patterns. The tests use the screens like a user: they look for a text and tap on it.

static void collect(lv_obj_t *obj, const std::string &text, std::vector<lv_obj_t *> *found) {
  if (lv_obj_is_hidden(obj)) {
    return;
  }
  if (lv_obj_check_type(obj, &lv_label_class) && text == lv_label_get_text(obj)) {
    found->push_back(obj);
  }
  for (uint32_t i = 0U; i < lv_obj_get_child_count(obj); i++) {
    collect(lv_obj_get_child(obj, static_cast<int32_t>(i)), text, found);
  }
}

static std::vector<lv_obj_t *> findAll(const std::string &text) {
  std::vector<lv_obj_t *> found;
  run(50U);
  collect(lv_screen_active(), text, &found);
  return found;
}

static bool isShown(const std::string &text) { return !findAll(text).empty(); }

static lv_point_t center(lv_obj_t *obj) {
  lv_area_t area;
  lv_obj_get_coords(obj, &area);
  return {(area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2};
}

static void tap(const std::string &text) {
  const std::vector<lv_obj_t *> found = findAll(text);
  ASSERT_FALSE(found.empty()) << "no text " << text;
  // The newest one, in case that there is a dialog in front of the screen
  lv_obj_scroll_to_view_recursive(found.back(), LV_ANIM_OFF);
  run(50U);
  const lv_point_t point = center(found.back());
  ASSERT_TRUE(point.x >= 0 && point.x < UI_WIDTH && point.y >= 0 && point.y < UI_HEIGHT) << text;
  click(point.x, point.y);
}

/// Tap + or - below a caption
static void step(const std::string &caption, const std::string &sign, int count = 1) {
  const std::vector<lv_obj_t *> captions = findAll(caption);
  ASSERT_EQ(captions.size(), 1U) << caption;
  lv_area_t area;
  lv_obj_get_coords(captions[0], &area);
  lv_obj_t *nearest = nullptr;
  int32_t nearestDistance = 0;
  for (lv_obj_t *button : findAll(sign)) {
    const lv_point_t point = center(button);
    const int32_t distance = LV_ABS(point.x - area.x1) + 4 * LV_ABS(point.y - area.y2);
    if (point.x >= area.x1 && point.y > area.y1 && (nearest == nullptr || distance < nearestDistance)) {
      nearest = button;
      nearestDistance = distance;
    }
  }
  ASSERT_NE(nearest, nullptr) << caption;
  const lv_point_t point = center(nearest);
  for (int i = 0; i < count; i++) {
    click(point.x, point.y);
  }
}

static void drag(lv_point_t from, lv_point_t to) {
  constexpr int32_t STEPS = 4;
  touched = true;
  for (int32_t i = 0; i <= STEPS; i++) {
    const int32_t x = from.x + (to.x - from.x) * i / STEPS;
    const int32_t y = from.y + (to.y - from.y) * i / STEPS;
    touchPoint = {panelX(x, y), panelY(x, y)};
    run(50U);
  }
  touched = false;
  run(100U);
}

/// Center of a stitch in the editor
static lv_point_t cell(int32_t x, int32_t y, int32_t size = EDITOR_CELL) {
  return {EDITOR_GRID_X + x * size + size / 2, EDITOR_GRID_Y + y * size + size / 2};
}

static Pattern libraryPattern(const std::string &name) {
  for (size_t i = 0U; i < LIBRARY_SIZE; i++) {
    if (name == LIBRARY[i].name) {
      return loadLibraryPattern(i);
    }
  }
  ADD_FAILURE() << name;
  return Pattern();
}

static int countStitches(const Pattern &pattern) {
  int count = 0;
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      count += pattern.get(x, y) ? 1 : 0;
    }
  }
  return count;
}

class PatternUiTest : public ::testing::Test {
protected:
  void SetUp() override {
    commands.clear();
    requests.clear();
    ASSERT_TRUE(store->patterns().empty());
    showIdle();
  }

  void TearDown() override {
    patternsClose();
    while (!store->patterns().empty()) {
      ASSERT_TRUE(store->remove(store->patterns()[0].id));
    }
  }

  static void showIdle() {
    uiUpdate(DisplayStatus());
    run(100U);
  }

  static DisplayStatus patternJob(DisplayView view, uint32_t row) {
    DisplayStatus status = job(view, row);
    status.patternJob = true;
    status.totalRows = 120U;
    return status;
  }

  static void openEditor(const std::string &name) {
    tap("Patterns");
    tap(name);
    tap("Edit");
  }

  // An empty pattern in the editor, 24 x 24
  static void openNew() {
    tap("Patterns");
    tap("New");
    tap("OK");
  }

  // Save it, the first time with the name that is proposed
  static const Pattern &saved() {
    tap("Save");
    if (isShown("OK")) {
      tap("OK");
    }
    static const Pattern NOTHING;
    EXPECT_FALSE(store->patterns().empty());
    return store->patterns().empty() ? NOTHING : store->patterns().back().pattern;
  }
};

TEST_F(PatternUiTest, test_library) {
  tap("Patterns");
  EXPECT_TRUE(isShown("Hearts"));
  tap("Tuck");
  EXPECT_TRUE(isShown("Honeycomb"));
  EXPECT_FALSE(isShown("Hearts"));
  tap("Slip");
  EXPECT_TRUE(isShown("Blisters"));
  tap("My patterns");
  EXPECT_FALSE(isShown("Blisters"));
  tap("Back");
  EXPECT_TRUE(isShown("Hardware test"));
}

TEST_F(PatternUiTest, test_knit_a_ready_made_pattern) {
  tap("Patterns");
  tap("Hearts");
  tap("Knit");
  ASSERT_EQ(requests.size(), 1U);
  EXPECT_TRUE(requests[0].pattern == libraryPattern("Hearts"));
  EXPECT_EQ(checkSettings(requests[0].settings), ErrorCode::success);
  EXPECT_TRUE(requests[0].settings.repeatAcross);
  EXPECT_EQ(requests[0].settings.startRow, 0U);
  EXPECT_EQ(requests[0].settings.rows % 12U, 0U); // whole repeats
  EXPECT_STREQ(patternsJobName(), "Hearts");
  showIdle();
  EXPECT_TRUE(isShown("Hardware test")); // the main screen
}

TEST_F(PatternUiTest, test_settings_are_used_and_kept) {
  tap("Patterns");
  tap("Hearts");
  tap("Knit");
  showIdle();
  const JobSettings before = requests.at(0).settings;

  tap("Patterns");
  tap("Check");
  step("From needle", "+", 2);
  step("To needle", "-", 3);
  step("Rows", "+", 1);
  step("Start at row", "+", 4);
  tap("Repeat across");
  tap("Image: purl side");
  tap("Knit");
  showIdle();
  const JobSettings after = requests.at(1).settings;
  EXPECT_EQ(after.machine, before.machine);
  EXPECT_EQ(after.firstNeedle, before.firstNeedle + 2U);
  EXPECT_EQ(after.lastNeedle, before.lastNeedle - 3U);
  EXPECT_EQ(after.rows % 4U, 1U);
  EXPECT_EQ(after.startRow, 4U);
  EXPECT_FALSE(after.repeatAcross);
  EXPECT_TRUE(after.mirrored);

  // The rows belong to the piece, everything else to the machine
  tap("Patterns");
  tap("Check");
  tap("Knit");
  const JobSettings next = requests.at(2).settings;
  EXPECT_EQ(next.firstNeedle, after.firstNeedle);
  EXPECT_TRUE(next.mirrored);
  EXPECT_EQ(next.startRow, 0U);
  EXPECT_EQ(next.rows % 4U, 0U);
  JobSettings loaded = {};
  EXPECT_TRUE(PatternStore(directory).loadSettings(&loaded));
  EXPECT_EQ(loaded.firstNeedle, after.firstNeedle);
  EXPECT_FALSE(loaded.repeatAcross);

  showIdle();
  tap("Patterns");
  tap("Check");
  tap("Once in the center");
  tap("Image: knit side");
  tap("Knit");
}

TEST_F(PatternUiTest, test_all_machines) {
  tap("Patterns");
  tap("Hearts");
  for (const char *machine : {"KH910/950", "KH900/930/940/965", "KH270", "KH910/950"}) {
    ASSERT_TRUE(isShown(machine));
    tap("Knit");
    showIdle();
    EXPECT_EQ(checkSettings(requests.back().settings), ErrorCode::success) << machine;
    tap("Patterns");
    tap("Hearts");
    if (requests.size() < 4U) {
      tap(machine);
    }
  }
  EXPECT_EQ(requests.at(0).settings.machine, Machine_t::Kh910);
  EXPECT_EQ(requests.at(1).settings.machine, Machine_t::Kh930);
  EXPECT_EQ(requests.at(2).settings.machine, Machine_t::Kh270);
  // The needles are the same ones, counted from the center
  EXPECT_EQ(100U - requests.at(1).settings.firstNeedle, 56U - requests.at(2).settings.firstNeedle);
  EXPECT_EQ(requests.at(3).settings.firstNeedle, requests.at(0).settings.firstNeedle);
  EXPECT_EQ(requests.at(3).settings.lastNeedle, requests.at(0).settings.lastNeedle);
}

TEST_F(PatternUiTest, test_machine_with_fewer_needles) {
  tap("Patterns");
  tap("Hearts");
  tap("KH910/950");
  step("From needle", "-", 20);
  tap("KH900/930/940/965");
  tap("Knit");
  EXPECT_EQ(requests.at(0).settings.firstNeedle, 0U);
  EXPECT_EQ(checkSettings(requests.at(0).settings), ErrorCode::success);
  showIdle();
  tap("Patterns");
  tap("Hearts");
  tap("KH270");
  step("From needle", "+", 6);
  tap("Knit");
}

TEST_F(PatternUiTest, test_holding_a_button_is_faster) {
  tap("Patterns");
  tap("Hearts"); // 108 rows
  const std::vector<lv_obj_t *> plus = findAll("+");
  const lv_point_t rows = center(plus.at(2));
  drag(rows, rows);
  tap("Knit");
  const uint32_t before = requests.at(0).settings.rows;
  showIdle();
  tap("Patterns");
  tap("Hearts");
  touchPoint = {panelX(rows.x, rows.y), panelY(rows.x, rows.y)};
  touched = true;
  run(3000U);
  touched = false;
  run(100U);
  tap("Knit");
  EXPECT_GT(requests.at(1).settings.rows, before + 100U);
}

TEST_F(PatternUiTest, test_edit_a_ready_made_pattern) {
  openEditor("Hearts");
  click(cell(0, 0).x, cell(0, 0).y);
  tap("Save");
  EXPECT_TRUE(store->patterns().empty()); // asks for the name first
  tap("OK");
  ASSERT_EQ(store->patterns().size(), 1U);
  EXPECT_EQ(store->patterns()[0].name, "Hearts 2");
  EXPECT_NE(countStitches(store->patterns()[0].pattern), countStitches(libraryPattern("Hearts")));
  tap("Back");
  EXPECT_TRUE(isShown("Hearts 2"));
  tap("Back"); // to the own patterns, not to the ready-made ones
  EXPECT_FALSE(isShown("Hearts"));
  tap("Hearts 2");
  tap("Knit");
  EXPECT_TRUE(requests.at(0).pattern == store->patterns()[0].pattern);
  showIdle();
  tap("Patterns"); // opens the own patterns, if there are any
  EXPECT_TRUE(isShown("Hearts 2"));
  EXPECT_FALSE(isShown("Hearts"));
}

TEST_F(PatternUiTest, test_name) {
  openEditor("Hearts");
  tap("Save");
  click(200, 150); // a letter of the keyboard
  tap("OK");
  ASSERT_EQ(store->patterns().size(), 1U);
  EXPECT_EQ(store->patterns()[0].name.size(), std::string("Hearts 2").size() + 1U);
  tap("Save as");
  tap("Cancel");
  EXPECT_EQ(store->patterns().size(), 1U);
  tap("Save as");
  tap("OK");
  EXPECT_EQ(store->patterns().size(), 2U);
}

TEST_F(PatternUiTest, test_draw) {
  openNew();
  EXPECT_TRUE(saved() == Pattern(24U, 24U));
  // The first rows are visible: the grid shows 10 of 24
  click(cell(2, 9).x, cell(2, 9).y);
  Pattern expected(24U, 24U);
  expected.set(2U, 23U, true);
  EXPECT_TRUE(saved() == expected);
  drag(cell(5, 8), cell(9, 8));
  for (uint16_t x = 5U; x <= 9U; x++) {
    expected.set(x, 22U, true);
  }
  EXPECT_TRUE(saved() == expected);
  tap("Undo");
  tap("Undo");
  EXPECT_TRUE(saved() == Pattern(24U, 24U));
  tap("Redo");
  tap("Redo");
  EXPECT_TRUE(saved() == expected);
  EXPECT_EQ(store->patterns().size(), 1U);
}

TEST_F(PatternUiTest, test_repeats_beside_the_pattern_cannot_be_changed) {
  openEditor("Check"); // 4 x 4
  click(cell(4, 0).x, cell(4, 0).y);
  click(cell(0, 4).x, cell(0, 4).y);
  EXPECT_TRUE(saved() == libraryPattern("Check"));
}

TEST_F(PatternUiTest, test_change_the_whole_pattern) {
  openEditor("Fir trees");
  const Pattern original = libraryPattern("Fir trees");
  tap("Mirror");
  EXPECT_TRUE(saved() == mirrored(original));
  tap("Undo");
  tap("Flip");
  EXPECT_TRUE(saved() == flipped(original));
  tap("Undo");
  tap("Invert");
  EXPECT_TRUE(saved() == inverted(original));
  tap("Undo");
  tap("Clear");
  EXPECT_TRUE(saved() == Pattern(12U, 12U));
  tap("Undo");
  tap("Move");
  drag(cell(2, 2), cell(5, 1));
  EXPECT_TRUE(saved() == shifted(original, 3, -1));
  tap("Undo");
  EXPECT_TRUE(saved() == original);
  tap("Move"); // off again
  click(cell(0, 0).x, cell(0, 0).y);
  EXPECT_EQ(LV_ABS(countStitches(saved()) - countStitches(original)), 1);
}

TEST_F(PatternUiTest, test_size) {
  openEditor("Check");
  tap("Size");
  step("Stitches", "+", 2);
  step("Rows", "-");
  tap("OK");
  EXPECT_TRUE(saved() == resized(libraryPattern("Check"), 6U, 3U, Fill::repeat));
  tap("Undo");
  tap("Size");
  step("Stitches", "+", 2);
  tap("Repeated");
  tap("OK");
  EXPECT_TRUE(saved() == resized(libraryPattern("Check"), 6U, 4U, Fill::empty));
  tap("Size");
  tap("Cancel");
  EXPECT_EQ(store->patterns()[0].pattern.width(), 6U);
}

TEST_F(PatternUiTest, test_zoom) {
  openNew();
  tap("Zoom");
  click(cell(23, 19, EDITOR_CELL / 2).x, cell(23, 19, EDITOR_CELL / 2).y);
  Pattern expected(24U, 24U);
  expected.set(23U, 23U, true);
  EXPECT_TRUE(saved() == expected);
}

TEST_F(PatternUiTest, test_scroll_with_the_overview) {
  store->save({0U, "Large", Technique::twoColors, Pattern(60U, 90U)});
  tap("Patterns");
  tap("Large");
  tap("Edit");
  for (int i = 0; i < 5; i++) {
    click(EDITOR_OVERVIEW_X + 59 * 3, 3); // it moves with the visible part
  }
  click(cell(0, 0).x, cell(0, 0).y);
  Pattern expected(60U, 90U);
  expected.set(30U, 0U, true);
  EXPECT_TRUE(saved() == expected);
}

TEST_F(PatternUiTest, test_unsaved_changes) {
  openEditor("Hearts");
  tap("Back"); // nothing to lose
  tap("Edit");
  tap("Invert");
  tap("Back");
  tap("Keep editing");
  tap("Back");
  tap("Discard");
  EXPECT_TRUE(store->patterns().empty());
  tap("Knit");
  EXPECT_TRUE(requests.at(0).pattern == libraryPattern("Hearts"));
}

TEST_F(PatternUiTest, test_new_pattern_without_saving) {
  openNew();
  tap("Back");
  EXPECT_TRUE(isShown("My patterns")); // the list
  EXPECT_TRUE(store->patterns().empty());
}

TEST_F(PatternUiTest, test_delete_and_rename) {
  tap("Patterns");
  tap("Hearts");
  EXPECT_FALSE(isShown("Delete"));
  EXPECT_FALSE(isShown("Rename"));
  tap("Back");
  store->save({0U, "Mine", Technique::twoColors, Pattern(6U, 6U)});
  tap("My patterns");
  tap("Mine");
  tap("Rename");
  click(200, 150);
  tap("OK");
  EXPECT_NE(store->patterns().at(0).name, "Mine");
  EXPECT_TRUE(isShown(store->patterns().at(0).name));
  tap("Delete");
  tap("Cancel");
  EXPECT_EQ(store->patterns().size(), 1U);
  tap("Delete");
  tap("Delete");
  EXPECT_TRUE(store->patterns().empty());
  EXPECT_TRUE(isShown("New"));
}

TEST_F(PatternUiTest, test_technique) {
  store->save({0U, "Mine", Technique::twoColors, Pattern(6U, 6U)});
  tap("Patterns");
  tap("Mine");
  tap("Two colors");
  EXPECT_EQ(store->patterns()[0].technique, Technique::tuck);
  tap("Tuck");
  EXPECT_EQ(store->patterns()[0].technique, Technique::slip);
  tap("Slip");
  EXPECT_EQ(store->patterns()[0].technique, Technique::twoColors);
}

TEST_F(PatternUiTest, test_the_pc_interrupts_the_editor) {
  openNew();
  click(cell(0, 0).x, cell(0, 0).y);
  tap("Size"); // even with a dialog
  uiUpdate(job(DisplayView::knitting, 42U));
  EXPECT_TRUE(isShown("Knitting"));
  EXPECT_FALSE(isShown("Stop")); // the PC is in control
  uiUpdate(job(DisplayView::finished, 42U));
  tap("Cancel");
  EXPECT_EQ(countStitches(saved()), 1);
}

TEST_F(PatternUiTest, test_stop_and_continue) {
  tap("Patterns");
  tap("Hearts");
  tap("Knit");
  uiUpdate(patternJob(DisplayView::knitting, 43U));
  EXPECT_TRUE(isShown("Hearts"));
  EXPECT_TRUE(isShown("of 120"));
  tap("Stop");
  tap("Keep knitting");
  EXPECT_TRUE(commands.empty());
  tap("Stop");
  uiUpdate(patternJob(DisplayView::knitting, 44U)); // the carriage is still moving
  tap("Stop knitting");
  ASSERT_EQ(commands.size(), 1U);
  EXPECT_EQ(commands[0].action, DisplayAction::stopPattern);
  showIdle();
  tap("Knit");
  EXPECT_TRUE(requests.at(1).pattern == requests.at(0).pattern);
  EXPECT_EQ(requests.at(1).settings.startRow, 43U);
}

TEST_F(PatternUiTest, test_ribber) {
  tap("Patterns");
  tap("Hearts");
  EXPECT_FALSE(isShown("With ribber"));
  tap("Single bed");
  tap("Knit");
  EXPECT_TRUE(requests.at(0).settings.ribber);
  showIdle();

  // It is kept for the next pattern, but only two colors need it
  tap("Patterns");
  tap("Tuck");
  tap("Honeycomb");
  EXPECT_FALSE(isShown("With ribber"));
  EXPECT_FALSE(isShown("Single bed"));
  tap("Knit");
  EXPECT_FALSE(requests.at(1).settings.ribber);
  showIdle();
  JobSettings loaded = {};
  EXPECT_TRUE(PatternStore(directory).loadSettings(&loaded));
  EXPECT_TRUE(loaded.ribber);

  tap("Patterns");
  tap("Hearts");
  tap("With ribber");
  tap("Knit");
  EXPECT_FALSE(requests.at(2).settings.ribber);
}

TEST_F(PatternUiTest, test_no_floats_with_the_ribber) {
  Pattern pattern(20U, 1U);
  pattern.set(0U, 0U, true);
  store->save({0U, "Mine", Technique::twoColors, pattern});
  tap("Patterns");
  tap("Mine");
  EXPECT_TRUE(isShown("Floats up to 19 stitches."));
  tap("Single bed");
  EXPECT_FALSE(isShown("Floats up to 19 stitches."));
  tap("Edit");
  EXPECT_TRUE(isShown("20 x 1"));
  tap("Back");
  tap("With ribber");
  EXPECT_TRUE(isShown("Floats up to 19 stitches."));
}

static DisplayStatus ribberJob(DisplayView view, uint32_t row, bool secondPass) {
  DisplayStatus status = job(view, row);
  status.patternJob = true;
  status.totalRows = 120U;
  status.ribber = true;
  status.severalColors = true;
  status.secondPass = secondPass;
  status.color = 1U;
  return status;
}

TEST_F(PatternUiTest, test_yarn) {
  DisplayStatus status = ribberJob(DisplayView::knitting, 42U, false);
  status.yarnChange = true;
  uiUpdate(status);
  EXPECT_TRUE(isShown("Change to yarn B"));
  EXPECT_FALSE(isShown("Knitting"));
  EXPECT_TRUE(isShown("of 120"));
  status.yarnChange = false;
  uiUpdate(status);
  EXPECT_TRUE(isShown("Knitting"));
  EXPECT_TRUE(isShown("Yarn B"));
  EXPECT_TRUE(isShown("Row"));
  status.view = DisplayView::lastPass;
  status.yarnChange = true;
  status.color = 0U;
  uiUpdate(status);
  EXPECT_TRUE(isShown("Change to yarn A"));

  status = job(DisplayView::knitting, 42U); // of the PC
  uiUpdate(status);
  EXPECT_FALSE(isShown("Yarn A"));
  status.severalColors = true;
  uiUpdate(status);
  EXPECT_TRUE(isShown("Yarn A"));
  EXPECT_TRUE(isShown("Pass"));
  status.yarnChange = true;
  uiUpdate(status);
  EXPECT_TRUE(isShown("Change to yarn A"));
}

static void collectLabels(lv_obj_t *obj, std::vector<lv_obj_t *> *found) {
  if (lv_obj_is_hidden(obj)) {
    return;
  }
  if (lv_obj_check_type(obj, &lv_label_class)) {
    found->push_back(obj);
  }
  for (uint32_t i = 0U; i < lv_obj_get_child_count(obj); i++) {
    collectLabels(lv_obj_get_child(obj, static_cast<int32_t>(i)), found);
  }
}

/// Text on the active screen that has only one word in its last line
static std::string singleWord() {
  run(50U);
  std::vector<lv_obj_t *> labels;
  collectLabels(lv_screen_active(), &labels);
  for (lv_obj_t *label : labels) {
    const std::string text = lv_label_get_text(label);
    const size_t last = text.rfind(' ');
    if (last == std::string::npos || last == 0U) {
      continue;
    }
    lv_point_t before;
    lv_point_t after;
    lv_label_get_letter_pos(label, static_cast<uint32_t>(last - 1U), &before);
    lv_label_get_letter_pos(label, static_cast<uint32_t>(last + 1U), &after);
    if (before.y != after.y) {
      return text;
    }
  }
  return "";
}

TEST_F(PatternUiTest, test_no_single_word_in_the_last_line) {
  for (DisplayView view : {DisplayView::idle, DisplayView::findCarriage, DisplayView::ready, DisplayView::knitting,
                           DisplayView::waitingForLine, DisplayView::lastPass, DisplayView::finished, DisplayView::error}) {
    const uint32_t row = view == DisplayView::findCarriage || view == DisplayView::ready ? 0U : 42U;
    for (Err_t error : {ErrorCode::success, ErrorCode::checksum_error, ErrorCode::needle_value_invalid,
                        ErrorCode::no_machine_type, ErrorCode::wrong_machine_state}) {
      for (bool severalColors : {false, true}) {
        DisplayStatus status = job(view, row);
        status.error = error;
        status.severalColors = severalColors;
        uiUpdate(status);
        EXPECT_EQ(singleWord(), "");
        status.patternJob = true;
        status.totalRows = 120U;
        uiUpdate(status);
        EXPECT_EQ(singleWord(), "");
      }
    }
    for (bool secondPass : {false, true}) {
      uiUpdate(ribberJob(view, row, secondPass));
      EXPECT_EQ(singleWord(), "");
    }
  }
}

TEST_F(PatternUiTest, test_keyboard_is_dark) {
  openEditor("Hearts");
  tap("Save");
  run(200U);
  int light = 0;
  int total = 0;
  for (int32_t y = 116; y < UI_HEIGHT - 4; y++) {
    for (int32_t x = 4; x < UI_WIDTH - 4; x++) {
      total++;
      light += ((pixelAt(x, y) >> 5) & 63) > 40 ? 1 : 0;
    }
  }
  EXPECT_LT(light, total / 20); // only the letters
  EXPECT_GT(light, total / 200);

  // The special keys also show that they are pressed
  constexpr int32_t KEY_X = 30;
  constexpr int32_t KEY_Y = 320;
  const uint16_t released = pixelAt(KEY_X, KEY_Y);
  touchPoint = {panelX(KEY_X, KEY_Y), panelY(KEY_X, KEY_Y)};
  touched = true;
  run(200U);
  EXPECT_NE(pixelAt(KEY_X, KEY_Y), released);
  touched = false;
  run(200U);
  EXPECT_EQ(pixelAt(KEY_X, KEY_Y), released);
  tap("Cancel");
}

TEST_F(PatternUiTest, test_side_where_the_job_starts) {
  uiUpdate(ribberJob(DisplayView::findCarriage, 0U, false));
  EXPECT_TRUE(isShown("Start at the left side with yarn B, outside the turn mark."));
  uiUpdate(ribberJob(DisplayView::findCarriage, 0U, true));
  EXPECT_TRUE(isShown("Start at the right side with yarn B, outside the turn mark."));
}

TEST_F(PatternUiTest, test_continue_with_the_second_color) {
  tap("Patterns");
  tap("Hearts");
  tap("Single bed");
  tap("Knit");
  EXPECT_FALSE(requests.at(0).settings.secondPass);
  uiUpdate(ribberJob(DisplayView::knitting, 43U, true));
  tap("Stop");
  tap("Stop knitting");
  showIdle();
  EXPECT_TRUE(isShown("Continue at the right side with yarn A."));
  tap("Knit");
  EXPECT_EQ(requests.at(1).settings.startRow, 42U);
  EXPECT_TRUE(requests.at(1).settings.secondPass);

  // Any other row starts with its first color
  uiUpdate(ribberJob(DisplayView::knitting, 43U, true));
  tap("Stop");
  tap("Stop knitting");
  showIdle();
  step("Start at row", "+");
  tap("Knit");
  EXPECT_EQ(requests.at(2).settings.startRow, 43U);
  EXPECT_FALSE(requests.at(2).settings.secondPass);

  uiUpdate(ribberJob(DisplayView::knitting, 43U, true));
  tap("Stop");
  tap("Stop knitting");
  showIdle();
  tap("With ribber");
  tap("Knit");
  EXPECT_FALSE(requests.at(3).settings.secondPass);
}

TEST_F(PatternUiTest, test_stop_dialog_closes_at_the_end) {
  uiUpdate(patternJob(DisplayView::lastPass, 120U));
  tap("Stop");
  EXPECT_TRUE(isShown("Keep knitting"));
  uiUpdate(patternJob(DisplayView::finished, 120U));
  EXPECT_FALSE(isShown("Keep knitting"));
  EXPECT_FALSE(isShown("Stop"));
  EXPECT_TRUE(isShown("Patterns"));
}

TEST_F(PatternUiTest, test_saving_fails) {
  openNew();
  click(cell(0, 0).x, cell(0, 0).y);
  ASSERT_EQ(chmod(directory.c_str(), 0500), 0);
  tap("Save");
  tap("OK");
  ASSERT_EQ(chmod(directory.c_str(), 0700), 0);
  EXPECT_TRUE(isShown("The pattern could not be saved."));
  tap("OK");
  EXPECT_EQ(countStitches(saved()), 1); // the changes are still there
}

// Preview of the knitted piece

/// Part of the fabric with mostly this color, in percent
static int fabricShare(bool (*isColor)(int red, int green, int blue)) {
  run(100U);
  int count = 0;
  for (int32_t y = 0; y < UI_HEIGHT; y++) {
    for (int32_t x = 0; x < FABRIC_WIDTH; x++) {
      const uint16_t pixel = pixelAt(x, y);
      count += isColor((pixel >> 11) * 2, (pixel >> 5) & 63, (pixel & 31) * 2) ? 1 : 0;
    }
  }
  return count * 100 / (UI_HEIGHT * FABRIC_WIDTH);
}

static bool isRed(int red, int green, int blue) { return red > 2 * green && red > 2 * blue; }
static bool isYellow(int red, int green, int blue) { return red > 2 * blue && green > 2 * blue; }

static void chooseYarn(int yarn, int color) {
  click(YARN_X + color % YARN_COLUMNS * (YARN_BUTTON_WIDTH + YARN_GAP) + YARN_BUTTON_WIDTH / 2,
        YARN_Y[yarn] + color / YARN_COLUMNS * (YARN_BUTTON_HEIGHT + YARN_GAP) + YARN_BUTTON_HEIGHT / 2);
}

constexpr int RED = 4;
constexpr int YELLOW = 6;

static std::vector<uint16_t> pixelsAround(int32_t x, int32_t y) {
  std::vector<uint16_t> pixels;
  for (int32_t i = 0; i < 40 * 40; i++) {
    pixels.push_back(pixelAt(x + i % 40, y + i / 40));
  }
  return pixels;
}

TEST_F(PatternUiTest, test_yarns_of_the_preview) {
  tap("Patterns");
  tap("Check"); // half of the stitches are drawn
  tap("Show knitted");
  EXPECT_TRUE(isShown("Knit side"));
  EXPECT_EQ(fabricShare(isRed), 0);
  chooseYarn(0, RED);
  chooseYarn(1, YELLOW);
  EXPECT_NEAR(fabricShare(isRed), 50, 5);
  EXPECT_NEAR(fabricShare(isYellow), 50, 5);
  tap("Back");
  EXPECT_TRUE(isShown("Repeat across") || isShown("Once in the center"));

  // They are kept
  tap("Show knitted");
  EXPECT_NEAR(fabricShare(isRed), 50, 5);
  chooseYarn(0, YELLOW);
  EXPECT_EQ(fabricShare(isRed), 0);
  tap("Back");
  YarnColors yarns = {};
  EXPECT_TRUE(PatternStore(directory).loadYarns(&yarns));
  EXPECT_EQ(yarns.background, yarns.pattern);
  tap("Show knitted");
  chooseYarn(0, 0); // like before
  chooseYarn(1, 11);
  tap("Back");
}

TEST_F(PatternUiTest, test_move_and_zoom_the_preview) {
  tap("Patterns");
  tap("Fir trees");
  tap("Show knitted");
  tap("Zoom"); // larger than the screen in both directions
  run(100U);
  const std::vector<uint16_t> before = pixelsAround(700, 200);
  drag({700, 200}, {637, 233});
  EXPECT_EQ(pixelsAround(637, 233), before);
  EXPECT_NE(pixelsAround(700, 200), before);
  drag({700, 200}, {763, 167});
  EXPECT_EQ(pixelsAround(700, 200), before);

  // The first row stays at the bottom
  drag({700, 400}, {700, 100});
  EXPECT_EQ(pixelsAround(700, 200), before);

  tap("Zoom");
  tap("Zoom");
  tap("Zoom");
  EXPECT_NE(pixelsAround(700, 200), std::vector<uint16_t>(40U * 40U, pixelAt(700, 200)));
  tap("Back");
}

TEST_F(PatternUiTest, test_small_piece_is_in_the_center) {
  store->save({0U, "Mine", Technique::twoColors, inverted(Pattern(20U, 20U))});
  tap("Patterns");
  tap("Mine");
  const bool repeated = isShown("Repeat across");
  if (repeated) {
    tap("Repeat across");
  }
  step("Rows", "-", 200); // only one row is left
  tap("Show knitted");
  chooseYarn(1, RED);
  EXPECT_TRUE(isRed((pixelAt(700, 240) >> 11) * 2, (pixelAt(700, 240) >> 5) & 63, (pixelAt(700, 240) & 31) * 2));
  EXPECT_EQ(pixelAt(700, 100), pixelAt(700, 400)); // empty
  chooseYarn(1, 11);
  tap("Back");
  if (repeated) {
    tap("Once in the center");
    tap("Knit"); // saves the settings
  }
}

TEST_F(PatternUiTest, test_preview_of_a_texture) {
  tap("Patterns");
  tap("Tuck");
  tap("Honeycomb");
  tap("Show knitted");
  EXPECT_TRUE(isShown("Purl side"));
  EXPECT_FALSE(isShown("Knit side"));
  EXPECT_TRUE(isShown("Yarn")); // there is only one
  EXPECT_FALSE(isShown("Yarn A"));
  EXPECT_FALSE(isShown("Yarn B"));
  chooseYarn(0, RED);
  EXPECT_GT(fabricShare(isRed), 80);
  chooseYarn(1, YELLOW); // there is no button
  EXPECT_GT(fabricShare(isRed), 80);
  const std::vector<uint16_t> tuck = pixelsAround(700, 200);
  tap("Back");
  EXPECT_TRUE(isShown("Honeycomb"));

  // The technique can be changed for own patterns
  store->save({0U, "Mine", Technique::slip, libraryPattern("Honeycomb")});
  tap("Back");
  tap("My patterns");
  tap("Mine");
  tap("Show knitted");
  EXPECT_TRUE(isShown("Purl side"));
  EXPECT_NE(pixelsAround(700, 200), tuck);
  tap("Back");
  tap("Slip");
  EXPECT_TRUE(isShown("Two colors"));
  tap("Show knitted");
  EXPECT_TRUE(isShown("Knit side"));
  EXPECT_FALSE(isShown("Purl side"));
  EXPECT_TRUE(isShown("Yarn A"));
  EXPECT_TRUE(isShown("Yarn B"));
  EXPECT_EQ(fabricShare(isYellow), 0);
  chooseYarn(1, YELLOW);
  EXPECT_GT(fabricShare(isYellow), 20);
  chooseYarn(0, 0);
  chooseYarn(1, 11);
  tap("Back");
}

TEST_F(PatternUiTest, test_texture_images) {
  tap("Patterns");
  tap("Tuck");
  tap("Honeycomb");
  save("pattern_tuck");
  tap("Show knitted");
  save("preview_tuck");
  // It starts with the largest stitches: the pattern has 4 of them, with 28 pixels each
  const std::vector<uint16_t> large = pixelsAround(700, 200);
  EXPECT_EQ(pixelsAround(700 + 4 * 28, 200), large);
  EXPECT_NE(pixelsAround(700 + 4 * 14, 200), large);
  tap("Zoom");
  save("preview_tuck_small");
  tap("Zoom");
  save("preview_tuck_medium");
  EXPECT_NE(pixelsAround(700, 200), large);
  tap("Zoom");
  tap("Back");
  tap("Show knitted");
  EXPECT_EQ(pixelsAround(700, 200), large);
  tap("Back");
  tap("Back");
  tap("Slip");
  tap("Blisters");
  tap("Show knitted");
  chooseYarn(0, 2);
  save("preview_black");
  chooseYarn(0, 0);
  save("preview_slip");
  tap("Back");
}

TEST_F(PatternUiTest, test_the_pc_interrupts_the_preview) {
  tap("Patterns");
  tap("Hearts");
  tap("Show knitted");
  uiUpdate(job(DisplayView::knitting, 42U));
  EXPECT_FALSE(isShown("Knit side"));
  uiUpdate(job(DisplayView::finished, 42U));
  EXPECT_TRUE(isShown("Knit side"));
  tap("Back");
  EXPECT_TRUE(isShown("Show knitted"));
}

TEST_F(PatternUiTest, test_preview_images) {
  tap("Patterns");
  tap("Star");
  tap("Show knitted");
  save("preview");
  tap("Zoom");
  save("preview_large");
  tap("Zoom");
  chooseYarn(0, RED);
  chooseYarn(1, 0);
  save("preview_small");
  chooseYarn(0, 0);
  chooseYarn(1, 11);
  tap("Back");
}

class CardUiTest : public PatternUiTest {
protected:
  void SetUp() override {
    PatternUiTest::SetUp();
    cardInserted = true;
  }

  void TearDown() override {
    PatternUiTest::TearDown();
    EXPECT_FALSE(cardMounted);
    cardInserted = false;
    EXPECT_EQ(system(("rm -r '" + cardDirectory + "'").c_str()), 0);
    EXPECT_EQ(mkdir(cardDirectory.c_str(), 0700), 0);
  }

  static void addFolder(const std::string &name) { ASSERT_EQ(mkdir((cardDirectory + "/" + name).c_str(), 0700), 0); }

  static void add(const std::string &name, const Pattern &pattern) {
    write(name, encodePattern({0U, "", Technique::twoColors, pattern}));
  }

  static void write(const std::string &name, const std::vector<uint8_t> &content) {
    FILE *file = fopen((cardDirectory + "/" + name).c_str(), "wb");
    ASSERT_NE(file, nullptr);
    fwrite(content.data(), 1U, content.size(), file);
    fclose(file);
  }

  static void openCard() {
    tap("Patterns");
    tap("SD card");
    run(1000U);
  }

  static const Pattern &heart() {
    static const Pattern PATTERN = libraryPattern("Hearts");
    return PATTERN;
  }
};

TEST_F(CardUiTest, test_knit) {
  add("Rose.pbm", heart());
  openCard();
  EXPECT_FALSE(cardMounted); // it can be removed now
  cardInserted = false;
  tap("Rose");
  EXPECT_FALSE(isShown("Rename"));
  EXPECT_FALSE(isShown("Delete"));
  tap("Knit");
  ASSERT_EQ(requests.size(), 1U);
  EXPECT_TRUE(requests[0].pattern == heart());
  EXPECT_STREQ(patternsJobName(), "Rose");
  EXPECT_TRUE(store->patterns().empty());
}

TEST_F(CardUiTest, test_save) {
  add("Rose.pbm", heart());
  openCard();
  tap("Rose");
  tap("Two colors"); // the image does not contain the technique
  EXPECT_TRUE(isShown("Tuck"));
  EXPECT_TRUE(store->patterns().empty());
  tap("Save");
  tap("OK");
  ASSERT_EQ(store->patterns().size(), 1U);
  EXPECT_EQ(store->patterns()[0].name, "Rose"); // not "Rose 2"
  EXPECT_EQ(store->patterns()[0].technique, Technique::tuck);
  EXPECT_TRUE(store->patterns()[0].pattern == heart());
  EXPECT_TRUE(isShown("Rename")); // it is an own pattern now
  EXPECT_FALSE(isShown("Save"));
  tap("Back");
  EXPECT_TRUE(isShown("Rose"));

  tap("SD card");
  run(500U);
  tap("Rose");
  tap("Save");
  tap("OK");
  EXPECT_EQ(store->patterns().at(1).name, "Rose 2"); // this name is used already
}

TEST_F(CardUiTest, test_edit) {
  add("Rose.pbm", heart());
  openCard();
  tap("Rose");
  tap("Edit");
  tap("Invert");
  tap("Save");
  tap("OK");
  ASSERT_EQ(store->patterns().size(), 1U);
  EXPECT_EQ(store->patterns()[0].name, "Rose");
  EXPECT_TRUE(store->patterns()[0].pattern == inverted(heart()));
}

TEST_F(CardUiTest, test_only_patterns_of_the_card_can_be_saved_unchanged) {
  add("Rose.pbm", heart());
  openCard();
  tap("Rose");
  EXPECT_TRUE(isShown("Save"));
  tap("Back");
  EXPECT_TRUE(isShown("Rose")); // still the list of the card
  tap("Two colors");
  tap("Hearts");
  EXPECT_FALSE(isShown("Save"));
}

TEST_F(CardUiTest, test_folders) {
  addFolder("Baby");
  addFolder("Baby/Socks");
  add("Rose.pbm", heart());
  add("Baby/Bear.pbm", heart());
  add("Baby/Socks/Dots.pbm", heart());
  openCard();
  EXPECT_TRUE(isShown("Rose"));
  EXPECT_FALSE(isShown("Bear"));
  tap("Baby");
  run(500U);
  EXPECT_TRUE(isShown("Bear"));
  EXPECT_FALSE(isShown("Rose"));
  tap("Socks");
  run(500U);
  tap("Dots");
  tap("Back");
  EXPECT_TRUE(isShown("Dots"));
  tap("Back");
  run(500U);
  EXPECT_TRUE(isShown("Bear"));
  tap("Back");
  run(500U);
  EXPECT_TRUE(isShown("Rose"));
  tap("Back");
  EXPECT_TRUE(isShown("Hardware test"));
}

TEST_F(CardUiTest, test_no_card) {
  cardInserted = false;
  openCard();
  const char *message = "No readable SD card. Insert a card with the format FAT32, then tap SD card again.";
  EXPECT_TRUE(isShown(message));
  cardInserted = true;
  add("Rose.pbm", heart());
  tap("SD card");
  run(500U);
  EXPECT_FALSE(isShown(message));
  EXPECT_TRUE(isShown("Rose"));
}

TEST_F(CardUiTest, test_no_images) {
  openCard();
  EXPECT_TRUE(isShown("No patterns here. Save them as PNG images, with one pixel for each stitch."));
}

TEST_F(CardUiTest, test_unusable_images) {
  write("a.jpg", {1U, 2U, 3U});
  add("Rose.pbm", heart());
  openCard();
  EXPECT_TRUE(isShown("Rose"));
  EXPECT_TRUE(isShown("1 image cannot be used. The format has to be PNG, with up to 200 x 1000 pixels."));
  write("b.png", {1U, 2U, 3U});
  tap("SD card");
  run(500U);
  EXPECT_TRUE(isShown("2 images cannot be used. The format has to be PNG, with up to 200 x 1000 pixels."));
}

TEST_F(CardUiTest, test_very_many_patterns) {
  for (int i = 100; i < 205; i++) {
    add("P" + std::to_string(i) + ".pbm", heart());
  }
  openCard();
  run(5000U);
  EXPECT_FALSE(cardMounted);
  EXPECT_TRUE(isShown("P199"));
  EXPECT_FALSE(isShown("P200"));
  EXPECT_TRUE(isShown("Only the first 100 patterns are shown. Use folders for the others."));
}

TEST_F(CardUiTest, test_display_works_while_reading) {
  for (int i = 10; i < 60; i++) {
    add("P" + std::to_string(i) + ".pbm", heart());
  }
  tap("Patterns");
  tap("SD card");
  EXPECT_TRUE(cardMounted);
  EXPECT_FALSE(isShown("P59"));
  tap("P10");
  EXPECT_TRUE(isShown("Knit")); // the other ones are read in the background
  run(2000U);
  EXPECT_FALSE(cardMounted);
  tap("Back");
  EXPECT_TRUE(isShown("P59"));

  // Any other list stops it
  tap("SD card");
  EXPECT_TRUE(cardMounted);
  tap("Tuck");
  EXPECT_FALSE(cardMounted);
  run(1000U);
  EXPECT_FALSE(isShown("P10"));
  tap("SD card");
  EXPECT_TRUE(cardMounted);
  tap("P10");
  tap("Knit");
  EXPECT_FALSE(cardMounted);
}

TEST_F(CardUiTest, test_card_is_removed_while_reading) {
  for (int i = 10; i < 60; i++) {
    add("P" + std::to_string(i) + ".pbm", heart());
  }
  tap("Patterns");
  tap("SD card");
  ASSERT_EQ(std::remove((cardDirectory + "/P59.pbm").c_str()), 0);
  run(2000U);
  EXPECT_FALSE(cardMounted);
  EXPECT_TRUE(isShown("P58"));
  EXPECT_TRUE(isShown("The card could not be read completely. Tap SD card to try it again."));
}

TEST_F(CardUiTest, test_back_after_a_job) {
  addFolder("Baby");
  add("Baby/Bear.pbm", heart());
  openCard();
  tap("Baby");
  run(500U);
  tap("Bear");
  tap("Knit");
  uiUpdate(patternJob(DisplayView::knitting, 5U));
  tap("Stop");
  tap("Stop knitting");
  showIdle();
  EXPECT_TRUE(isShown("Bear"));
  tap("Back");
  run(500U);
  EXPECT_TRUE(isShown("Bear")); // the same folder
}

TEST_F(CardUiTest, test_images) {
  addFolder("Baby");
  addFolder("Winter");
  add("Anchor.pbm", libraryPattern("Star"));
  add("Forest.pbm", libraryPattern("Fir trees"));
  add("Rose garden.pbm", libraryPattern("Flowers"));
  write("holiday photo.jpg", {1U, 2U, 3U});
  openCard();
  save("sd_card");
  tap("Forest");
  save("sd_card_pattern");
  cardInserted = false;
  tap("Back");
  tap("SD card");
  run(500U);
  save("sd_card_missing");
}

TEST_F(PatternUiTest, test_images) {
  tap("Patterns");
  save("patterns");
  tap("Star");
  save("pattern");
  tap("Edit");
  save("editor");
  tap("Size");
  save("editor_size");
  tap("Cancel");
  tap("Save");
  save("editor_name");
  tap("OK");
  tap("Zoom");
  save("editor_zoom");
  tap("Back");
  tap("Back");
  save("my_patterns");
  tap("Tuck");
  tap("Honeycomb");
  save("pattern_tuck");
  tap("Knit");
  uiUpdate(patternJob(DisplayView::findCarriage, 0U));
  save("job_find_carriage");
  uiUpdate(patternJob(DisplayView::knitting, 43U));
  save("job_knitting");
  tap("Stop");
  save("job_stop");
  tap("Keep knitting");
  showIdle();
  openNew();
  click(cell(3, 3).x, cell(3, 3).y);
  save("editor_new");
  tap("Back");
  tap("Discard");
  tap("My patterns");
  tap("Star 2");
  tap("Single bed");
  save("pattern_ribber");
  tap("Knit");
  DisplayStatus status = ribberJob(DisplayView::findCarriage, 0U, false);
  status.color = 0U;
  uiUpdate(status);
  save("ribber_start");
  status = ribberJob(DisplayView::knitting, 42U, false);
  status.yarnChange = true;
  status.carriageNeedle = -60;
  status.direction = Direction_t::Left;
  uiUpdate(status);
  save("ribber_change");
  uiUpdate(ribberJob(DisplayView::knitting, 42U, true));
  save("ribber_knitting");
  showIdle();
  tap("Patterns");
  tap("Star 2");
  tap("With ribber");
  tap("Knit"); // leaves the settings like before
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

  char name[] = "/tmp/ayab_ui_XXXXXX";
  directory = mkdtemp(name);
  PatternStore patternStore(directory);
  store = &patternStore;
  char cardName[] = "/tmp/ayab_sd_XXXXXX";
  cardDirectory = mkdtemp(cardName);
  CardReader card(
      cardDirectory,
      [] {
        cardMounted = cardInserted;
        return cardMounted;
      },
      [] { cardMounted = false; });
  uiCreate([](const DisplayCommand &command) { commands.push_back(command); },
           [](const KnitRequest &request) { requests.push_back(request); }, store, &card);
  const int result = RUN_ALL_TESTS();
  std::remove((directory + "/settings.txt").c_str());
  std::remove((directory + "/yarns.txt").c_str());
  rmdir(directory.c_str());
  rmdir(cardDirectory.c_str());
  return result;
}
