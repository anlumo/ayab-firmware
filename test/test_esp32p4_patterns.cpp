/*!
 * \file test_esp32p4_patterns.cpp
 * \brief Tests of stored patterns, and of knitting them without the PC.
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

#include "esp32p4_session.h"

#include <initializer_list>
#include <set>
#include <string>

#include <patterns/editor.h>
#include <patterns/job.h>
#include <patterns/library.h>
#include <patterns/pattern.h>
#include <patterns/store.h>

#include <cstdio>
#include <cstdlib>

using Image = std::vector<std::string>; // from the top to the bottom, X = selected

static Pattern draw(const Image &image) {
  Pattern pattern(static_cast<uint16_t>(image[0].size()), static_cast<uint16_t>(image.size()));
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      pattern.set(x, y, image[y][x] == 'X');
    }
  }
  return pattern;
}

// Not symmetric in any direction
static const Image FLAG = {
    "XXX..",
    "X.X..",
    "XXX..",
    "X....",
};

static JobSettings settings(uint8_t firstNeedle, uint8_t lastNeedle, uint32_t rows) {
  return {Machine_t::Kh930, firstNeedle, lastNeedle, false, false, rows, 0U, false, false};
}

// Pattern

TEST(PatternTest, test_new_pattern_is_empty) {
  const Pattern pattern(9U, 3U);
  EXPECT_EQ(pattern.width(), 9U);
  EXPECT_EQ(pattern.height(), 3U);
  for (uint16_t y = 0U; y < 3U; y++) {
    for (uint16_t x = 0U; x < 9U; x++) {
      EXPECT_FALSE(pattern.get(x, y));
    }
  }
}

TEST(PatternTest, test_set_changes_only_one_stitch) {
  Pattern pattern(9U, 3U);
  pattern.set(8U, 1U, true);
  pattern.set(0U, 2U, true);
  pattern.set(0U, 2U, false);
  for (uint16_t y = 0U; y < 3U; y++) {
    for (uint16_t x = 0U; x < 9U; x++) {
      EXPECT_EQ(pattern.get(x, y), x == 8U && y == 1U);
    }
  }
}

TEST(PatternTest, test_outside_of_the_pattern) {
  Pattern pattern(9U, 3U);
  pattern.set(9U, 0U, true);
  pattern.set(0U, 3U, true);
  EXPECT_FALSE(pattern.get(9U, 0U));
  EXPECT_FALSE(pattern.get(0U, 3U));
  EXPECT_FALSE(pattern.get(0U, 1U));
}

TEST(PatternTest, test_size_is_limited) {
  const Pattern large(5000U, 5000U);
  EXPECT_EQ(large.width(), MAX_PATTERN_WIDTH);
  EXPECT_EQ(large.height(), MAX_PATTERN_HEIGHT);
  const Pattern empty(0U, 0U);
  EXPECT_EQ(empty.width(), 1U);
  EXPECT_EQ(empty.height(), 1U);
}

static Image toImage(const Pattern &pattern) {
  Image image;
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    std::string row;
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      row += pattern.get(x, y) ? 'X' : '.';
    }
    image.push_back(row);
  }
  return image;
}

TEST(PatternTest, test_equal) {
  EXPECT_TRUE(draw(FLAG) == draw(FLAG));
  Pattern other = draw(FLAG);
  other.set(4U, 3U, true);
  EXPECT_FALSE(draw(FLAG) == other);
  EXPECT_FALSE(Pattern(3U, 2U) == Pattern(2U, 3U));
  EXPECT_FALSE(Pattern(3U, 2U) == Pattern(4U, 2U)); // same number of bytes
}

// Changes

TEST(PatternChangesTest, test_enlarge_with_empty_stitches) {
  EXPECT_EQ(toImage(resized(draw({"XX", "X."}), 3U, 3U, Fill::empty)), Image({"...", "XX.", "X.."}));
}

TEST(PatternChangesTest, test_enlarge_with_repeats) {
  EXPECT_EQ(toImage(resized(draw({"XX", "X."}), 5U, 3U, Fill::repeat)), Image({"X.X.X", "XXXXX", "X.X.X"}));
}

TEST(PatternChangesTest, test_reduce) {
  for (Fill fill : {Fill::empty, Fill::repeat}) {
    EXPECT_EQ(toImage(resized(draw(FLAG), 3U, 2U, fill)), Image({"XXX", "X.."}));
  }
}

TEST(PatternChangesTest, test_mirror_flip_invert) {
  EXPECT_EQ(toImage(mirrored(draw(FLAG))), Image({"..XXX", "..X.X", "..XXX", "....X"}));
  EXPECT_EQ(toImage(flipped(draw(FLAG))), Image({"X....", "XXX..", "X.X..", "XXX.."}));
  EXPECT_EQ(toImage(inverted(draw(FLAG))), Image({"...XX", ".X.XX", "...XX", ".XXXX"}));
}

TEST(PatternChangesTest, test_shift) {
  EXPECT_EQ(toImage(shifted(draw(FLAG), 3, 1)), Image({"...X.", "X..XX", "X..X.", "X..XX"}));
  EXPECT_EQ(toImage(shifted(draw(FLAG), -2, -1)), toImage(shifted(draw(FLAG), 3, 3)));
  EXPECT_EQ(toImage(shifted(draw(FLAG), 0, 0)), FLAG);
}

TEST(PatternChangesTest, test_longest_float) {
  EXPECT_EQ(longestFloat(draw({"X.X."})), 1U);
  EXPECT_EQ(longestFloat(draw({"X.X.", "XX.."})), 2U);
  EXPECT_EQ(longestFloat(draw({".X..."})), 4U);  // continues in the next repeat
  EXPECT_EQ(longestFloat(draw({"XXX.X"})), 4U);  // the other yarn
  EXPECT_EQ(longestFloat(draw({"X.", ".."})), MAX_PATTERN_WIDTH);
}

// Editor

class PatternEditorTest : public ::testing::Test {
protected:
  void SetUp() override { editor.open(Pattern(5U, 3U)); }

  void stroke(std::initializer_list<std::pair<int32_t, int32_t>> points) {
    bool first = true;
    for (const auto &point : points) {
      if (first) {
        editor.beginStroke(point.first, point.second);
      } else {
        editor.continueStroke(point.first, point.second);
      }
      first = false;
    }
    editor.endStroke();
  }

  Image image() const { return toImage(editor.pattern()); }

  PatternEditor editor;
};

TEST_F(PatternEditorTest, test_open) {
  editor.open(draw(FLAG));
  EXPECT_EQ(image(), FLAG);
  EXPECT_FALSE(editor.isChanged());
  EXPECT_FALSE(editor.canUndo());
}

TEST_F(PatternEditorTest, test_touch_toggles_a_stitch) {
  stroke({{1, 2}});
  EXPECT_EQ(image(), Image({".....", ".....", ".X..."}));
  EXPECT_TRUE(editor.isChanged());
  stroke({{1, 2}});
  EXPECT_EQ(image(), Image({".....", ".....", "....."}));
  EXPECT_FALSE(editor.isChanged());
}

TEST_F(PatternEditorTest, test_drawing_continues_with_the_value_of_the_first_stitch) {
  stroke({{2, 1}});
  stroke({{1, 1}, {2, 1}, {3, 1}, {3, 2}});
  EXPECT_EQ(image(), Image({".....", ".XXX.", "...X."}));
  stroke({{1, 1}, {0, 1}, {1, 1}, {2, 1}});
  EXPECT_EQ(image(), Image({".....", "...X.", "...X."}));
}

TEST_F(PatternEditorTest, test_fast_strokes_have_no_gaps) {
  for (bool backwards : {false, true}) {
    editor.open(Pattern(9U, 5U));
    if (backwards) {
      stroke({{8, 0}, {0, 4}});
    } else {
      stroke({{0, 4}, {8, 0}});
    }
    // One stitch per column, at most one row away from the straight line
    for (int x = 0; x < 9; x++) {
      int count = 0;
      for (int y = 0; y < 5; y++) {
        if (editor.pattern().get(static_cast<uint16_t>(x), static_cast<uint16_t>(y))) {
          count++;
          EXPECT_LE(std::abs(2 * y - (8 - x)), 1);
        }
      }
      EXPECT_EQ(count, 1) << "column " << x;
    }
  }
}

TEST_F(PatternEditorTest, test_stroke_outside_of_the_pattern) {
  stroke({{-1, 0}, {1, 0}});
  EXPECT_EQ(image(), Image({"XX...", ".....", "....."}));
  stroke({{3, 2}, {7, 2}});
  EXPECT_EQ(image(), Image({"XX...", ".....", "...XX"}));
  editor.continueStroke(0, 1); // without a begin
  EXPECT_EQ(image(), Image({"XX...", ".....", "...XX"}));
}

TEST_F(PatternEditorTest, test_undo_whole_strokes) {
  stroke({{0, 0}, {4, 0}});
  stroke({{0, 2}});
  editor.undo();
  EXPECT_EQ(image(), Image({"XXXXX", ".....", "....."}));
  editor.undo();
  EXPECT_EQ(image(), Image({".....", ".....", "....."}));
  EXPECT_FALSE(editor.canUndo());
  editor.undo();
  editor.redo();
  EXPECT_EQ(image(), Image({"XXXXX", ".....", "....."}));
  stroke({{0, 1}});
  EXPECT_FALSE(editor.canRedo());
  EXPECT_EQ(image(), Image({"XXXXX", "X....", "....."}));
}

TEST_F(PatternEditorTest, test_undo_changes_of_the_whole_pattern) {
  editor.open(draw(FLAG));
  editor.apply(inverted(editor.pattern()));
  editor.apply(resized(editor.pattern(), 10U, 10U, Fill::repeat));
  editor.undo();
  editor.undo();
  EXPECT_EQ(image(), FLAG);
  editor.apply(editor.pattern()); // no change, nothing to undo
  EXPECT_FALSE(editor.canUndo());
}

TEST_F(PatternEditorTest, test_undo_steps_are_limited) {
  for (int32_t i = 0; i < 80; i++) {
    stroke({{i % 5, 0}});
  }
  size_t steps = 0U;
  for (; editor.canUndo(); steps++) {
    editor.undo();
  }
  EXPECT_EQ(steps, MAX_UNDO_STEPS);
}

TEST_F(PatternEditorTest, test_saved) {
  stroke({{0, 0}});
  editor.markSaved();
  EXPECT_FALSE(editor.isChanged());
  editor.undo();
  EXPECT_TRUE(editor.isChanged());
}

// Files

static StoredPattern flag(const std::string &name = "Flag") { return {0U, name, Technique::twoColors, draw(FLAG)}; }
static StoredPattern dot(const std::string &name = "Dot") { return {0U, name, Technique::twoColors, draw({"X"})}; }

static std::vector<uint8_t> bytes(const std::string &text) { return {text.begin(), text.end()}; }

TEST(PatternFileTest, test_format) {
  std::vector<uint8_t> expected = bytes("P4\n# Flag 1\n# tuck\n10 2\n");
  expected.insert(expected.end(), {0xFFU, 0x40U, 0x80U, 0x00U});
  EXPECT_EQ(encodePattern({0U, "Flag 1", Technique::tuck, draw({"XXXXXXXX.X", "X........."})}), expected);
}

TEST(PatternFileTest, test_decode) {
  for (const Pattern &pattern : {draw(FLAG), inverted(Pattern(200U, 1000U)), Pattern(1U, 1U)}) {
    for (Technique technique : {Technique::twoColors, Technique::tuck, Technique::slip}) {
      StoredPattern result = dot();
      ASSERT_TRUE(decodePattern(encodePattern({0U, "My pattern", technique, pattern}), &result));
      EXPECT_EQ(result.name, "My pattern");
      EXPECT_EQ(result.technique, technique);
      EXPECT_TRUE(result.pattern == pattern);
    }
  }
}

TEST(PatternFileTest, test_files_of_other_programs) {
  StoredPattern result = dot();
  ASSERT_TRUE(decodePattern(bytes("P4 2 1\n\x40"), &result));
  EXPECT_EQ(toImage(result.pattern), Image({".X"}));
  EXPECT_FALSE(result.name.empty());
  EXPECT_EQ(result.technique, Technique::twoColors);
  ASSERT_TRUE(decodePattern(bytes("P4\n# Created by a program\n2\n1\n\x80"), &result));
  EXPECT_EQ(result.name, "Created by a program");
  EXPECT_EQ(toImage(result.pattern), Image({"X."}));
}

TEST(PatternFileTest, test_names_that_do_not_fit) {
  StoredPattern result = dot();
  ASSERT_TRUE(decodePattern(encodePattern(flag("Two\nlines\n9 9")), &result));
  EXPECT_EQ(result.name, "Two lines 9 9");
  EXPECT_TRUE(result.pattern == draw(FLAG));
  ASSERT_TRUE(decodePattern(encodePattern(flag(std::string(100, 'x'))), &result));
  EXPECT_EQ(result.name, std::string(MAX_NAME_LENGTH, 'x'));
}

TEST(PatternFileTest, test_damaged_files) {
  const std::vector<uint8_t> file = encodePattern(flag());
  StoredPattern result = dot("unchanged");
  for (size_t size = 0U; size < file.size(); size++) {
    EXPECT_FALSE(decodePattern({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size)}, &result)) << size;
  }
  for (const char *text : {"P5\n# a\n1 1\nx", "P4\n# a\n0 1\nx", "P4\n# a\n201 1\nxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx",
                           "P4\n# a\n-1 1\nx", "P4\n# a\n99999999999 1\nx", "P4\n# a\nx 1\nx"}) {
    EXPECT_FALSE(decodePattern(bytes(text), &result)) << text;
  }
  EXPECT_EQ(result.name, "unchanged");
  EXPECT_TRUE(result.pattern == dot().pattern);
}

class PatternStoreTest : public ::testing::Test {
protected:
  void SetUp() override {
    char name[] = "/tmp/ayab_patterns_XXXXXX";
    const char *result = mkdtemp(name);
    ASSERT_NE(result, nullptr);
    directory = result;
  }
  void TearDown() override {
    PatternStore store(directory);
    store.load();
    while (!store.patterns().empty()) {
      ASSERT_TRUE(store.remove(store.patterns()[0].id));
    }
    std::remove((directory + "/9.pbm").c_str());
    std::remove((directory + "/notes.txt").c_str());
    std::remove((directory + "/settings.txt").c_str());
    std::remove((directory + "/yarns.txt").c_str());
    EXPECT_EQ(std::remove(directory.c_str()), 0) << "files left in " << directory;
  }

  // The names after a restart
  std::vector<std::string> savedNames() const {
    PatternStore store(directory);
    store.load();
    std::vector<std::string> names;
    for (const StoredPattern &pattern : store.patterns()) {
      names.push_back(pattern.name);
    }
    return names;
  }

  void writeFile(const std::string &name, const std::string &content) const {
    FILE *file = fopen((directory + "/" + name).c_str(), "wb");
    ASSERT_NE(file, nullptr);
    fwrite(content.data(), 1, content.size(), file);
    fclose(file);
  }

  std::string directory;
};

TEST_F(PatternStoreTest, test_save_and_load) {
  PatternStore store(directory);
  store.load();
  EXPECT_TRUE(store.patterns().empty());
  const uint16_t id = store.save({0U, "Flag", Technique::slip, draw(FLAG)});
  ASSERT_NE(id, 0U);
  EXPECT_NE(store.save(dot()), id);
  EXPECT_EQ(store.patterns().size(), 2U);

  PatternStore restarted(directory);
  restarted.load();
  ASSERT_NE(restarted.find(id), nullptr);
  EXPECT_EQ(restarted.find(id)->name, "Flag");
  EXPECT_EQ(restarted.find(id)->technique, Technique::slip);
  EXPECT_TRUE(restarted.find(id)->pattern == draw(FLAG));
  EXPECT_EQ(savedNames(), std::vector<std::string>({"Flag", "Dot"}));
}

TEST_F(PatternStoreTest, test_replace) {
  PatternStore store(directory);
  const uint16_t id = store.save(flag());
  ASSERT_NE(id, 0U);
  store.save(dot());
  EXPECT_EQ(store.save({id, "Dash", Technique::twoColors, draw({"XX"})}), id);
  EXPECT_TRUE(store.find(id)->pattern == draw({"XX"}));
  EXPECT_EQ(savedNames(), std::vector<std::string>({"Dash", "Dot"}));
  EXPECT_EQ(store.save({77U, "Unknown ID", Technique::twoColors, draw({"XX"})}), 0U);
}

TEST_F(PatternStoreTest, test_remove) {
  PatternStore store(directory);
  const uint16_t id = store.save(flag());
  store.save(dot());
  EXPECT_TRUE(store.remove(id));
  EXPECT_FALSE(store.remove(id));
  EXPECT_EQ(store.find(id), nullptr);
  EXPECT_EQ(savedNames(), std::vector<std::string>({"Dot"}));
}

TEST_F(PatternStoreTest, test_more_than_ten_keep_their_order) {
  PatternStore store(directory);
  std::vector<std::string> names;
  for (int i = 1; i <= 12; i++) {
    names.push_back("Pattern " + std::to_string(i));
    store.save(dot(names.back()));
  }
  EXPECT_EQ(savedNames(), names);
}

TEST_F(PatternStoreTest, test_other_and_damaged_files_are_skipped) {
  PatternStore store(directory);
  EXPECT_EQ(store.save(flag()), 1U);
  writeFile("9.pbm", "P4\n# damaged\n100 100\nxxx");
  writeFile("notes.txt", "hello");
  EXPECT_EQ(savedNames(), std::vector<std::string>({"Flag"}));
  store.load();
  EXPECT_EQ(store.save(dot()), 10U); // does not overwrite the damaged file
  EXPECT_EQ(savedNames(), std::vector<std::string>({"Flag", "Dot"}));
}

TEST_F(PatternStoreTest, test_failure) {
  PatternStore missing(directory + "/missing");
  missing.load();
  EXPECT_EQ(missing.save(flag()), 0U);
  EXPECT_TRUE(missing.patterns().empty());

  PatternStore store(directory);
  for (size_t i = 0U; i < MAX_STORED_PATTERNS; i++) {
    ASSERT_NE(store.save(dot()), 0U);
  }
  EXPECT_EQ(store.save(dot()), 0U);
  EXPECT_EQ(store.save({1U, "Flag", Technique::twoColors, draw(FLAG)}), 1U); // replacing is still possible
}

TEST_F(PatternStoreTest, test_settings) {
  const JobSettings saved = {Machine_t::Kh270, 7U, 99U, true, true, 55U, 44U, true, true};
  JobSettings loaded = {Machine_t::Kh910, 1U, 2U, false, false, 3U, 0U, false, false};
  PatternStore store(directory);
  EXPECT_FALSE(store.loadSettings(&loaded));
  EXPECT_EQ(loaded.lastNeedle, 2U);
  EXPECT_TRUE(store.saveSettings(saved));
  EXPECT_TRUE(PatternStore(directory).loadSettings(&loaded));
  EXPECT_EQ(loaded.machine, Machine_t::Kh270);
  EXPECT_EQ(loaded.firstNeedle, 7U);
  EXPECT_EQ(loaded.lastNeedle, 99U);
  EXPECT_TRUE(loaded.repeatAcross);
  EXPECT_TRUE(loaded.mirrored);
  EXPECT_TRUE(loaded.ribber);
  EXPECT_EQ(loaded.rows, 3U); // unchanged
  EXPECT_EQ(loaded.startRow, 0U);
  EXPECT_FALSE(loaded.secondPass);
  for (const char *damaged : {"", "x", "2 7 99 1 1", "9 7 99 1 1 1", "2 7 112 1 1 1", "2 99 7 1 1 1", "2 -7 99 1 1 1"}) {
    writeFile("settings.txt", damaged);
    EXPECT_FALSE(store.loadSettings(&loaded)) << damaged;
  }
  EXPECT_EQ(loaded.lastNeedle, 99U);
  EXPECT_TRUE(savedNames().empty()); // not a pattern
}

TEST_F(PatternStoreTest, test_yarns) {
  PatternStore store(directory);
  YarnColors loaded = {1U, 2U};
  EXPECT_FALSE(store.loadYarns(&loaded));
  EXPECT_TRUE(store.saveYarns({0xF4EFE4U, 0x00000AU}));
  EXPECT_TRUE(PatternStore(directory).loadYarns(&loaded));
  EXPECT_EQ(loaded.background, 0xF4EFE4U);
  EXPECT_EQ(loaded.pattern, 0x00000AU);
  for (const char *damaged : {"", "x", "F4EFE4", "F4EFE4 1000000", "1000000 F4EFE4"}) {
    writeFile("yarns.txt", damaged);
    EXPECT_FALSE(store.loadYarns(&loaded)) << damaged;
  }
  EXPECT_EQ(loaded.background, 0xF4EFE4U);
}

// Checks

TEST(PatternCheckTest, test_two_colors) {
  EXPECT_EQ(checkPattern(draw({"XXX.X"}), Technique::twoColors).across, 4U);
  EXPECT_TRUE(checkPattern(draw({"X......."}), Technique::twoColors).ok);
  EXPECT_FALSE(checkPattern(draw({"X........"}), Technique::twoColors).ok);
  EXPECT_FALSE(checkPattern(draw({"XXXXXXXX."}), Technique::twoColors).ok);
}

TEST(PatternCheckTest, test_tuck) {
  const PatternCheck check = checkPattern(draw({"XXX.", "XXX.", ".XX.", "XXXX", "XXX."}), Technique::tuck);
  EXPECT_EQ(check.across, 2U); // needles side by side, over the end of the repeat
  EXPECT_EQ(check.up, 4U);     // rows one after the other, over the end of the repeat
  EXPECT_TRUE(check.ok);
  EXPECT_FALSE(checkPattern(draw({"X...", "XXXX"}), Technique::tuck).ok);
  EXPECT_FALSE(checkPattern(draw({"X.", "X.", "X.", "X.", "X.", "XX"}), Technique::tuck).ok);
  EXPECT_FALSE(checkPattern(draw({"X."}), Technique::tuck).ok); // would never knit
}

TEST(PatternCheckTest, test_slip) {
  EXPECT_TRUE(checkPattern(draw({"X.......", "XXXXXXXX"}), Technique::slip).ok);
  EXPECT_FALSE(checkPattern(draw({"X........", "XXXXXXXXX"}), Technique::slip).ok);
  EXPECT_FALSE(checkPattern(draw({"X.", "X.", "X.", "X.", "X.", "XX"}), Technique::slip).ok);
}

TEST(PatternLibraryTest, test_all_patterns_can_be_knitted) {
  ASSERT_GE(LIBRARY_SIZE, 20U);
  std::set<std::string> names;
  size_t perTechnique[3] = {0U, 0U, 0U};
  for (size_t i = 0U; i < LIBRARY_SIZE; i++) {
    const LibraryPattern &entry = LIBRARY[i];
    SCOPED_TRACE(entry.name);
    EXPECT_TRUE(names.insert(entry.name).second);
    EXPECT_LE(strlen(entry.name), MAX_NAME_LENGTH);
    ASSERT_EQ(strlen(entry.stitches), static_cast<size_t>(entry.width) * entry.height);
    EXPECT_EQ(std::string(entry.stitches).find_first_not_of("X."), std::string::npos);
    const PatternCheck check = checkPattern(loadLibraryPattern(i), entry.technique);
    EXPECT_TRUE(check.ok) << check.across << " across, " << check.up << " up";
    if (entry.technique == Technique::tuck) {
      EXPECT_EQ(check.across, 1U);
    }
    perTechnique[static_cast<size_t>(entry.technique)]++;
  }
  for (size_t count : perTechnique) {
    EXPECT_GE(count, 3U);
  }
}

TEST(PatternLibraryTest, test_load) {
  for (size_t i = 0U; i < LIBRARY_SIZE; i++) {
    std::string stitches;
    for (const std::string &row : toImage(loadLibraryPattern(i))) {
      stitches += row;
    }
    EXPECT_EQ(stitches, LIBRARY[i].stitches);
  }
}

// Needles of a row

/// The needles as text, `count` needles from `first` on
static std::string needles(const KnitRequest &request, uint32_t row, uint8_t first, uint8_t count) {
  uint8_t line[MAX_LINE_BUFFER_LEN] = {0};
  selectNeedles(request, row, line);
  std::string text;
  for (int i = first; i < first + count; i++) {
    text += (line[i / 8] & (1 << (i % 8))) == 0 ? 'X' : '.';
  }
  return text;
}

TEST(SelectNeedlesTest, test_the_bottom_row_is_knitted_first) {
  const KnitRequest request = {draw(FLAG), settings(10U, 14U, 4U)};
  EXPECT_EQ(needles(request, 0U, 10U, 5U), "X....");
  EXPECT_EQ(needles(request, 1U, 10U, 5U), "XXX..");
  EXPECT_EQ(needles(request, 2U, 10U, 5U), "X.X..");
  EXPECT_EQ(needles(request, 3U, 10U, 5U), "XXX..");
}

TEST(SelectNeedlesTest, test_the_pattern_is_repeated_upwards) {
  const KnitRequest request = {draw(FLAG), settings(10U, 14U, 1000U)};
  EXPECT_EQ(needles(request, 4U, 10U, 5U), "X....");
  EXPECT_EQ(needles(request, 402U, 10U, 5U), "X.X..");
}

TEST(SelectNeedlesTest, test_once_in_the_center) {
  const KnitRequest request = {draw(FLAG), settings(50U, 60U, 4U)};
  EXPECT_EQ(needles(request, 1U, 48U, 15U), ".....XXX.......");
  EXPECT_EQ(needles(request, 1U, 0U, 48U), std::string(48, '.'));
  EXPECT_EQ(needles(request, 1U, 63U, 137U), std::string(137, '.'));
}

TEST(SelectNeedlesTest, test_repeated_across) {
  KnitRequest request = {draw(FLAG), settings(50U, 60U, 4U)};
  request.settings.repeatAcross = true;
  // One repeat is in the center, no needle outside of 50..60 is selected
  EXPECT_EQ(needles(request, 1U, 48U, 15U), "..X..XXX..XXX..");
}

TEST(SelectNeedlesTest, test_mirrored) {
  KnitRequest request = {draw(FLAG), settings(10U, 14U, 4U)};
  request.settings.mirrored = true;
  EXPECT_EQ(needles(request, 0U, 10U, 5U), "....X");
  EXPECT_EQ(needles(request, 1U, 10U, 5U), "..XXX");
}

TEST(SelectNeedlesTest, test_a_wide_pattern_is_cut_at_both_sides) {
  const KnitRequest request = {draw({"X.XXX.X"}), settings(10U, 14U, 1U)};
  EXPECT_EQ(needles(request, 0U, 8U, 9U), "...XXX...");
}

/// Color and needles of one pass as text
static std::string pass(const KnitRequest &request, uint32_t number, uint8_t first, uint8_t count) {
  uint8_t line[MAX_LINE_BUFFER_LEN] = {0};
  selectPass(request, number, line);
  std::string text = passColor(request.settings, number) == 0U ? "A " : "B ";
  for (int i = first; i < first + count; i++) {
    text += (line[i / 8] & (1 << (i % 8))) == 0 ? 'X' : '.';
  }
  return text;
}

TEST(SelectPassTest, test_single_bed_has_one_pass_per_row) {
  const KnitRequest request = {draw(FLAG), settings(10U, 14U, 40U)};
  EXPECT_EQ(numPasses(request.settings), 40U);
  EXPECT_EQ(startPass(request.settings), 0U);
  EXPECT_EQ(pass(request, 0U, 10U, 5U), "A X....");
  EXPECT_EQ(pass(request, 1U, 10U, 5U), "A XXX..");
}

// The order is A B B A, so that the color always changes at the same side
TEST(SelectPassTest, test_ribber_has_one_pass_per_color) {
  KnitRequest request = {draw(FLAG), settings(10U, 14U, 40U)};
  request.settings.ribber = true;
  EXPECT_EQ(numPasses(request.settings), 80U);
  EXPECT_EQ(pass(request, 0U, 9U, 7U), "A ..XXXX.");
  EXPECT_EQ(pass(request, 1U, 9U, 7U), "B .X.....");
  EXPECT_EQ(pass(request, 2U, 9U, 7U), "B .XXX...");
  EXPECT_EQ(pass(request, 3U, 9U, 7U), "A ....XX.");
  EXPECT_EQ(pass(request, 4U, 9U, 7U), "A ..X.XX."); // like the first row
  EXPECT_EQ(pass(request, 5U, 9U, 7U), "B .X.X...");
}

TEST(SelectPassTest, test_order_of_the_colors_with_an_odd_number_of_rows) {
  KnitRequest request = {draw({"X.", "XX", ".."}), settings(10U, 11U, 40U)};
  request.settings.ribber = true;
  std::string colors;
  for (uint32_t i = 0U; i < 14U; i++) {
    colors += pass(request, i, 10U, 2U)[0];
  }
  EXPECT_EQ(colors, "ABBAABBAABBAAB");
  EXPECT_EQ(pass(request, 6U, 10U, 2U), "B .."); // row 3 is the same as row 0
  EXPECT_EQ(pass(request, 7U, 10U, 2U), "A XX");
}

// Around the pattern, all needles in work knit the background
TEST(SelectPassTest, test_ribber_background) {
  KnitRequest request = {draw(FLAG), settings(50U, 60U, 4U)};
  request.settings.ribber = true;
  EXPECT_EQ(pass(request, 0U, 48U, 15U), "A ..XXX.XXXXXXX..");
  EXPECT_EQ(pass(request, 1U, 48U, 15U), "B .....X.........");
  EXPECT_EQ(pass(request, 0U, 0U, 50U), "A " + std::string(50, '.'));
  EXPECT_EQ(pass(request, 0U, 61U, 139U), "A " + std::string(139, '.'));
}

TEST(SelectPassTest, test_continue) {
  JobSettings single = settings(10U, 14U, 40U);
  single.startRow = 7U;
  EXPECT_EQ(startPass(single), 7U);
  JobSettings ribber = single;
  ribber.ribber = true;
  EXPECT_EQ(startPass(ribber), 14U);
  ribber.secondPass = true;
  EXPECT_EQ(startPass(ribber), 15U);
}

// Knitting

class Esp32P4PatternJobTest : public Esp32P4SessionTest {
protected:
  static constexpr int LEFT_SIDE = -26;
  static constexpr int RIGHT_SIDE = 224;

  static Err_t start(const Pattern &pattern, const JobSettings &jobSettings) {
    return startPatternJob(std::unique_ptr<const KnitRequest>(new KnitRequest{pattern, jobSettings}));
  }

  // The first pass starts between the end of the needle bed and the turn mark
  void enter() {
    carriageNeedle = -20;
    moveTo(RIGHT_SIDE);
  }

  void pass(int count = 1) {
    for (int i = 0; i < count; i++) {
      moveTo(carriageNeedle > 100 ? LEFT_SIDE : RIGHT_SIDE);
    }
  }

  static std::vector<uint8_t> currentLine() {
    const uint8_t *line = GlobalKnitter::getJob().line;
    return line == nullptr ? std::vector<uint8_t>() : std::vector<uint8_t>(line, line + MAX_LINE_BUFFER_LEN);
  }

  static std::vector<uint8_t> expectedLine(const Pattern &pattern, const JobSettings &jobSettings, uint32_t row) {
    std::vector<uint8_t> line(MAX_LINE_BUFFER_LEN);
    selectNeedles({pattern, jobSettings}, row, line.data());
    return line;
  }

  // The AYAB app, single bed or "Ribber: Classic" with two colors. It answers at
  // once, sends the image from the bottom to the top, and an empty line at the end.
  void startFromPc(Machine_t machine, const Pattern &image, bool mirrored, bool ribber) {
    reqInit(machine);
    bool started = false;
    afterStep = [this, image, mirrored, ribber, started]() mutable {
      if (!started && GlobalFsm::getState() == OpState::ready) {
        started = true;
        receive(AYAB_API::reqStart, {0U, 199U, 0U});
        loop();
      }
      if (GlobalFsm::getState() != OpState::knit || !GlobalKnitter::getJob().lineRequested) {
        return;
      }
      const uint8_t line = GlobalKnitter::getJob().lineNumber;
      const uint8_t row = ribber ? line / 2U : line;
      const bool last = row == image.height();
      const uint8_t color = ribber && !last ? std::vector<uint8_t>{0U, 1U, 1U, 0U}[line % 4U] : 0U;
      const bool background = ribber && !last && color == 0U;
      std::vector<uint8_t> message = {line, color, static_cast<uint8_t>(last)};
      message.resize(3U + 25U, background ? 0xFFU : 0x00U);
      for (uint16_t x = 0U; x < image.width() && !last; x++) {
        const int needle = (200 - image.width() + 1) / 2 + x;
        const uint16_t column = mirrored ? static_cast<uint16_t>(image.width() - 1U - x) : x;
        if (image.get(column, static_cast<uint16_t>(image.height() - 1U - row))) {
          message[static_cast<size_t>(3 + needle / 8)] ^= static_cast<uint8_t>(1U << (needle % 8));
        }
      }
      receive(AYAB_API::cnfLine, message);
    };
  }
};

constexpr int Esp32P4PatternJobTest::LEFT_SIDE;
constexpr int Esp32P4PatternJobTest::RIGHT_SIDE;

struct PcComparison {
  Machine_t machine;
  bool mirrored;
  bool ribber;
};

class Esp32P4SameAsPcTest : public Esp32P4PatternJobTest, public WithParamInterface<PcComparison> {};

TEST_P(Esp32P4SameAsPcTest, test_same_solenoids_at_every_needle) {
  constexpr uint16_t ROWS = 7U;
  Pattern pattern(61U, ROWS);
  for (uint16_t y = 0U; y < ROWS; y++) {
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      pattern.set(x, y, (x * 7U + y * 13U + x * y) % 11U < 4U);
    }
  }

  const int passes = GetParam().ribber ? 2 * ROWS : ROWS;
  startFromPc(GetParam().machine, pattern, GetParam().mirrored, GetParam().ribber);
  enter();
  pass(passes + 1);
  afterStep = nullptr;
  const std::vector<uint16_t> pcTrace = trace;
  ASSERT_EQ(status().view, DisplayView::finished);
  ASSERT_GT(std::set<uint16_t>(pcTrace.begin(), pcTrace.end()).size(), 100U); // the pattern does use the solenoids

  trace.clear();
  GlobalFsm::init();
  GlobalKnitter::init();
  ASSERT_EQ(start(pattern, {GetParam().machine, 0U, 199U, false, GetParam().mirrored, ROWS, 0U, GetParam().ribber, false}),
            ErrorCode::success);
  enter();
  pass(passes + 1);
  EXPECT_EQ(trace, pcTrace);
}

INSTANTIATE_TEST_SUITE_P(Machines, Esp32P4SameAsPcTest,
                         Values(PcComparison{Machine_t::Kh910, false, false}, PcComparison{Machine_t::Kh910, true, false},
                                PcComparison{Machine_t::Kh930, false, false}, PcComparison{Machine_t::Kh930, true, false},
                                PcComparison{Machine_t::Kh910, false, true}, PcComparison{Machine_t::Kh910, true, true},
                                PcComparison{Machine_t::Kh930, false, true}, PcComparison{Machine_t::Kh930, true, true}));

TEST_F(Esp32P4PatternJobTest, test_every_row) {
  constexpr uint32_t ROWS = 300U; // the line number has only 8 bits
  const Pattern pattern = draw(FLAG);
  const JobSettings jobSettings = {Machine_t::Kh930, 80U, 119U, true, false, ROWS, 0U, false, false};
  ASSERT_EQ(start(pattern, jobSettings), ErrorCode::success);
  EXPECT_TRUE(isPatternJobActive());
  carriageNeedle = -20;
  moveTo(20);
  for (uint32_t row = 0U; row < ROWS; row++) {
    ASSERT_EQ(currentLine(), expectedLine(pattern, jobSettings, row)) << row;
    ASSERT_FALSE(GlobalKnitter::getJob().lastLine);
    pass();
  }
  EXPECT_TRUE(GlobalKnitter::getJob().lastLine);
  EXPECT_EQ(currentLine(), std::vector<uint8_t>(MAX_LINE_BUFFER_LEN, 0xFFU));
  EXPECT_TRUE(isPatternJobActive());
  pass();
  EXPECT_FALSE(isPatternJobActive());
  EXPECT_EQ(status().view, DisplayView::finished);
}

TEST_F(Esp32P4PatternJobTest, test_continue_at_a_later_row) {
  const Pattern pattern = draw(FLAG);
  const JobSettings jobSettings = {Machine_t::Kh930, 80U, 119U, false, false, 10U, 7U, false, false};
  ASSERT_EQ(start(pattern, jobSettings), ErrorCode::success);
  carriageNeedle = -20;
  moveTo(20);
  for (uint32_t row = 7U; row < 10U; row++) {
    EXPECT_EQ(currentLine(), expectedLine(pattern, jobSettings, row));
    pass();
  }
  EXPECT_TRUE(GlobalKnitter::getJob().lastLine);
}

// After a stop at the right side, the row has got only its first color
TEST_F(Esp32P4PatternJobTest, test_continue_with_the_second_color) {
  const KnitRequest request = {draw(FLAG), {Machine_t::Kh910, 80U, 119U, false, false, 10U, 7U, true, true}};
  ASSERT_EQ(start(request.pattern, request.settings), ErrorCode::success);
  carriageNeedle = 224;
  moveTo(150);
  for (uint32_t number = 15U; number < 20U; number++) {
    std::vector<uint8_t> expected(MAX_LINE_BUFFER_LEN);
    selectPass(request, number, expected.data());
    ASSERT_EQ(currentLine(), expected) << number;
    pass();
  }
  EXPECT_TRUE(GlobalKnitter::getJob().lastLine);
}

TEST_F(Esp32P4PatternJobTest, test_second_job) {
  const Pattern pattern = draw(FLAG);
  const JobSettings jobSettings = {Machine_t::Kh930, 80U, 119U, false, false, 2U, 0U, false, false};
  for (int job = 0; job < 2; job++) {
    ASSERT_EQ(start(pattern, jobSettings), ErrorCode::success);
    enter();
    EXPECT_EQ(currentLine(), expectedLine(pattern, jobSettings, 1U));
    pass(2);
    EXPECT_FALSE(isPatternJobActive());
  }
}

TEST_F(Esp32P4PatternJobTest, test_invalid_settings) {
  const Pattern pattern = draw(FLAG);
  EXPECT_EQ(start(pattern, {Machine_t::NoMachine, 80U, 119U, false, false, 4U, 0U, false, false}), ErrorCode::no_machine_type);
  EXPECT_EQ(start(pattern, {Machine_t::Kh930, 80U, 200U, false, false, 4U, 0U, false, false}), ErrorCode::needle_value_invalid);
  EXPECT_EQ(start(pattern, {Machine_t::Kh270, 80U, 112U, false, false, 4U, 0U, false, false}), ErrorCode::needle_value_invalid);
  EXPECT_EQ(start(pattern, {Machine_t::Kh930, 80U, 80U, false, false, 4U, 0U, false, false}), ErrorCode::needle_value_invalid);
  EXPECT_NE(start(pattern, {Machine_t::Kh930, 80U, 119U, false, false, 0U, 0U, false, false}), ErrorCode::success);
  EXPECT_NE(start(pattern, {Machine_t::Kh930, 80U, 119U, false, false, 4U, 4U, false, false}), ErrorCode::success);
  EXPECT_NE(startPatternJob(nullptr), ErrorCode::success);
  EXPECT_FALSE(isPatternJobActive());
  loop();
  EXPECT_EQ(GlobalFsm::getState(), OpState::wait_for_machine);
}

TEST_F(Esp32P4PatternJobTest, test_not_possible_during_a_job_of_the_pc) {
  const Pattern pattern = draw(FLAG);
  prepareJob();
  EXPECT_EQ(start(pattern, settings(80U, 119U, 4U)), ErrorCode::wrong_machine_state);
  startJob(80U, 119U);
  EXPECT_EQ(start(pattern, settings(80U, 119U, 4U)), ErrorCode::wrong_machine_state);
  EXPECT_FALSE(isPatternJobActive());
  EXPECT_EQ(GlobalFsm::getState(), OpState::knit);

  sendLine(0U, 0U, true);
  pass();
  ASSERT_EQ(status().view, DisplayView::finished);
  EXPECT_EQ(start(pattern, settings(80U, 119U, 4U)), ErrorCode::success);
}

TEST_F(Esp32P4PatternJobTest, test_not_possible_during_another_pattern_job) {
  const Pattern pattern = draw(FLAG);
  ASSERT_EQ(start(pattern, settings(80U, 119U, 4U)), ErrorCode::success);
  EXPECT_EQ(start(pattern, settings(80U, 119U, 4U)), ErrorCode::wrong_machine_state);
  enter();
  EXPECT_EQ(start(pattern, settings(80U, 119U, 4U)), ErrorCode::wrong_machine_state);
}

TEST_F(Esp32P4PatternJobTest, test_the_pc_cannot_disturb_the_job) {
  const Pattern pattern = draw(FLAG);
  const JobSettings jobSettings = settings(80U, 119U, 4U);
  ASSERT_EQ(start(pattern, jobSettings), ErrorCode::success);
  reqInit(Machine_t::Kh910);
  EXPECT_EQ(GlobalKnitter::getMachineType(), Machine_t::Kh930);
  receive(AYAB_API::reqTest, {});
  EXPECT_EQ(GlobalFsm::getState(), OpState::init);

  carriageNeedle = -20;
  moveTo(20);
  const uint16_t solenoids = GlobalSolenoids::getSolenoids();
  const std::vector<uint8_t> line = currentLine();
  reqInit(Machine_t::Kh910);
  receive(AYAB_API::reqStart, {0U, 199U, 0U});
  sendLine(0U);
  sendLine(1U);
  receive(AYAB_API::reqTest, {});
  receive(AYAB_API::setAllCmd, {0x12U, 0x34U});
  receive(AYAB_API::quitCmd, {});
  EXPECT_EQ(GlobalFsm::getState(), OpState::knit);
  EXPECT_EQ(GlobalKnitter::getMachineType(), Machine_t::Kh930);
  EXPECT_EQ(GlobalSolenoids::getSolenoids(), solenoids);
  EXPECT_EQ(currentLine(), line);

  pass(5);
  ASSERT_FALSE(isPatternJobActive());
  reqInit(Machine_t::Kh910);
  EXPECT_EQ(GlobalKnitter::getMachineType(), Machine_t::Kh910);
  EXPECT_EQ(GlobalFsm::getState(), OpState::init);
}

TEST_F(Esp32P4PatternJobTest, test_stop) {
  ASSERT_EQ(start(draw(FLAG), settings(80U, 119U, 4U)), ErrorCode::success);
  enter();
  stopPatternJob();
  EXPECT_FALSE(isPatternJobActive());
  EXPECT_EQ(GlobalSolenoids::getSolenoids(), 0x0000U); // without current
  trace.clear();
  pass(2);
  EXPECT_EQ(GlobalFsm::getState(), OpState::wait_for_machine);
  EXPECT_EQ(trace, std::vector<uint16_t>(trace.size(), 0x0000U));
}

TEST_F(Esp32P4PatternJobTest, test_stop_does_not_affect_a_job_of_the_pc) {
  startJob(80U, 119U);
  stopPatternJob();
  loop();
  EXPECT_EQ(GlobalFsm::getState(), OpState::knit);
}

// Display

TEST_F(Esp32P4PatternJobTest, test_display_shows_the_progress) {
  ASSERT_EQ(start(draw(FLAG), {Machine_t::Kh930, 80U, 119U, false, false, 10U, 7U, false, false}), ErrorCode::success);
  loop();
  EXPECT_EQ(status().view, DisplayView::findCarriage);
  EXPECT_TRUE(status().patternJob);
  EXPECT_EQ(status().totalRows, 10U);
  EXPECT_EQ(status().row, 0U);
  carriageNeedle = -20;
  moveTo(20);
  for (uint32_t row = 8U; row <= 10U; row++) {
    EXPECT_EQ(status().view, DisplayView::knitting);
    EXPECT_EQ(status().row, row);
    pass();
  }
  EXPECT_EQ(status().view, DisplayView::lastPass);
  EXPECT_EQ(status().row, 10U);
  pass();
  for (int i = 0; i < 2; i++) {
    EXPECT_EQ(status().view, DisplayView::finished);
    EXPECT_EQ(status().row, 10U);
    EXPECT_TRUE(status().patternJob);
    EXPECT_EQ(status().totalRows, 10U);
    pass();
  }

  startJob(80U, 119U);
  EXPECT_FALSE(status().patternJob);
  EXPECT_EQ(status().totalRows, 0U);
  EXPECT_EQ(status().row, 1U);
}

TEST_F(Esp32P4PatternJobTest, test_display_with_the_ribber) {
  ASSERT_EQ(start(draw(FLAG), {Machine_t::Kh910, 80U, 119U, false, false, 10U, 6U, true, false}), ErrorCode::success);
  loop();
  EXPECT_EQ(status().view, DisplayView::findCarriage);
  EXPECT_TRUE(status().ribber);
  EXPECT_FALSE(status().secondPass);
  carriageNeedle = -20;
  moveTo(20);
  const std::string yarns = "AABBAABBA"; // the first pass only selects needles
  for (uint32_t i = 0U; i < 8U; i++) {
    EXPECT_EQ(status().view, DisplayView::knitting);
    EXPECT_EQ(status().row, 7U + i / 2U);
    EXPECT_EQ(status().secondPass, i % 2U == 1U);
    EXPECT_TRUE(status().severalColors);
    EXPECT_EQ('A' + status().color, yarns[i]) << i;
    EXPECT_EQ(status().yarnChange, i > 0U && yarns[i] != yarns[i - 1U]) << i;
    if (status().yarnChange) {
      EXPECT_LT(carriageNeedle, 0); // the color changer is at the left side
    }
    pass();
  }
  EXPECT_EQ(status().view, DisplayView::lastPass);
  EXPECT_EQ(status().row, 10U);
  EXPECT_EQ('A' + status().color, yarns[8]);
  EXPECT_TRUE(status().yarnChange);
  pass();
  EXPECT_EQ(status().view, DisplayView::finished);
  EXPECT_EQ(status().row, 10U);
  EXPECT_EQ(status().totalRows, 10U);

  startJob(80U, 119U);
  EXPECT_FALSE(status().ribber);
  EXPECT_FALSE(status().secondPass);
  EXPECT_FALSE(status().severalColors);
}

TEST_F(Esp32P4PatternJobTest, test_display_continues_with_the_second_color) {
  ASSERT_EQ(start(draw(FLAG), {Machine_t::Kh910, 80U, 119U, false, false, 10U, 6U, true, true}), ErrorCode::success);
  loop();
  EXPECT_EQ(status().view, DisplayView::findCarriage);
  EXPECT_TRUE(status().secondPass); // has to start at the right side
  EXPECT_EQ(status().color, 0U);
  carriageNeedle = 224;
  moveTo(150);
  EXPECT_EQ(status().row, 7U);
  EXPECT_TRUE(status().secondPass);
  // The needles of the first color have been selected before the stop
  EXPECT_EQ(status().color, 0U);
  EXPECT_FALSE(status().yarnChange);
  pass();
  EXPECT_EQ(status().row, 8U);
  EXPECT_FALSE(status().secondPass);
  EXPECT_EQ(status().color, 1U);
  EXPECT_TRUE(status().yarnChange);
}

// The yarn is needed before the carriage reaches the needles
TEST_F(Esp32P4PatternJobTest, test_display_shows_the_first_yarn) {
  const std::string yarns = "AABB"; // row 1, row 1 with its second color, row 2, ...
  for (uint32_t i = 0U; i < 4U; i++) {
    ASSERT_EQ(start(draw(FLAG), {Machine_t::Kh910, 80U, 119U, false, false, 10U, i / 2U, true, i % 2U == 1U}),
              ErrorCode::success);
    loop();
    EXPECT_EQ(status().view, DisplayView::findCarriage);
    EXPECT_EQ('A' + status().color, yarns[i]) << i;
    stopPatternJob();
    loop();
  }
}

TEST_F(Esp32P4PatternJobTest, test_stop_button) {
  ASSERT_EQ(start(draw(FLAG), settings(80U, 119U, 4U)), ErrorCode::success);
  enter();
  status();
  execute({DisplayAction::stopPattern, 0U});
  loop();
  EXPECT_FALSE(isPatternJobActive());
  EXPECT_EQ(status().view, DisplayView::idle);
  EXPECT_FALSE(status().patternJob);
  EXPECT_EQ(status().row, 0U);

  startJob(80U, 119U);
  execute({DisplayAction::stopPattern, 0U});
  loop();
  EXPECT_EQ(GlobalFsm::getState(), OpState::knit); // only the PC can stop its job
}

TEST_F(Esp32P4PatternJobTest, test_no_hardware_test_during_the_job) {
  ASSERT_EQ(start(draw(FLAG), settings(80U, 119U, 4U)), ErrorCode::success);
  execute({DisplayAction::startTest, 0U}); // even before the next run of the main loop
  loop();
  EXPECT_EQ(GlobalFsm::getState(), OpState::init);
  enter();
  execute({DisplayAction::startTest, 0U});
  loop();
  EXPECT_EQ(GlobalFsm::getState(), OpState::knit);
}

TEST_F(Esp32P4PatternJobTest, test_refused_pc_is_no_error_of_the_job) {
  ASSERT_EQ(start(draw(FLAG), settings(80U, 119U, 4U)), ErrorCode::success);
  reqInit(Machine_t::Kh930);
  EXPECT_EQ(status().error, ErrorCode::success);
}
