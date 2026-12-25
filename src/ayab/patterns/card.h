/*!
 * \file card.h
 * \brief Read patterns from an SD card.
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

#ifndef PATTERNS_CARD_H_
#define PATTERNS_CARD_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "store.h"

enum class CardResult : uint8_t {
  pattern,  // the next pattern has been read
  unusable, // an image that cannot be used as pattern
  finished, // there are no more images
  removed,  // the card cannot be read any more
};

/// Reads the images of one folder, one after another, so that the display does
/// not stop for a long time. Nothing is ever written to the card.
class CardReader {
public:
  /// \param directory Where the card is mounted.
  CardReader(std::string directory, bool (*mount)(), void (*unmount)())
      : m_directory(std::move(directory)), m_mount(mount), m_unmount(unmount) {}
  ~CardReader() { close(); }
  CardReader(const CardReader &) = delete;
  CardReader &operator=(const CardReader &) = delete;

  /// \param folder Path on the card, "" for the top level.
  /// \return `false` if there is no readable card.
  bool open(const std::string &folder);
  /// In alphabetical order
  const std::vector<std::string> &folders() const { return m_folders; }
  /// The card is closed after the last image, or if it is removed.
  CardResult readNext(StoredPattern *pattern);
  void close();

private:
  std::string m_directory;
  bool (*m_mount)();
  void (*m_unmount)();
  bool m_mounted = false;
  std::string m_path; // of the open folder
  std::vector<std::string> m_folders;
  std::vector<std::string> m_files;
  size_t m_next = 0U;
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_CARD_H_
