/*!
 * \file fabric.cpp
 * \brief Draw a pattern as it looks after knitting.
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

#include "fabric.h"

#include <algorithm>
#include <cstdlib>

#include "../com.h"

// Each stitch looks like the letter V. Its two sides go up by one row from the
// middle to the outside, so the stitches of a column fit into each other
// without gaps.

/// One pixel of a stitch, for both yarns
struct StitchPixel {
  int32_t row; // 0, or -1 if it belongs to the stitch below
  uint16_t colors[2];
};

static int32_t divideDown(int32_t a, int32_t b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }

uint16_t toRgb565(uint32_t color) {
  return static_cast<uint16_t>(((color >> 19U) << 11U) | (((color >> 10U) & 63U) << 5U) | ((color >> 3U) & 31U));
}

uint16_t yarnColor(uint32_t color, uint32_t light) {
  constexpr uint32_t REFLECTION = 192U; // needed for black yarn
  uint32_t result = 0U;
  for (uint32_t shift : {16U, 8U, 0U}) {
    uint32_t channel = ((color >> shift) & 0xFFU) * light / 256U;
    channel += (255U - channel) * (light > REFLECTION ? light - REFLECTION : 0U) / 512U;
    result |= channel << shift;
  }
  return toRgb565(result);
}

/// \param x Position in the stitch, from the left
/// \param y Position in the row, from the bottom
static StitchPixel stitchPixel(const FabricView &view, int32_t x, int32_t y) {
  const int32_t range = view.stitchWidth - 1;
  const int32_t fromCenter = std::abs(2 * x - range); // up to `range`
  const int32_t position = y - fromCenter * view.stitchHeight / range;
  const int32_t row = divideDown(position, view.stitchHeight);

  // Across the yarn, and at both ends of a side
  const int32_t across = std::abs(2 * (position - row * view.stitchHeight) - (view.stitchHeight - 1));
  int32_t light = 256 - 256 * across * across / (view.stitchHeight * view.stitchHeight);
  const int32_t toEnd = std::min(fromCenter, range - fromCenter);
  if (8 * toEnd < range) {
    light = light / 2;
  }
  const auto brightness = static_cast<uint32_t>(128 + light / 2);
  return {row, {yarnColor(view.yarns.background, brightness), yarnColor(view.yarns.pattern, brightness)}};
}

int32_t ColorFabric::height(int32_t stitchHeight) const {
  return static_cast<int32_t>(m_request.settings.rows + 1U) * stitchHeight;
}

void ColorFabric::draw(const FabricView &view, uint16_t *pixels, int32_t width, int32_t height) {
  std::vector<StitchPixel> stitch;
  stitch.reserve(static_cast<size_t>(view.stitchWidth * view.stitchHeight));
  for (int32_t y = 0; y < view.stitchHeight; y++) {
    for (int32_t x = 0; x < view.stitchWidth; x++) {
      stitch.push_back(stitchPixel(view, x, y));
    }
  }

  // Yarns of all visible stitches, seen from the knit side
  const int32_t numColumns = columns();
  const int32_t numRows = static_cast<int32_t>(m_request.settings.rows);
  const int32_t firstRow = std::max<int32_t>(0, divideDown(view.bottom, view.stitchHeight) - 1);
  const int32_t lastRow = std::min(numRows - 1, divideDown(view.bottom + height - 1, view.stitchHeight));
  std::vector<uint8_t> yarns(static_cast<size_t>(std::max<int32_t>(0, lastRow - firstRow + 1) * numColumns));
  for (int32_t row = firstRow; row <= lastRow; row++) {
    uint8_t line[MAX_LINE_BUFFER_LEN];
    selectNeedles(m_request, static_cast<uint32_t>(row), line);
    for (int32_t column = 0; column < numColumns; column++) {
      const int32_t needle = m_request.settings.lastNeedle - column;
      const bool selected = (line[needle / 8] & (1U << (needle % 8))) == 0U;
      yarns[static_cast<size_t>((row - firstRow) * numColumns + column)] = selected ? 1U : 0U;
    }
  }

  const uint16_t background = toRgb565(view.background);
  const int32_t start = std::min(width, std::max<int32_t>(0, -view.left));
  const int32_t end = std::max(start, std::min(width, numColumns * view.stitchWidth - view.left));
  for (int32_t line = 0; line < height; line++) {
    uint16_t *output = pixels + line * width;
    const int32_t y = view.bottom + height - 1 - line;
    const int32_t lineRow = divideDown(y, view.stitchHeight);
    const StitchPixel *stitchLine = &stitch[static_cast<size_t>((y - lineRow * view.stitchHeight) * view.stitchWidth)];
    std::fill(output, output + start, background);
    int32_t column = (view.left + start) / view.stitchWidth;
    int32_t x = (view.left + start) % view.stitchWidth;
    for (int32_t i = start; i < end; i++) {
      const StitchPixel &pixel = stitchLine[x];
      const int32_t row = lineRow + pixel.row;
      output[i] = row < firstRow || row > lastRow
                      ? background
                      : pixel.colors[yarns[static_cast<size_t>((row - firstRow) * numColumns + column)]];
      x++;
      if (x == view.stitchWidth) {
        x = 0;
        column++;
      }
    }
    std::fill(output + end, output + width, background);
  }
}

#endif // ARDUINO_AYAB_ESP32P4
