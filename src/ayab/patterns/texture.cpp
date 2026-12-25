/*!
 * \file texture.cpp
 * \brief Draw the texture of tuck and slip patterns.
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

#include "texture.h"

#include <algorithm>
#include <cmath>

#include "../com.h"

// Each row is one strand of yarn. The base of a row is where it has been pulled
// through the loops of the row before.
//
// - Knitted stitch: the yarn goes up to the next row that is knitted by this
//   needle. This is more than one row if the needle holds the stitch.
// - Tuck: the yarn lies on the needle, too. It goes up to the same point, in
//   front of the stitch.
// - Slip: the yarn passes in front of the stitch without touching the needle.
//
// A stitch cannot become as long as the rows that it is held for, so the rows
// around it are pulled together.

// Stitches are not drawn any longer than this
constexpr int32_t MAX_HELD_ROWS = 8;

// Movement of the rows around a held stitch
constexpr float PULL = 0.22F; // rows, for each additional row that it is held
constexpr float PULL_NEIGHBOR = 0.45F;
constexpr int32_t PULL_ROWS = 4; // reach outside of the stitch
constexpr int32_t MAX_PULL = 4;  // rows
constexpr int32_t PULL_UNIT = 256;

// Shape of the yarn, relative to the size of a stitch
constexpr float YARN_THICKNESS = 0.6F;
constexpr float LOOP_OVERLAP = 0.4F;
constexpr float LOOP_CURVE = 0.1F;
constexpr int32_t NUM_SEGMENTS = 24;

// The upper 8 bits of a value are the depth, the lower ones the brightness
constexpr uint16_t VALUE_OUTSIDE = 0U;
constexpr uint16_t VALUE_GAP = 56U; // behind all stitches

// Limits the memory for irregular patterns to about 8 MB, the module has got 32 MB
constexpr size_t MAX_SHAPE_VALUES = 1U << 22U;

enum StitchType : int32_t { knitted, tucked, slipped };

static int32_t divideDown(int32_t a, int32_t b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

/// Movement of a row in `PULL_UNIT`
/// \param heldRows Rows between the held stitch and the next knitted one
/// \param row Relative to the held stitch
static int32_t pullOfStitch(int32_t heldRows, int32_t row) {
  const float half = static_cast<float>(heldRows) / 2.0F;
  const float distance = static_cast<float>(row) - half - 0.5F;
  const float outside = std::max(0.0F, std::fabs(distance) - half);
  const float strength = PULL * static_cast<float>(heldRows - 1) * std::min(std::fabs(distance) / half, 1.0F) *
                         std::max(0.0F, 1.0F - outside / static_cast<float>(PULL_ROWS));
  return static_cast<int32_t>(std::lround((distance > 0.0F ? -strength : strength) * static_cast<float>(PULL_UNIT)));
}

TextureFabric::Shape TextureFabric::createShape(const ShapeKey &key, int32_t stitchWidth, int32_t stitchHeight) {
  const auto width = static_cast<float>(stitchWidth);
  const auto height = static_cast<float>(stitchHeight);
  const float radius = YARN_THICKNESS * height / 2.0F;
  const float overlap = LOOP_OVERLAP * height;

  // Path of the yarn, from the left to the right neighbor
  struct Point {
    float x;
    float y;
    float depth;
  };
  Point path[NUM_SEGMENTS + 1];
  constexpr float PI_F = 3.14159265F;
  for (int32_t i = 0; i <= NUM_SEGMENTS; i++) {
    const float position = static_cast<float>(i) / static_cast<float>(NUM_SEGMENTS) - 0.5F;
    const float angle = 2.0F * PI_F * position;
    const float side = std::fabs(position);
    const auto neighbor = static_cast<float>(position < 0.0F ? key[1] : key[2]);
    const float low = neighbor * side * side * (3.0F - 2.0F * side) - overlap;
    Point &point = path[i];
    if (key[0] == slipped) {
      point = {width * (position + 0.5F), low, 1.5F};
      continue;
    }
    const bool tuck = key[0] == tucked;
    const float high = static_cast<float>(key[3]) + overlap * (tuck ? 0.8F : 1.0F);
    point.x = width * (position + 0.5F + LOOP_CURVE * (tuck ? 0.6F : 1.0F) * std::sin(2.0F * angle));
    point.y = low + (high - low) * (1.0F + std::cos(angle)) / 2.0F;
    // The top and the bottom of a loop are in front, the sides behind them
    point.depth = (1.0F + std::cos(2.0F * angle)) / 2.0F + (tuck ? 0.6F : 0.0F);
  }

  Point low = path[0];
  Point high = path[0];
  for (const Point &point : path) {
    low = {std::min(low.x, point.x), std::min(low.y, point.y), 0.0F};
    high = {std::max(high.x, point.x), std::max(high.y, point.y), 0.0F};
  }
  Shape shape;
  shape.left = static_cast<int32_t>(std::floor(low.x - radius));
  shape.bottom = static_cast<int32_t>(std::floor(low.y - radius));
  shape.width = static_cast<int32_t>(std::ceil(high.x + radius)) - shape.left;
  shape.height = static_cast<int32_t>(std::ceil(high.y + radius)) - shape.bottom;

  // Nearest point of the path for each pixel
  struct Nearest {
    float distance; // squared
    float depth;
  };
  const size_t size = static_cast<size_t>(shape.width) * static_cast<size_t>(shape.height);
  std::vector<Nearest> pixels(size, Nearest{radius * radius, 0.0F});
  for (int32_t i = 0; i < NUM_SEGMENTS; i++) {
    const Point &a = path[i];
    const Point &b = path[i + 1];
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::max(dx * dx + dy * dy, 1e-6F);
    const auto first = [&](float from, float to, int32_t start) {
      return std::max<int32_t>(0, static_cast<int32_t>(std::floor(std::min(from, to) - radius)) - start);
    };
    const auto last = [&](float from, float to, int32_t start, int32_t limit) {
      return std::min(limit, static_cast<int32_t>(std::ceil(std::max(from, to) + radius)) - start);
    };
    const int32_t endX = last(a.x, b.x, shape.left, shape.width);
    const int32_t endY = last(a.y, b.y, shape.bottom, shape.height);
    for (int32_t y = first(a.y, b.y, shape.bottom); y < endY; y++) {
      for (int32_t x = first(a.x, b.x, shape.left); x < endX; x++) {
        const float px = static_cast<float>(x + shape.left) + 0.5F - a.x;
        const float py = static_cast<float>(y + shape.bottom) + 0.5F - a.y;
        const float along = std::min(1.0F, std::max(0.0F, (px * dx + py * dy) / length));
        const float ex = px - along * dx;
        const float ey = py - along * dy;
        const float distance = ex * ex + ey * ey;
        Nearest &pixel = pixels[static_cast<size_t>(y * shape.width + x)];
        if (distance < pixel.distance) {
          pixel = {distance, a.depth + (b.depth - a.depth) * along};
        }
      }
    }
  }

  shape.values.resize(size, VALUE_OUTSIDE);
  for (size_t i = 0U; i < size; i++) {
    const float across = pixels[i].distance / (radius * radius);
    if (across >= 1.0F) {
      continue;
    }
    // Round yarn, and darker at the back
    const float brightness =
        (0.5F + 0.5F * std::min(1.0F, pixels[i].depth)) * (0.45F + 0.55F * std::sqrt(1.0F - across));
    const float depth = pixels[i].depth - 0.3F * std::sqrt(across); // 1.6 at most
    shape.values[i] = static_cast<uint16_t>((static_cast<uint32_t>(1.0F + (depth + 0.3F) * 130.0F) << 8U) |
                                            static_cast<uint32_t>(255.0F * brightness));
  }
  return shape;
}

const TextureFabric::Shape &TextureFabric::findShape(const ShapeKey &key) {
  const auto found = m_shapes.find(key);
  if (found != m_shapes.end()) {
    return found->second;
  }
  if (m_numValues > MAX_SHAPE_VALUES) {
    m_shapes.clear();
    m_numValues = 0U;
  }
  Shape &shape = m_shapes[key];
  shape = createShape(key, m_stitchWidth, m_stitchHeight);
  m_numValues += shape.values.size();
  return shape;
}

// There is an additional row at the bottom, which holds the first one. The yarn
// needs some space at both ends.
int32_t TextureFabric::height(int32_t stitchHeight) const {
  return static_cast<int32_t>(m_request.settings.rows + 3U) * stitchHeight;
}

void TextureFabric::draw(const FabricView &view, uint16_t *pixels, int32_t width, int32_t height) {
  if (view.stitchWidth != m_stitchWidth || view.stitchHeight != m_stitchHeight) {
    m_stitchWidth = view.stitchWidth;
    m_stitchHeight = view.stitchHeight;
    m_shapes.clear();
    m_numValues = 0U;
  }
  const int32_t numColumns = columns();
  const auto numRows = static_cast<int32_t>(m_request.settings.rows);
  const auto rowBottom = [&](int32_t row) { return (row + 2) * view.stitchHeight; };

  // Rows that can be visible, and the ones that have an influence on them
  const int32_t firstRow =
      std::max<int32_t>(-1, divideDown(view.bottom, view.stitchHeight) - 2 - MAX_HELD_ROWS - MAX_PULL - 2);
  const int32_t lastRow = std::min(numRows - 1, divideDown(view.bottom + height, view.stitchHeight) + MAX_PULL);
  const int32_t firstMoved = firstRow;
  const int32_t lastMoved = std::max(firstMoved, lastRow + MAX_HELD_ROWS);
  const int32_t firstHeld = firstMoved - MAX_HELD_ROWS - PULL_ROWS - 1;
  const int32_t lastHeld = lastMoved + PULL_ROWS;
  const auto cell = [&](int32_t row, int32_t column, int32_t first) {
    return static_cast<size_t>((row - first) * numColumns + column);
  };

  // Rows until the needle knits again, 1 if it does not hold the stitch. All
  // needles knit before and after the piece.
  std::vector<uint8_t> isKnitted(cell(lastHeld + MAX_HELD_ROWS + 1, 0, firstHeld), 1U);
  for (int32_t row = std::max<int32_t>(0, firstHeld); row < std::min(numRows, lastHeld + MAX_HELD_ROWS + 1); row++) {
    uint8_t line[MAX_LINE_BUFFER_LEN];
    selectNeedles(m_request, static_cast<uint32_t>(row), line);
    for (int32_t column = 0; column < numColumns; column++) {
      const int32_t needle = m_request.settings.firstNeedle + column;
      isKnitted[cell(row, column, firstHeld)] = (line[needle / 8] & (1U << (needle % 8))) == 0U ? 1U : 0U;
    }
  }
  const auto heldRows = [&](int32_t row, int32_t column) {
    int32_t rows = 1;
    while (rows < MAX_HELD_ROWS && isKnitted[cell(row + rows, column, firstHeld)] == 0U) {
      rows++;
    }
    return rows;
  };

  // Movement of the rows. Integers, so that it does not depend on the visible part.
  std::vector<int32_t> moved(cell(lastMoved + 1, 0, firstMoved), 0);
  for (int32_t row = std::max<int32_t>(-1, firstHeld); row <= std::min(numRows - 1, lastHeld); row++) {
    for (int32_t column = 0; column < numColumns; column++) {
      const int32_t rows = isKnitted[cell(row, column, firstHeld)] != 0U ? heldRows(row, column) : 1;
      if (rows == 1) {
        continue;
      }
      // The edges of the piece stay straight
      const int32_t start = std::max({row - PULL_ROWS, firstMoved, static_cast<int32_t>(0)});
      const int32_t end = std::min({row + rows + PULL_ROWS + 1, lastMoved, numRows - 1});
      for (int32_t target = start; target <= end; target++) {
        const int32_t pull = pullOfStitch(rows, target - row);
        const auto neighborPull = static_cast<int32_t>(static_cast<float>(pull) * PULL_NEIGHBOR);
        moved[cell(target, column, firstMoved)] += pull;
        if (column > 0) {
          moved[cell(target, column - 1, firstMoved)] += neighborPull;
        }
        if (column < numColumns - 1) {
          moved[cell(target, column + 1, firstMoved)] += neighborPull;
        }
      }
    }
  }
  const auto base = [&](int32_t row, int32_t column) {
    const int32_t limit = MAX_PULL * PULL_UNIT;
    const int32_t pull = std::min(limit, std::max(-limit, moved[cell(row, column, firstMoved)]));
    return rowBottom(row) + divideDown(pull * view.stitchHeight + PULL_UNIT / 2, PULL_UNIT);
  };

  // The image contains the values of the shapes until the end
  const int32_t startX = std::min(width, std::max<int32_t>(0, -view.left));
  const int32_t endX = std::max(startX, std::min(width, numColumns * view.stitchWidth - view.left));
  for (int32_t line = 0; line < height; line++) {
    uint16_t *output = pixels + line * width;
    const int32_t y = view.bottom + height - 1 - line;
    const bool inside = y >= rowBottom(-1) && y < rowBottom(numRows);
    std::fill(output, output + width, VALUE_OUTSIDE);
    std::fill(output + startX, output + endX, inside ? VALUE_GAP : VALUE_OUTSIDE);
  }

  const int32_t firstColumn = std::max<int32_t>(0, divideDown(view.left, view.stitchWidth) - 1);
  const int32_t lastColumn = std::min(numColumns - 1, divideDown(view.left + width, view.stitchWidth) + 1);
  for (int32_t row = firstRow; row <= lastRow; row++) {
    for (int32_t column = firstColumn; column <= lastColumn; column++) {
      const int32_t bottom = base(row, column);
      ShapeKey key = {knitted, base(row, std::max<int32_t>(0, column - 1)) - bottom,
                      base(row, std::min(numColumns - 1, column + 1)) - bottom, 0};
      if (isKnitted[cell(row, column, firstHeld)] == 0U) {
        key[0] = m_technique == Technique::slip ? slipped : tucked;
      }
      if (key[0] != slipped) {
        key[3] = base(row + heldRows(row, column), column) - bottom;
      }
      // The yarn needs less than one row outside of these points
      if (bottom + std::max({key[1], key[2], key[3], static_cast<int32_t>(0)}) + view.stitchHeight < view.bottom ||
          bottom + std::min({key[1], key[2], static_cast<int32_t>(0)}) - view.stitchHeight > view.bottom + height) {
        continue;
      }
      const Shape &shape = findShape(key);

      const int32_t shapeX = column * view.stitchWidth + shape.left - view.left;
      const int32_t shapeY = bottom + shape.bottom - view.bottom;
      const int32_t fromX = std::max(startX, shapeX);
      const int32_t toX = std::min(endX, shapeX + shape.width);
      const int32_t toY = std::min(height, shapeY + shape.height);
      for (int32_t y = std::max<int32_t>(0, shapeY); y < toY; y++) {
        const uint16_t *values = shape.values.data() + (y - shapeY) * shape.width;
        uint16_t *output = pixels + (height - 1 - y) * width;
        for (int32_t x = fromX; x < toX; x++) {
          output[x] = std::max(output[x], values[x - shapeX]);
        }
      }
    }
  }

  uint16_t colors[256];
  for (uint32_t i = 0U; i < 256U; i++) {
    colors[i] = yarnColor(view.yarns.background, i);
  }
  const uint16_t background = toRgb565(view.background);
  for (uint16_t *pixel = pixels; pixel != pixels + width * height; pixel++) {
    *pixel = *pixel == VALUE_OUTSIDE ? background : colors[*pixel & 0xFFU];
  }
}

#endif // ARDUINO_AYAB_ESP32P4
