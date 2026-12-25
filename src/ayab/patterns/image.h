/*!
 * \file image.h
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

#ifndef PATTERNS_IMAGE_H_
#define PATTERNS_IMAGE_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "store.h"

/// Read an image in the PNG or PBM format, with one pixel for each stitch. The
/// dark pixels are the drawn stitches. LVGL has to be initialized.
/// \return `false` if the file is damaged, too large or not supported. `result` does not change then.
bool decodeImage(const std::vector<uint8_t> &file, StoredPattern *result);

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_IMAGE_H_
