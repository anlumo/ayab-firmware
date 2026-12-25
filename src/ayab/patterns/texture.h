/*!
 * \file texture.h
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

#ifndef PATTERNS_TEXTURE_H_
#define PATTERNS_TEXTURE_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <array>
#include <map>
#include <vector>

#include "fabric.h"

/// Tuck or slip pattern with one yarn, seen from the purl side like by the
/// knitter. The shape of the stitches is only an approximation.
class TextureFabric : public Fabric {
public:
  TextureFabric(const KnitRequest &request, Technique technique) : Fabric(request), m_technique(technique) {}

  int32_t height(int32_t stitchHeight) const override;
  void draw(const FabricView &view, uint16_t *pixels, int32_t width, int32_t height) override;

private:
  /// What is different between the stitches: type, and the distances to the
  /// stitches at the left, at the right and above
  using ShapeKey = std::array<int32_t, 4>;

  /// Image of one stitch. Larger values are in front of smaller ones.
  struct Shape {
    int32_t left; // position relative to the stitch
    int32_t bottom;
    int32_t width;
    int32_t height;
    std::vector<uint16_t> values; // starts at the bottom left
  };

  static Shape createShape(const ShapeKey &key, int32_t stitchWidth, int32_t stitchHeight);
  const Shape &findShape(const ShapeKey &key);

  Technique m_technique;
  int32_t m_stitchWidth = 0; // of the shapes
  int32_t m_stitchHeight = 0;
  std::map<ShapeKey, Shape> m_shapes;
  size_t m_numValues = 0U; // of all shapes
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_TEXTURE_H_
