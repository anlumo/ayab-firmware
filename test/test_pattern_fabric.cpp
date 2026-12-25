/*!
 * \file test_pattern_fabric.cpp
 * \brief Tests for the preview of the knitted piece.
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
#include <string>
#include <vector>

#include <com.h>
#include <patterns/fabric.h>

constexpr uint16_t EMPTY = 0x07E0U; // green, not used by the yarns
constexpr int32_t SIZES[][2] = {{7, 5}, {14, 10}, {28, 20}};

static Pattern draw(const std::vector<std::string> &rows) {
  Pattern pattern(static_cast<uint16_t>(rows[0].size()), static_cast<uint16_t>(rows.size()));
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      pattern.set(x, y, rows[y][x] == 'X');
    }
  }
  return pattern;
}

static KnitRequest request(const std::vector<std::string> &rows, uint8_t needles, uint32_t numRows,
                           bool mirrored = false, bool repeat = false) {
  return {draw(rows),
          {Machine_t::Kh910, 10U, static_cast<uint8_t>(9U + needles), repeat, mirrored, numRows, 0U, false, false}};
}

struct Image {
  int32_t width;
  int32_t height;
  std::vector<uint16_t> pixels;

  /// \param y Counted from the bottom, like the rows
  uint16_t at(int32_t x, int32_t y) const { return pixels.at(static_cast<size_t>((height - 1 - y) * width + x)); }
};

// Yarn A is red, yarn B is blue
static Image render(const KnitRequest &request, const int32_t *size, int32_t width, int32_t height, int32_t left = 0,
                    int32_t bottom = 0, YarnColors yarns = {0xFF0000U, 0x0000FFU}) {
  Image image = {width, height, std::vector<uint16_t>(static_cast<size_t>(width * height), 0x1234U)};
  Fabric(request).draw({size[0], size[1], left, bottom, yarns, 0x00FF00U}, image.pixels.data(), width, height);
  return image;
}

static Image renderAll(const KnitRequest &request, const int32_t *size) {
  const Fabric fabric(request);
  return render(request, size, fabric.width(size[0]), fabric.height(size[1]));
}

static char yarnAt(const Image &image, int32_t x, int32_t y) {
  const uint16_t color = image.at(x, y);
  return color == EMPTY ? ' ' : (color >> 11U) > (color & 31U) ? '.' : 'X';
}

/// The stitches of one row, from the left to the right
static std::string row(const Image &image, const int32_t *size, int32_t number) {
  std::string text;
  for (int32_t x = size[0] / 2; x < image.width; x += size[0]) {
    text += yarnAt(image, x, number * size[1] + size[1] / 2);
  }
  return text;
}

TEST(FabricTest, test_size) {
  const Fabric fabric(request({"X"}, 100U, 30U));
  EXPECT_EQ(fabric.width(14), 1400);
  EXPECT_EQ(fabric.height(10), 310); // the tips of the last row are above it
}

// Seen from the other side than the needles
TEST(FabricTest, test_knit_side) {
  for (const auto &size : SIZES) {
    const Image image = renderAll(request({"X...", "XX.."}, 4U, 3U), size);
    EXPECT_EQ(row(image, size, 0), "..XX"); // knitted first
    EXPECT_EQ(row(image, size, 1), "...X");
    EXPECT_EQ(row(image, size, 2), "..XX");
    const Image mirrored = renderAll(request({"X...", "XX.."}, 4U, 3U, true), size);
    EXPECT_EQ(row(mirrored, size, 0), "XX..");
    EXPECT_EQ(row(mirrored, size, 1), "X...");
  }
}

TEST(FabricTest, test_position_like_on_the_needles) {
  const Image once = renderAll(request({"XX."}, 8U, 1U), SIZES[1]);
  EXPECT_EQ(row(once, SIZES[1], 0), "...XX..."); // needles: ...XX...
  const Image repeated = renderAll(request({"XX."}, 7U, 1U, false, true), SIZES[1]);
  std::string needles;
  uint8_t line[MAX_LINE_BUFFER_LEN];
  selectNeedles(request({"XX."}, 7U, 1U, false, true), 0U, line);
  for (int needle = 10; needle < 17; needle++) {
    needles += (line[needle / 8] & (1 << (needle % 8))) == 0 ? 'X' : '.';
  }
  std::reverse(needles.begin(), needles.end());
  EXPECT_EQ(row(repeated, SIZES[1], 0), needles);
}

// Both sides of a stitch go up to the outside, like the letter V
TEST(FabricTest, test_shape_of_a_stitch) {
  for (const auto &size : SIZES) {
    const Image image = renderAll(request({"...", ".X.", "..."}, 3U, 3U), size);
    const auto lowest = [&](int32_t x) {
      int32_t y = 0;
      while (yarnAt(image, size[0] + x, y) != 'X') {
        y++;
      }
      return y;
    };
    const int32_t middle = size[0] / 2;
    EXPECT_EQ(lowest(middle), size[1]) << size[0];
    EXPECT_EQ(lowest(0), 2 * size[1]);
    for (int32_t x = 0; x < middle; x++) {
      EXPECT_GE(lowest(x), lowest(x + 1));
      EXPECT_EQ(lowest(x), lowest(size[0] - 1 - x));
    }
  }
}

TEST(FabricTest, test_no_gaps) {
  for (const auto &size : SIZES) {
    const Image image = renderAll(request({"X.", ".X"}, 6U, 5U, false, true), size);
    for (int32_t x = 0; x < image.width; x++) {
      for (int32_t y = size[1]; y < 5 * size[1]; y++) {
        ASSERT_NE(image.at(x, y), EMPTY) << x << " " << y;
      }
    }
    EXPECT_EQ(image.at(0, 0), EMPTY); // between the tips
    EXPECT_EQ(image.at(size[0] / 2, image.height - 1), EMPTY);
  }
}

TEST(FabricTest, test_any_part) {
  const KnitRequest piece = request({"X..", "XX.", "..X", "X.X"}, 20U, 30U, false, true);
  for (const auto &size : SIZES) {
    const Image all = renderAll(piece, size);
    for (int32_t left : {-30, -1, 0, 5, 40, all.width - 20}) {
      for (int32_t bottom : {-25, -1, 0, 3, 33, all.height - 20}) {
        const Image part = render(piece, size, 50, 40, left, bottom);
        for (int32_t x = 0; x < part.width; x++) {
          for (int32_t y = 0; y < part.height; y++) {
            const bool outside =
                left + x < 0 || left + x >= all.width || bottom + y < 0 || bottom + y >= all.height;
            ASSERT_EQ(part.at(x, y), outside ? EMPTY : all.at(left + x, bottom + y))
                << left << " " << bottom << " " << x << " " << y;
          }
        }
      }
    }
  }
}

// Otherwise a black or white area would not look like stitches
TEST(FabricTest, test_shape_is_visible_with_every_color) {
  for (uint32_t color : {0x000000U, 0x1A1A1CU, 0x808080U, 0xFFFFFFU}) {
    const Image image = render(request({"."}, 10U, 10U), SIZES[1], 60, 40, 28, 30, {color, color});
    int32_t darkest = 63;
    int32_t brightest = 0;
    for (uint16_t pixel : image.pixels) {
      darkest = std::min(darkest, (pixel >> 5) & 63);
      brightest = std::max(brightest, (pixel >> 5) & 63);
    }
    EXPECT_GE(brightest - darkest, 6) << color;
  }
}
