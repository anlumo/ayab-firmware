/*!
 * \file store.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "store.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <dirent.h>

constexpr size_t MAX_HEADER_SIZE = 512U;
constexpr size_t MAX_FILE_SIZE = MAX_HEADER_SIZE + (MAX_PATTERN_WIDTH + 7U) / 8U * MAX_PATTERN_HEIGHT;

static const char *const TECHNIQUE_NAMES[] = {"colors", "tuck", "slip"}; // same order as `Technique`

static std::string trim(const std::string &text) {
  const size_t start = text.find_first_not_of(' ');
  return start == std::string::npos ? "" : text.substr(start, text.find_last_not_of(' ') + 1U - start);
}

std::string cleanName(std::string name) {
  std::replace_if(name.begin(), name.end(), [](char c) { return static_cast<uint8_t>(c) < 0x20U; }, ' ');
  name = trim(name);
  if (name.size() > MAX_NAME_LENGTH) {
    size_t size = MAX_NAME_LENGTH;
    while (size > 0U && (static_cast<uint8_t>(name[size]) & 0xC0U) == 0x80U) {
      size--; // do not cut a UTF-8 character
    }
    name = trim(name.substr(0U, size));
  }
  return name.empty() ? "Pattern" : name;
}

std::vector<uint8_t> encodePattern(const StoredPattern &stored) {
  const Pattern &pattern = stored.pattern;
  const std::string header = "P4\n# " + cleanName(stored.name) + "\n# " +
                             TECHNIQUE_NAMES[static_cast<size_t>(stored.technique)] + "\n" +
                             std::to_string(pattern.width()) + " " + std::to_string(pattern.height()) + "\n";
  std::vector<uint8_t> file(header.begin(), header.end());
  const size_t bytesPerRow = (pattern.width() + 7U) / 8U;
  file.resize(header.size() + bytesPerRow * pattern.height(), 0U);
  for (uint16_t y = 0U; y < pattern.height(); y++) {
    for (uint16_t x = 0U; x < pattern.width(); x++) {
      if (pattern.get(x, y)) {
        file[header.size() + y * bytesPerRow + x / 8U] |= static_cast<uint8_t>(0x80U >> (x % 8U));
      }
    }
  }
  return file;
}

/// Read a number of the header, and collect the comments before it
static bool readNumber(const std::vector<uint8_t> &file, size_t *position, std::vector<std::string> *comments,
                       uint32_t *number) {
  size_t i = *position;
  while (i < file.size() && (isspace(file[i]) || file[i] == '#')) {
    if (file[i] == '#') {
      const auto end = std::find(file.begin() + static_cast<std::ptrdiff_t>(i), file.end(), '\n');
      comments->emplace_back(file.begin() + static_cast<std::ptrdiff_t>(i) + 1, end);
      i = static_cast<size_t>(end - file.begin());
    } else {
      i++;
    }
  }
  const size_t start = i;
  *number = 0U;
  for (; i < file.size() && isdigit(file[i]) && i - start < 5U; i++) {
    *number = *number * 10U + (file[i] - '0');
  }
  *position = i;
  // There is always a space after a number
  return i > start && i < file.size() && isspace(file[i]);
}

bool decodePattern(const std::vector<uint8_t> &file, StoredPattern *result) {
  if (file.size() < 2U || file[0] != 'P' || file[1] != '4') {
    return false;
  }
  size_t position = 2U;
  std::vector<std::string> comments;
  uint32_t width;
  uint32_t height;
  if (!readNumber(file, &position, &comments, &width) || !readNumber(file, &position, &comments, &height) ||
      width < 1U || width > MAX_PATTERN_WIDTH || height < 1U || height > MAX_PATTERN_HEIGHT) {
    return false;
  }
  position++;
  const size_t bytesPerRow = (width + 7U) / 8U;
  if (file.size() - position < bytesPerRow * height) {
    return false;
  }

  Pattern pattern(static_cast<uint16_t>(width), static_cast<uint16_t>(height));
  for (uint16_t y = 0U; y < height; y++) {
    for (uint16_t x = 0U; x < width; x++) {
      pattern.set(x, y, (file[position + y * bytesPerRow + x / 8U] & (0x80U >> (x % 8U))) != 0U);
    }
  }
  result->pattern = pattern;
  result->name = cleanName(comments.empty() ? "" : comments[0]);
  result->technique = Technique::twoColors;
  for (size_t i = 0U; comments.size() > 1U && i < 3U; i++) {
    if (cleanName(comments[1]) == TECHNIQUE_NAMES[i]) {
      result->technique = static_cast<Technique>(i);
    }
  }
  return true;
}

static std::vector<uint8_t> readFile(const std::string &path) {
  std::vector<uint8_t> content;
  FILE *file = fopen(path.c_str(), "rb");
  if (file != nullptr) {
    content.resize(MAX_FILE_SIZE);
    content.resize(fread(content.data(), 1U, content.size(), file));
    fclose(file);
  }
  return content;
}

static bool writeFile(const std::string &path, const std::vector<uint8_t> &content) {
  FILE *file = fopen(path.c_str(), "wb");
  if (file == nullptr) {
    return false;
  }
  const bool written = fwrite(content.data(), 1U, content.size(), file) == content.size();
  return fclose(file) == 0 && written;
}

/// The old file stays complete if the power fails while writing
bool PatternStore::replaceFile(const std::string &path, const std::vector<uint8_t> &content) const {
  const std::string temporary = m_directory + "/new.tmp";
  if (writeFile(temporary, content) && rename(temporary.c_str(), path.c_str()) == 0) {
    return true;
  }
  std::remove(temporary.c_str());
  return false;
}

std::string PatternStore::path(uint16_t id) const { return m_directory + "/" + std::to_string(id) + ".pbm"; }

void PatternStore::load() {
  m_patterns.clear();
  m_nextId = 1U;
  DIR *directory = opendir(m_directory.c_str());
  if (directory == nullptr) {
    return;
  }
  while (const dirent *entry = readdir(directory)) {
    char *end;
    const unsigned long id = strtoul(entry->d_name, &end, 10);
    if (id < 1U || id > UINT16_MAX || strcmp(end, ".pbm") != 0) {
      continue;
    }
    // Damaged files keep their number, so that they are not overwritten
    m_nextId = std::max(m_nextId, static_cast<uint32_t>(id + 1U));
    StoredPattern pattern = {static_cast<uint16_t>(id), "", Technique::twoColors, Pattern()};
    if (m_patterns.size() < MAX_STORED_PATTERNS && decodePattern(readFile(path(pattern.id)), &pattern)) {
      m_patterns.push_back(pattern);
    }
  }
  closedir(directory);
  std::sort(m_patterns.begin(), m_patterns.end(),
            [](const StoredPattern &a, const StoredPattern &b) { return a.id < b.id; });
}

const StoredPattern *PatternStore::find(uint16_t id) const {
  for (const StoredPattern &pattern : m_patterns) {
    if (pattern.id == id) {
      return &pattern;
    }
  }
  return nullptr;
}

uint16_t PatternStore::save(const StoredPattern &pattern) {
  const bool isNew = pattern.id == 0U;
  if (isNew ? m_patterns.size() >= MAX_STORED_PATTERNS || m_nextId > UINT16_MAX : find(pattern.id) == nullptr) {
    return 0U;
  }
  StoredPattern saved = pattern;
  const std::vector<uint8_t> file = encodePattern(pattern);
  decodePattern(file, &saved); // the name can be different
  saved.id = isNew ? static_cast<uint16_t>(m_nextId) : pattern.id;

  if (!replaceFile(path(saved.id), file)) {
    return 0U;
  }
  if (isNew) {
    m_nextId++;
    m_patterns.push_back(saved);
  } else {
    *std::find_if(m_patterns.begin(), m_patterns.end(), [&](const StoredPattern &p) { return p.id == saved.id; }) =
        saved;
  }
  return saved.id;
}

bool PatternStore::saveSettings(const JobSettings &settings) {
  char text[32];
  const int size = snprintf(text, sizeof(text), "%u %u %u %u %u %u\n", static_cast<unsigned>(settings.machine),
                            settings.firstNeedle, settings.lastNeedle, settings.repeatAcross ? 1U : 0U,
                            settings.mirrored ? 1U : 0U, settings.ribber ? 1U : 0U);
  return replaceFile(m_directory + "/settings.txt", {text, text + size});
}

bool PatternStore::loadSettings(JobSettings *settings) const {
  std::vector<uint8_t> file = readFile(m_directory + "/settings.txt");
  file.push_back('\0');
  unsigned machine;
  unsigned firstNeedle;
  unsigned lastNeedle;
  unsigned repeatAcross;
  unsigned mirrored;
  unsigned ribber;
  if (sscanf(reinterpret_cast<const char *>(file.data()), "%u %u %u %u %u %u", &machine, &firstNeedle, &lastNeedle,
             &repeatAcross, &mirrored, &ribber) != 6 ||
      machine > UINT8_MAX || firstNeedle > UINT8_MAX || lastNeedle > UINT8_MAX) {
    return false;
  }
  JobSettings loaded = {};
  loaded.rows = 1U; // only for the check
  loaded.machine = static_cast<Machine_t>(machine);
  loaded.firstNeedle = static_cast<uint8_t>(firstNeedle);
  loaded.lastNeedle = static_cast<uint8_t>(lastNeedle);
  loaded.repeatAcross = repeatAcross != 0U;
  loaded.mirrored = mirrored != 0U;
  loaded.ribber = ribber != 0U;
  if (checkSettings(loaded) != ErrorCode::success) {
    return false;
  }
  loaded.rows = settings->rows;
  loaded.startRow = settings->startRow;
  loaded.secondPass = settings->secondPass;
  *settings = loaded;
  return true;
}

bool PatternStore::saveYarns(const YarnColors &yarns) {
  char text[32];
  const int size = snprintf(text, sizeof(text), "%06lX %06lX\n", static_cast<unsigned long>(yarns.background),
                            static_cast<unsigned long>(yarns.pattern));
  return replaceFile(m_directory + "/yarns.txt", {text, text + size});
}

bool PatternStore::loadYarns(YarnColors *yarns) const {
  constexpr unsigned long MAX_COLOR = 0xFFFFFFU;
  std::vector<uint8_t> file = readFile(m_directory + "/yarns.txt");
  file.push_back('\0');
  unsigned long background;
  unsigned long pattern;
  if (sscanf(reinterpret_cast<const char *>(file.data()), "%lx %lx", &background, &pattern) != 2 ||
      background > MAX_COLOR || pattern > MAX_COLOR) {
    return false;
  }
  *yarns = {static_cast<uint32_t>(background), static_cast<uint32_t>(pattern)};
  return true;
}

bool PatternStore::remove(uint16_t id) {
  if (find(id) == nullptr || std::remove(path(id).c_str()) != 0) {
    return false;
  }
  m_patterns.erase(
      std::find_if(m_patterns.begin(), m_patterns.end(), [id](const StoredPattern &p) { return p.id == id; }));
  return true;
}

#endif // ARDUINO_AYAB_ESP32P4
