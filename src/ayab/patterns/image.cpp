/*!
 * \file image.cpp
 * \brief Read images as stitch patterns.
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

#include "image.h"

#include <algorithm>

#include <lvgl.h>
#define LODEPNG_NO_COMPILE_CPP // the header of LVGL declares everything as C
#include <src/libs/lodepng/lodepng.h>

/// Check the size before memory is reserved for the pixels
static bool isSupported(const std::vector<uint8_t> &file) {
  unsigned width = 0U;
  unsigned height = 0U;
  LodePNGState state;
  lodepng_state_init(&state);
  const unsigned error = lodepng_inspect(&width, &height, &state, file.data(), file.size());
  lodepng_state_cleanup(&state);
  return error == 0U && width <= MAX_PATTERN_WIDTH && height <= MAX_PATTERN_HEIGHT;
}

/// \return 0 = black, 255 = white. Transparent pixels are white.
static uint8_t brightness(const uint8_t *rgba) {
  const uint32_t color = (299U * rgba[0] + 587U * rgba[1] + 114U * rgba[2]) / 1000U;
  return static_cast<uint8_t>((color * rgba[3] + 255U * (255U - rgba[3])) / 255U);
}

static bool decodePng(const std::vector<uint8_t> &file, Pattern *result) {
  if (!isSupported(file)) {
    return false;
  }
  unsigned width = 0U;
  unsigned height = 0U;
  // LVGL has changed the decoder: the result is a buffer object, not only the pixels
  lv_draw_buf_t *image = nullptr;
  const unsigned error =
      lodepng_decode32(reinterpret_cast<unsigned char **>(&image), &width, &height, file.data(), file.size());
  if (error != 0U || image == nullptr) {
    if (image != nullptr) {
      lv_draw_buf_destroy(image);
    }
    return false;
  }

  std::vector<uint8_t> pixels(width * height);
  for (size_t i = 0U; i < pixels.size(); i++) {
    pixels[i] = brightness(image->data + 4U * i);
  }
  lv_draw_buf_destroy(image);

  // The limit is between the two colors, whatever they are
  const auto range = std::minmax_element(pixels.begin(), pixels.end());
  const unsigned limit = *range.first == *range.second ? 128U : (*range.first + *range.second + 1U) / 2U;
  Pattern pattern(static_cast<uint16_t>(width), static_cast<uint16_t>(height));
  for (uint16_t y = 0U; y < height; y++) {
    for (uint16_t x = 0U; x < width; x++) {
      pattern.set(x, y, pixels[y * width + x] < limit);
    }
  }
  *result = pattern;
  return true;
}

bool decodeImage(const std::vector<uint8_t> &file, StoredPattern *result) {
  StoredPattern decoded = {0U, "", Technique::twoColors, Pattern()};
  if (!decodePattern(file, &decoded) && !decodePng(file, &decoded.pattern)) {
    return false;
  }
  *result = decoded;
  return true;
}

#endif // ARDUINO_AYAB_ESP32P4
