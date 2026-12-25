/*!
 * \file store.h
 * \brief Saves the patterns of the user as files.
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

#ifndef PATTERNS_STORE_H_
#define PATTERNS_STORE_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include <string>
#include <vector>

#include "pattern.h"
#include "request.h"

constexpr size_t MAX_NAME_LENGTH = 24U;
constexpr size_t MAX_STORED_PATTERNS = 200U;

struct StoredPattern {
  uint16_t id; // starts with 1, 0 = not saved yet
  std::string name;
  Technique technique;
  Pattern pattern;
};

/// Only one line, without spaces at the ends, and not too long
std::string cleanName(std::string name);

// The files are images in the PBM format, which the AYAB app and most graphics
// programs can open. Selected stitches are black. The name and the technique are
// in comments. The ID is not in the file.
std::vector<uint8_t> encodePattern(const StoredPattern &pattern);
/// \return `false` if the file is damaged. `result` does not change then.
bool decodePattern(const std::vector<uint8_t> &file, StoredPattern *result);

/// Do not save or remove patterns while the machine is knitting: writing to the
/// flash memory stops the program for some time.
class PatternStore {
public:
  explicit PatternStore(std::string directory) : m_directory(std::move(directory)) {}

  /// Read all files. Damaged ones are skipped.
  void load();
  /// In the order in which they have been created
  const std::vector<StoredPattern> &patterns() const { return m_patterns; }
  const StoredPattern *find(uint16_t id) const;
  /// Replace the pattern with that ID, or add a new one if it is 0.
  /// \return ID, or 0 if it cannot be saved.
  uint16_t save(const StoredPattern &pattern);
  bool remove(uint16_t id);

  // The rows are not saved, because they are different for every piece.
  bool saveSettings(const JobSettings &settings);
  /// \return `false` if there are no valid ones. `settings` does not change then.
  bool loadSettings(JobSettings *settings) const;
  bool saveYarns(const YarnColors &yarns);
  /// \return `false` if there are no valid ones. `yarns` does not change then.
  bool loadYarns(YarnColors *yarns) const;

private:
  bool replaceFile(const std::string &path, const std::vector<uint8_t> &content) const;
  std::string path(uint16_t id) const;

  std::string m_directory;
  std::vector<StoredPattern> m_patterns;
  uint32_t m_nextId = 1U;
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // PATTERNS_STORE_H_
