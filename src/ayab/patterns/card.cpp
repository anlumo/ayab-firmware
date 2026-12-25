/*!
 * \file card.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "card.h"

#include <algorithm>
#include <cstdio>

#include <dirent.h>
#include <strings.h>

#include "image.h"

// An image with the maximum size needs less, even without compression
constexpr long MAX_IMAGE_FILE_SIZE = 1L << 20U;

static std::string extension(const std::string &name) {
  const size_t dot = name.rfind('.');
  return dot == std::string::npos ? "" : name.substr(dot + 1U);
}

/// Also the ones that cannot be read, so that the user is told about them
static bool isImage(const std::string &name) {
  const std::string type = extension(name);
  for (const char *known : {"png", "pbm", "bmp", "gif", "jpg", "jpeg", "tif", "tiff", "webp"}) {
    if (strcasecmp(type.c_str(), known) == 0) {
      return true;
    }
  }
  return false;
}

/// The fonts of the display only have ASCII characters
static std::string patternName(const std::string &file) {
  static const char *const REPLACEMENTS[][2] = {{"ä", "ae"}, {"ö", "oe"}, {"ü", "ue"}, {"ß", "ss"},
                                                {"Ä", "Ae"}, {"Ö", "Oe"}, {"Ü", "Ue"}};
  std::string name = file.substr(0U, file.rfind('.'));
  for (const auto &replacement : REPLACEMENTS) {
    const std::string character = replacement[0];
    for (size_t i = name.find(character); i != std::string::npos; i = name.find(character, i)) {
      name.replace(i, character.size(), replacement[1]);
    }
  }
  std::string ascii;
  for (char c : name) {
    const auto byte = static_cast<uint8_t>(c);
    if (byte < 0x80U) {
      ascii += c;
    } else if (byte >= 0xC0U) {
      ascii += '_'; // only once for each character
    }
  }
  return cleanName(ascii);
}

static void sortNames(std::vector<std::string> *names) {
  std::sort(names->begin(), names->end(), [](const std::string &a, const std::string &b) {
    const int order = strcasecmp(a.c_str(), b.c_str());
    return order != 0 ? order < 0 : a < b;
  });
}

bool CardReader::open(const std::string &folder) {
  close();
  m_mounted = m_mount();
  if (!m_mounted) {
    return false;
  }
  m_path = m_directory + (folder.empty() ? "" : "/" + folder);
  DIR *directory = opendir(m_path.c_str());
  if (directory == nullptr) {
    close();
    return false;
  }
  while (const dirent *entry = readdir(directory)) {
    const std::string name = entry->d_name;
    if (name[0] == '.' || name == "System Volume Information") {
      continue; // created by the operating systems
    }
    if (entry->d_type == DT_DIR) {
      m_folders.push_back(name);
    } else if (isImage(name)) {
      m_files.push_back(name);
    }
  }
  closedir(directory);
  sortNames(&m_folders);
  sortNames(&m_files);
  return true;
}

CardResult CardReader::readNext(StoredPattern *pattern) {
  if (m_next >= m_files.size()) {
    close();
    return CardResult::finished;
  }
  const std::string name = m_files[m_next];
  m_next++;

  FILE *file = fopen((m_path + "/" + name).c_str(), "rb");
  if (file == nullptr) {
    close();
    return CardResult::removed;
  }
  std::vector<uint8_t> content;
  const bool sizeKnown = fseek(file, 0, SEEK_END) == 0;
  const long size = sizeKnown ? ftell(file) : -1L;
  bool complete = size >= 0L && fseek(file, 0, SEEK_SET) == 0;
  if (complete && size <= MAX_IMAGE_FILE_SIZE) {
    content.resize(static_cast<size_t>(size));
    complete = fread(content.data(), 1U, content.size(), file) == content.size();
  }
  fclose(file);
  if (!complete) {
    close();
    return CardResult::removed;
  }

  if (!decodeImage(content, pattern)) {
    return CardResult::unusable;
  }
  pattern->name = patternName(name);
  return CardResult::pattern;
}

void CardReader::close() {
  if (m_mounted) {
    m_unmount();
    m_mounted = false;
  }
  m_folders.clear();
  m_files.clear();
  m_next = 0U;
}

#endif // ARDUINO_AYAB_ESP32P4
