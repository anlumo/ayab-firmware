/*!
 * \file fabric.h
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

#ifndef PATTERNS_FABRIC_H_
#define PATTERNS_FABRIC_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <vector>

#include "request.h"

struct FabricView {
  int32_t stitchWidth; // pixels
  int32_t stitchHeight;
  int32_t left; // part of the piece that is outside of the image, negative = empty space
  int32_t bottom;
  YarnColors yarns;
  uint32_t background;
};

/// A piece with two colors, seen from the knit side. The knitter sees the purl
/// side, so it is mirrored compared to the needles.
class Fabric {
public:
  explicit Fabric(const KnitRequest &request) : m_request(request) {}

  int32_t width(int32_t stitchWidth) const;
  int32_t height(int32_t stitchHeight) const;
  /// \param pixels Result in the format RGB565, starts at the top left.
  void draw(const FabricView &view, uint16_t *pixels, int32_t width, int32_t height) const;

private:
  int32_t columns() const { return m_request.settings.lastNeedle - m_request.settings.firstNeedle + 1; }

  KnitRequest m_request;
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_FABRIC_H_
