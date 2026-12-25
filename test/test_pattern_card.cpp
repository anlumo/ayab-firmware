/*!
 * \file test_pattern_card.cpp
 * \brief Tests for patterns on an SD card. They need LVGL to decode PNG images.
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

#include <cstdio>
#include <string>
#include <vector>

#include <sys/stat.h>
#include <unistd.h>

#include <patterns/card.h>
#include <patterns/image.h>

static std::vector<uint8_t> readImage(const std::string &name) {
  std::vector<uint8_t> content(1U << 20U);
  FILE *file = fopen((std::string(TEST_IMAGES) + "/" + name).c_str(), "rb");
  EXPECT_NE(file, nullptr) << name;
  if (file == nullptr) {
    return {};
  }
  content.resize(fread(content.data(), 1U, content.size(), file));
  fclose(file);
  return content;
}

static std::string rows(const Pattern &pattern) {
  std::string text;
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      text += pattern.get(x, y) ? 'X' : '.';
    }
    text += '/';
  }
  return text;
}

static const char *const IMAGE = "X...../XX...X/..X.../....XX/";

TEST(PatternImageTest, test_formats) {
  for (const char *name : {"black_white.png", "gray.png", "red_yellow.png", "palette.png", "transparent.png",
                           "interlaced.png", "binary.pbm"}) {
    StoredPattern result = {7U, "Old", Technique::slip, Pattern()};
    ASSERT_TRUE(decodeImage(readImage(name), &result)) << name;
    EXPECT_EQ(rows(result.pattern), IMAGE) << name;
    EXPECT_EQ(result.technique, Technique::twoColors) << name;
    EXPECT_EQ(result.id, 0U) << name;
  }
}

TEST(PatternImageTest, test_size) {
  StoredPattern result = {0U, "Old", Technique::slip, Pattern(3U, 3U)};
  EXPECT_FALSE(decodeImage(readImage("too_wide.png"), &result));
  EXPECT_FALSE(decodeImage(readImage("too_high.png"), &result));
  EXPECT_EQ(result.name, "Old");
  EXPECT_EQ(result.pattern.width(), 3U);
  EXPECT_TRUE(decodeImage(readImage("largest.png"), &result));
  EXPECT_EQ(result.pattern.width(), MAX_PATTERN_WIDTH);
  EXPECT_EQ(result.pattern.height(), MAX_PATTERN_HEIGHT);
  EXPECT_FALSE(result.pattern.get(0U, 0U)); // white
}

// The decoder of LVGL refuses them. It only has memory for 4 bytes per pixel.
TEST(PatternImageTest, test_16_bits_per_channel) {
  StoredPattern result = {};
  EXPECT_FALSE(decodeImage(readImage("16_bits.png"), &result));
}

TEST(PatternImageTest, test_damaged) {
  StoredPattern result = {};
  EXPECT_FALSE(decodeImage({}, &result));
  EXPECT_FALSE(decodeImage(readImage("photo.jpg"), &result));
  for (const char *name : {"palette.png", "interlaced.png", "transparent.png", "binary.pbm"}) {
    const std::vector<uint8_t> file = readImage(name);
    const size_t end = std::string(name) == "binary.pbm" ? file.size() : file.size() - 12U; // without IEND
    for (size_t size = 0U; size < end; size++) {
      EXPECT_FALSE(decodeImage({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size)}, &result))
          << name << " " << size;
    }
    // Must not crash, whatever the result is
    for (size_t i = 0U; i < file.size(); i++) {
      for (uint8_t change : {0x01U, 0x80U, 0xFFU}) {
        std::vector<uint8_t> damaged = file;
        damaged[i] ^= change;
        decodeImage(damaged, &result);
      }
    }
  }
}

class PatternCardTest : public ::testing::Test {
protected:
  void SetUp() override {
    char name[] = "/tmp/ayab_card_XXXXXX";
    s_directory = mkdtemp(name);
    s_inserted = true;
    s_mounted = 0;
  }

  void TearDown() override {
    EXPECT_EQ(system(("rm -r '" + s_directory + "'").c_str()), 0);
    EXPECT_EQ(s_mounted, 0);
  }

  static bool mount() {
    s_mounted += s_inserted ? 1 : 0;
    return s_inserted;
  }
  static void unmount() { s_mounted--; }

  static void addFolder(const std::string &name) { ASSERT_EQ(mkdir((s_directory + "/" + name).c_str(), 0700), 0); }

  static void add(const std::string &image, const std::string &name) {
    const std::vector<uint8_t> content = readImage(image);
    FILE *file = fopen((s_directory + "/" + name).c_str(), "wb");
    ASSERT_NE(file, nullptr);
    fwrite(content.data(), 1U, content.size(), file);
    fclose(file);
  }

  /// Names of all patterns, "-" for an unusable image
  static std::string readAll(CardReader *reader) {
    std::string names;
    for (;;) {
      StoredPattern pattern = {};
      switch (reader->readNext(&pattern)) {
      case CardResult::pattern:
        EXPECT_EQ(rows(pattern.pattern), IMAGE);
        EXPECT_EQ(pattern.id, 0U);
        names += pattern.name + "/";
        break;
      case CardResult::unusable:
        names += "-/";
        break;
      case CardResult::finished:
        return names;
      default:
        return names + "removed";
      }
    }
  }

  static std::string s_directory;
  static bool s_inserted;
  static int s_mounted;
};

std::string PatternCardTest::s_directory;
bool PatternCardTest::s_inserted;
int PatternCardTest::s_mounted;

TEST_F(PatternCardTest, test_images_in_alphabetical_order) {
  add("gray.png", "rose.png");
  add("palette.png", "Anchor.PNG");
  add("binary.pbm", "leaf.small.pbm");
  add("gray.png", "notes.txt");
  add("gray.png", ".hidden.png");
  add("gray.png", "._rose.png"); // created by macOS
  CardReader reader(s_directory, mount, unmount);
  ASSERT_TRUE(reader.open(""));
  EXPECT_EQ(s_mounted, 1);
  EXPECT_TRUE(reader.folders().empty());
  EXPECT_EQ(readAll(&reader), "Anchor/leaf.small/rose/");
  EXPECT_EQ(s_mounted, 0); // the card can be removed now
}

TEST_F(PatternCardTest, test_unusable_images) {
  add("too_wide.png", "a.png");
  add("photo.jpg", "b.jpg");
  add("photo.jpg", "c.png");
  add("gray.png", "d.png");
  CardReader reader(s_directory, mount, unmount);
  ASSERT_TRUE(reader.open(""));
  EXPECT_EQ(readAll(&reader), "-/-/-/d/");
}

TEST_F(PatternCardTest, test_very_large_file) {
  add("gray.png", "a.png");
  ASSERT_EQ(truncate((s_directory + "/a.png").c_str(), 50000000), 0);
  CardReader reader(s_directory, mount, unmount);
  ASSERT_TRUE(reader.open(""));
  EXPECT_EQ(readAll(&reader), "-/");
}

TEST_F(PatternCardTest, test_folders) {
  addFolder("winter");
  addFolder("Baby");
  addFolder("Baby/Socks");
  addFolder(".Trashes");
  addFolder("System Volume Information");
  addFolder("folder.png");
  add("gray.png", "Baby/bear.png");
  add("gray.png", "Baby/Socks/dots.png");
  CardReader reader(s_directory, mount, unmount);
  ASSERT_TRUE(reader.open(""));
  EXPECT_EQ(reader.folders(), (std::vector<std::string>{"Baby", "folder.png", "winter"}));
  EXPECT_EQ(readAll(&reader), "");
  ASSERT_TRUE(reader.open("Baby"));
  EXPECT_EQ(reader.folders(), std::vector<std::string>{"Socks"});
  EXPECT_EQ(readAll(&reader), "bear/");
  ASSERT_TRUE(reader.open("Baby/Socks"));
  EXPECT_EQ(readAll(&reader), "dots/");
  EXPECT_FALSE(reader.open("missing"));
}

// The fonts of the display only have ASCII characters
TEST_F(PatternCardTest, test_names) {
  add("gray.png", "Blüten_Ä.png");
  add("gray.png", "a very long name for a small pattern.png");
  add("gray.png", "été.png");
  CardReader reader(s_directory, mount, unmount);
  ASSERT_TRUE(reader.open(""));
  EXPECT_EQ(readAll(&reader), "a very long name for a s/Blueten_Ae/_t_/");
}

TEST_F(PatternCardTest, test_no_card) {
  s_inserted = false;
  CardReader reader(s_directory, mount, unmount);
  EXPECT_FALSE(reader.open(""));
  StoredPattern pattern = {};
  EXPECT_EQ(reader.readNext(&pattern), CardResult::finished);
  s_inserted = true;
  EXPECT_TRUE(reader.open(""));
}

TEST_F(PatternCardTest, test_card_is_removed) {
  add("gray.png", "a.png");
  add("gray.png", "b.png");
  add("gray.png", "c.png");
  CardReader reader(s_directory, mount, unmount);
  ASSERT_TRUE(reader.open(""));
  ASSERT_EQ(std::remove((s_directory + "/b.png").c_str()), 0);
  EXPECT_EQ(readAll(&reader), "a/removed"); // does not wait for all other files
  EXPECT_EQ(s_mounted, 0);
}

TEST_F(PatternCardTest, test_close_early) {
  add("gray.png", "a.png");
  {
    CardReader reader(s_directory, mount, unmount);
    ASSERT_TRUE(reader.open(""));
    ASSERT_TRUE(reader.open("")); // again
    EXPECT_EQ(s_mounted, 1);
    reader.close();
    EXPECT_EQ(s_mounted, 0);
    EXPECT_EQ(readAll(&reader), "");
    ASSERT_TRUE(reader.open(""));
  }
  EXPECT_EQ(s_mounted, 0);
}
