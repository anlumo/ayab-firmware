/*!
 * \file ui_patterns.cpp
 * \brief The screens for stored patterns: library, knitting settings and editor.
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

#include "ui_patterns.h"

#include <algorithm>
#include <memory>

#include "../patterns/editor.h"
#include "../patterns/library.h"
#include "ui.h"
#include "ui_fabric.h"
#include "ui_widgets.h"

static PatternStore *s_store = nullptr;
static CardReader *s_card = nullptr;
static StartKnitting s_startKnitting = nullptr;
static void (*s_screenChanged)() = nullptr;
static lv_obj_t *s_screen = nullptr; // `nullptr` if they are closed

// The pattern that is shown and edited. The ID is 0 for a ready-made or new one.
static StoredPattern s_current = {0U, "", Technique::twoColors, Pattern()};
static bool s_fromCard = false; // it is on the SD card, and not saved here yet
static JobSettings s_settings = {Machine_t::Kh910, 50U, 149U, true, false, 1U, 0U, false, false};
static std::string s_jobName;

static void openList();
static void openPage();
static void openEditor();

static void show(lv_obj_t *screen) {
  s_screen = screen;
  s_screenChanged();
}

static const char *techniqueName(Technique technique) {
  static const char *const NAMES[] = {"Two colors", "Tuck", "Slip"};
  return NAMES[static_cast<size_t>(technique)];
}

static std::string sizeText(const Pattern &pattern) {
  return std::to_string(pattern.width()) + " x " + std::to_string(pattern.height());
}

/// The ribber knits the yarn that is not needed in the front, so there are no floats
static bool usesRibber() { return s_settings.ribber && s_current.technique == Technique::twoColors; }

/// \return Empty if the current pattern can be knitted without problems.
/// \param pattern The current pattern, with the changes of the editor.
static std::string warningText(const Pattern &pattern) {
  const Technique technique = s_current.technique;
  if (usesRibber()) {
    return "";
  }
  const PatternCheck check = checkPattern(pattern, technique);
  if (check.ok) {
    return "";
  }
  if (technique == Technique::twoColors) {
    return check.across >= MAX_PATTERN_WIDTH ? "Rows with only one color."
                                             : "Floats up to " + std::to_string(check.across) + " stitches.";
  }
  const std::string verb = technique == Technique::tuck ? " tuck" : " slip";
  if (check.up >= MAX_PATTERN_HEIGHT) {
    return "Some needles always" + verb + ".";
  }
  if (check.up > 4U) {
    return "Some needles" + verb + " in " + std::to_string(check.up) + " rows.";
  }
  return std::to_string(check.across) + " needles side by side" + verb + ".";
}

// Name dialog

static lv_obj_t *s_nameDialog;
static lv_obj_t *s_nameText;
static void (*s_nameConfirmed)(const std::string &name);

static void confirmName(lv_event_t *) {
  const std::string name = lv_textarea_get_text(s_nameText);
  closeDialog(s_nameDialog);
  s_nameConfirmed(name);
}

static void askForName(const std::string &name, void (*confirmed)(const std::string &name)) {
  s_nameConfirmed = confirmed;
  s_nameDialog = createDialog(s_screen, UI_WIDTH, UI_HEIGHT);
  s_nameText = lv_textarea_create(s_nameDialog);
  lv_textarea_set_one_line(s_nameText, true);
  lv_textarea_set_max_length(s_nameText, MAX_NAME_LENGTH);
  lv_textarea_set_text(s_nameText, name.c_str());
  lv_obj_set_pos(s_nameText, MARGIN, 16);
  lv_obj_set_size(s_nameText, 1300, 80);
  lv_obj_set_style_text_font(s_nameText, FONT_MEDIUM, 0);
  lv_obj_set_style_bg_color(s_nameText, lv_color_hex(COLOR_SURFACE), 0);
  lv_obj_set_style_text_color(s_nameText, lv_color_hex(COLOR_TEXT), 0);
  lv_obj_set_style_border_color(s_nameText, lv_color_hex(COLOR_NEEDLE_IDLE), 0);
  createButton(s_nameDialog, 1396, 12, 230, 88, "Cancel", FONT_MEDIUM,
               [](lv_event_t *) { closeDialog(s_nameDialog); });
  setButtonActive(createButton(s_nameDialog, 1642, 12, 230, 88, "OK", FONT_MEDIUM, confirmName), true);

  lv_obj_t *keyboard = lv_keyboard_create(s_nameDialog);
  lv_obj_set_align(keyboard, LV_ALIGN_TOP_LEFT);
  lv_obj_set_pos(keyboard, 0, 112);
  lv_obj_set_size(keyboard, UI_WIDTH - 4, UI_HEIGHT - 116);
  lv_obj_set_style_text_font(keyboard, FONT_MEDIUM, 0);
  lv_obj_set_style_bg_color(keyboard, lv_color_hex(COLOR_BACKGROUND), 0);
  lv_obj_set_style_bg_color(keyboard, lv_color_hex(COLOR_SURFACE), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keyboard, lv_color_hex(COLOR_NEEDLE_IDLE),
                            static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_PRESSED);
  lv_obj_set_style_text_color(keyboard, lv_color_hex(COLOR_TEXT), LV_PART_ITEMS);
  // The special keys always have the state "checked", which is white in the default theme
  constexpr auto SPECIAL_KEYS = static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_CHECKED;
  lv_obj_set_style_bg_color(keyboard, lv_color_hex(0x182127U), SPECIAL_KEYS);
  lv_obj_set_style_text_color(keyboard, lv_color_hex(COLOR_TEXT), SPECIAL_KEYS);
  lv_keyboard_set_textarea(keyboard, s_nameText);
  lv_obj_add_event_cb(keyboard, confirmName, LV_EVENT_READY, nullptr);
  lv_obj_add_event_cb(keyboard, [](lv_event_t *) { closeDialog(s_nameDialog); }, LV_EVENT_CANCEL, nullptr);
}

static bool isNameUsed(const std::string &name) {
  const std::vector<StoredPattern> &patterns = s_store->patterns();
  return std::any_of(patterns.begin(), patterns.end(),
                     [&](const StoredPattern &pattern) { return pattern.name == name; });
}

/// "Hearts" becomes "Hearts 2", and that "Hearts 3"
static std::string proposeName(const std::string &name) {
  if (s_fromCard && !isNameUsed(name)) {
    return name;
  }
  std::string base = name.substr(0U, name.find_last_not_of("0123456789") + 1U);
  base = base.substr(0U, base.find_last_not_of(' ') + 1U);
  uint32_t number = 2U;
  if (base.empty()) {
    base = "Pattern";
    number = 1U;
  }
  base.resize(std::min(base.size(), MAX_NAME_LENGTH - 4U));
  for (;; number++) {
    const std::string proposal = base + " " + std::to_string(number);
    if (!isNameUsed(proposal)) {
      return proposal;
    }
  }
}

static bool save(const StoredPattern &pattern) {
  const uint16_t id = s_store->save(pattern);
  if (id == 0U) {
    showQuestion(s_screen, "The pattern could not be saved.", nullptr, "OK", nullptr);
    return false;
  }
  s_current = *s_store->find(id);
  s_fromCard = false;
  return true;
}

// Size dialog

static lv_obj_t *s_sizeDialog;
static Stepper s_widthStepper;
static Stepper s_heightStepper;
static lv_obj_t *s_fillButton;
static Fill s_fill;
static void (*s_sizeConfirmed)(uint16_t width, uint16_t height, Fill fill);

static void updateFillButton() { setButtonText(s_fillButton, s_fill == Fill::repeat ? "Repeated" : "Empty"); }

static void askForSize(const char *title, uint16_t width, uint16_t height, bool withFill,
                       void (*confirmed)(uint16_t width, uint16_t height, Fill fill)) {
  constexpr int32_t WIDTH = 1080;
  constexpr int32_t HEIGHT = 400;
  s_sizeConfirmed = confirmed;
  s_sizeDialog = createDialog(s_screen, WIDTH, HEIGHT);
  createLabel(s_sizeDialog, FONT_LARGE, MARGIN, 28, title);
  s_widthStepper.create(s_sizeDialog, MARGIN, 116, "Stitches", nullptr);
  s_widthStepper.set(width, 1, MAX_PATTERN_WIDTH);
  s_heightStepper.create(s_sizeDialog, MARGIN + Stepper::WIDTH + 60, 116, "Rows", nullptr);
  s_heightStepper.set(height, 1, MAX_PATTERN_HEIGHT);
  if (withFill) {
    const int32_t x = MARGIN + 2 * (Stepper::WIDTH + 60);
    setTextColor(createLabel(s_sizeDialog, FONT_SMALL, x, 116, "New stitches"), COLOR_MUTED);
    s_fill = Fill::repeat;
    s_fillButton = createButton(s_sizeDialog, x, 156, Stepper::WIDTH, 76, "", FONT_MEDIUM, [](lv_event_t *) {
      s_fill = s_fill == Fill::repeat ? Fill::empty : Fill::repeat;
      updateFillButton();
    });
    updateFillButton();
  }
  createButton(s_sizeDialog, WIDTH - MARGIN - 620, HEIGHT - 124, 300, 88, "Cancel", FONT_MEDIUM,
               [](lv_event_t *) { closeDialog(s_sizeDialog); });
  setButtonActive(createButton(s_sizeDialog, WIDTH - MARGIN - 300, HEIGHT - 124, 300, 88, "OK", FONT_MEDIUM,
                               [](lv_event_t *) {
                                 closeDialog(s_sizeDialog);
                                 s_sizeConfirmed(static_cast<uint16_t>(s_widthStepper.value()),
                                                 static_cast<uint16_t>(s_heightStepper.value()), s_fill);
                               }),
                  true);
}

// List of patterns

constexpr int32_t CARD_WIDTH = 232;
constexpr int32_t CARD_HEIGHT = 324;
constexpr int32_t CARD_IMAGE = 208;

// The own patterns, one tab for each technique, and the SD card
constexpr int32_t TAB_OWN = 0;
constexpr int32_t TAB_CARD = 4;
constexpr int32_t NUM_TABS = 5;

static lv_obj_t *s_listScreen;
static lv_obj_t *s_tabs[NUM_TABS];
static lv_obj_t *s_cards;
static lv_obj_t *s_noPatterns;
static int32_t s_tab = TAB_OWN;
static int32_t s_numCards = 0;
static std::vector<std::unique_ptr<StitchImage>> s_cardImages;

enum class SdState : uint8_t { closed, reading, finished, missing, tooMany, incomplete };

static SdState s_sdState = SdState::closed;
static lv_timer_t *s_sdTimer = nullptr;
static std::string s_sdFolder; // path on the card, empty for the top level
static std::vector<std::string> s_sdFolders;
static std::vector<StoredPattern> s_sdPatterns;
static uint32_t s_sdUnusable = 0U;

static intptr_t eventNumber(lv_event_t *event) { return reinterpret_cast<intptr_t>(lv_event_get_user_data(event)); }

static void openPattern(const StoredPattern &pattern) {
  s_current = pattern;
  // Whole repeats, enough to see something
  const uint32_t height = pattern.pattern.height();
  s_settings.rows = s_settings.repeatAcross ? (99U + height) / height * height : height;
  s_settings.startRow = 0U;
  s_settings.secondPass = false;
  openPage();
}

static void openCard(lv_event_t *event) {
  const auto number = static_cast<size_t>(eventNumber(event));
  s_fromCard = s_tab == TAB_CARD;
  if (s_tab == TAB_OWN) {
    openPattern(s_store->patterns()[number]);
  } else if (s_tab == TAB_CARD) {
    openPattern(s_sdPatterns[number]);
  } else {
    openPattern({0U, LIBRARY[number].name, LIBRARY[number].technique, loadLibraryPattern(number)});
  }
}

static int32_t nextCardX() { return MARGIN + s_numCards++ * (CARD_WIDTH + 16); }

/// A card with a text at the bottom and an empty area above
static lv_obj_t *addEmptyCard(size_t number, const char *name, lv_event_cb_t callback) {
  lv_obj_t *card = createButton(s_cards, nextCardX(), 4, CARD_WIDTH, CARD_HEIGHT, name, FONT_SMALL, callback,
                                reinterpret_cast<void *>(number));
  lv_obj_t *label = lv_obj_get_child(card, 0);
  lv_obj_set_width(label, CARD_WIDTH - 24);
  lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
  lv_obj_align(label, LV_ALIGN_TOP_LEFT, 12, CARD_IMAGE + 24);
  return card;
}

static void addCard(size_t number, const char *name, const Pattern &pattern) {
  lv_obj_t *card = addEmptyCard(number, name, openCard);

  // Small patterns are repeated, large ones are reduced as far as possible
  const int32_t cell = LV_CLAMP(1, CARD_IMAGE / std::max(pattern.width(), pattern.height()), 8);
  const auto rows = static_cast<int32_t>(CARD_IMAGE / cell);
  s_cardImages.emplace_back(new StitchImage(card, 12, 12, CARD_IMAGE, CARD_IMAGE, COLOR_TEXT));
  s_cardImages.back()->draw(cell, [&](int32_t x, int32_t y) -> uint8_t {
    const int32_t fromBottom = (rows - 1 - y % rows) % pattern.height();
    return pattern.get(static_cast<uint16_t>(x % pattern.width()),
                       static_cast<uint16_t>(pattern.height() - 1 - fromBottom))
               ? 255U
               : 30U;
  });
}

// SD card. The names of the functions say `Sd`, because the patterns in the
// list are shown as cards, too.

constexpr size_t MAX_SD_PATTERNS = 100U; // of one folder
// Show the empty list before the card is started, which takes some time
constexpr uint32_t SD_START_DELAY = 50U; // ms

static void openSdFolder(const std::string &folder);

static void openFolderCard(lv_event_t *event) {
  const std::string &name = s_sdFolders[static_cast<size_t>(eventNumber(event))];
  openSdFolder(s_sdFolder.empty() ? name : s_sdFolder + "/" + name);
}

static void addFolderCard(size_t number) {
  lv_obj_t *card = addEmptyCard(number, s_sdFolders[number].c_str(), openFolderCard);
  lv_obj_t *symbol = createLabel(card, FONT_LARGE, 0, 0, LV_SYMBOL_DIRECTORY);
  setTextColor(symbol, COLOR_ATTENTION);
  lv_obj_align(symbol, LV_ALIGN_TOP_MID, 0, CARD_IMAGE / 2 - 12);
}

/// Behind the last pattern
static void addSdNotes() {
  std::vector<std::string> notes;
  if (s_sdState == SdState::incomplete) {
    notes.emplace_back("The card could not be read completely. Tap SD card to try it again.");
  }
  if (s_sdState == SdState::tooMany) {
    notes.push_back("Only the first " + std::to_string(MAX_SD_PATTERNS) +
                    " patterns are shown. Use folders for the others.");
  }
  if (s_sdUnusable > 0U) {
    notes.push_back(std::to_string(s_sdUnusable) + (s_sdUnusable == 1U ? " image" : " images") +
                    " cannot be used. The format has to be PNG, with up to " + std::to_string(MAX_PATTERN_WIDTH) +
                    " x " + std::to_string(MAX_PATTERN_HEIGHT) + " pixels.");
  }
  for (const std::string &note : notes) {
    lv_obj_t *label = createLabel(s_cards, FONT_SMALL, nextCardX(), 16, note.c_str());
    lv_obj_set_width(label, CARD_WIDTH);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
    setTextColor(label, COLOR_ATTENTION);
  }
}

static void updateNoPatterns() {
  const char *text = "No patterns yet. Tap New to draw one, or change a ready-made pattern.";
  if (s_tab == TAB_CARD) {
    switch (s_sdState) {
    case SdState::closed:
    case SdState::reading:
      text = "Reading the SD card...";
      break;
    case SdState::missing:
      text = "No readable SD card. Insert a card with the format FAT32, then tap SD card again.";
      break;
    default:
      text = "No patterns here. Save them as PNG images, with one pixel for each stitch.";
      break;
    }
  }
  setText(s_noPatterns, text);
  setVisible(s_noPatterns, s_numCards == 0);
}

static void updateList() {
  for (int32_t i = 0; i < NUM_TABS; i++) {
    setButtonActive(s_tabs[i], i == s_tab);
  }
  lv_obj_clean(s_cards);
  s_cardImages.clear();
  s_numCards = 0;
  lv_obj_scroll_to_x(s_cards, 0, LV_ANIM_OFF);
  if (s_tab == TAB_OWN) {
    const std::vector<StoredPattern> &patterns = s_store->patterns();
    for (size_t i = 0U; i < patterns.size(); i++) {
      addCard(i, patterns[i].name.c_str(), patterns[i].pattern);
    }
  } else if (s_tab == TAB_CARD) {
    for (size_t i = 0U; i < s_sdFolders.size(); i++) {
      addFolderCard(i);
    }
    for (size_t i = 0U; i < s_sdPatterns.size(); i++) {
      addCard(i, s_sdPatterns[i].name.c_str(), s_sdPatterns[i].pattern);
    }
    if (s_sdState != SdState::reading) {
      addSdNotes();
    }
  } else {
    for (size_t i = 0U; i < LIBRARY_SIZE; i++) {
      if (static_cast<int32_t>(LIBRARY[i].technique) == s_tab - 1) {
        addCard(i, LIBRARY[i].name, loadLibraryPattern(i));
      }
    }
  }
  updateNoPatterns();
}

static void finishSd(SdState state) {
  s_card->close();
  if (s_sdTimer != nullptr) {
    lv_timer_delete(s_sdTimer);
    s_sdTimer = nullptr;
  }
  s_sdState = state;
}

/// Forget everything, so that the memory is free for other things
static void closeSd() {
  finishSd(SdState::closed);
  s_sdFolders.clear();
  s_sdPatterns.clear();
  s_sdUnusable = 0U;
}

static void showSdResult(SdState state) {
  finishSd(state);
  addSdNotes();
  updateNoPatterns();
}

/// Read one image. The display can be used between them.
static void readSd(lv_timer_t *) {
  StoredPattern pattern = {0U, "", Technique::twoColors, Pattern()};
  switch (s_card->readNext(&pattern)) {
  case CardResult::pattern:
    if (s_sdPatterns.size() >= MAX_SD_PATTERNS) {
      showSdResult(SdState::tooMany);
      return;
    }
    s_sdPatterns.push_back(pattern);
    addCard(s_sdPatterns.size() - 1U, pattern.name.c_str(), pattern.pattern);
    updateNoPatterns();
    break;
  case CardResult::unusable:
    s_sdUnusable++;
    break;
  case CardResult::finished:
    showSdResult(SdState::finished);
    break;
  default:
    showSdResult(SdState::incomplete);
    break;
  }
}

static void startSd(lv_timer_t *timer) {
  if (!s_card->open(s_sdFolder)) {
    showSdResult(SdState::missing);
    return;
  }
  s_sdFolders = s_card->folders();
  updateList();
  lv_timer_set_cb(timer, readSd);
  lv_timer_set_period(timer, 1U);
}

static void openSdFolder(const std::string &folder) {
  const std::string path = folder; // it can be a part of the data that is deleted now
  closeSd();
  s_sdFolder = path;
  s_sdState = SdState::reading;
  s_sdTimer = lv_timer_create(startSd, SD_START_DELAY, nullptr);
  updateList();
}

static void openTab(int32_t tab) {
  s_tab = tab;
  if (tab == TAB_CARD) {
    openSdFolder("");
  } else {
    closeSd();
    updateList();
  }
}

static void openList() {
  if (s_tab == TAB_CARD && s_sdState == SdState::closed) {
    openSdFolder(s_sdFolder); // after a job
  } else {
    updateList();
  }
  show(s_listScreen);
}

static void onListBack(lv_event_t *) {
  if (s_tab == TAB_CARD && !s_sdFolder.empty()) {
    const size_t end = s_sdFolder.rfind('/');
    openSdFolder(end == std::string::npos ? "" : s_sdFolder.substr(0U, end));
  } else {
    patternsClose();
  }
}

static void createListScreen() {
  s_listScreen = createScreen();
  createButton(s_listScreen, MARGIN, 20, 168, 88, "Back", FONT_MEDIUM, onListBack);
  for (int32_t i = 0; i < NUM_TABS; i++) {
    const char *name = i == TAB_OWN    ? "My patterns"
                       : i == TAB_CARD ? "SD card"
                                       : techniqueName(static_cast<Technique>(i - 1));
    s_tabs[i] = createButton(
        s_listScreen, 232 + i * 292, 20, 276, 88, name, FONT_MEDIUM,
        [](lv_event_t *event) { openTab(static_cast<int32_t>(eventNumber(event))); },
        reinterpret_cast<void *>(static_cast<intptr_t>(i)));
  }
  createButton(s_listScreen, UI_WIDTH - MARGIN - 168, 20, 168, 88, "New", FONT_MEDIUM, [](lv_event_t *) {
    askForSize("New pattern", 24U, 24U, false, [](uint16_t width, uint16_t height, Fill) {
      s_current = {0U, "", Technique::twoColors, Pattern(width, height)};
      s_fromCard = false;
      openEditor();
    });
  });
  s_cards = createBox(s_listScreen, 0, 128, UI_WIDTH, UI_HEIGHT - 128, COLOR_BACKGROUND);
  lv_obj_set_scrollable(s_cards, true);
  lv_obj_set_scroll_dir(s_cards, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(s_cards, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_pad_right(s_cards, MARGIN, 0);
  s_noPatterns = createLabel(s_listScreen, FONT_MEDIUM, MARGIN, 180,
                             "No patterns yet. Tap New to draw one, or change a ready-made pattern.");
  setTextColor(s_noPatterns, COLOR_MUTED);
}

// Page of one pattern, with the settings for knitting

constexpr int32_t BED_IMAGE_WIDTH = 600;
constexpr int32_t BED_IMAGE_HEIGHT = 354;
constexpr int32_t PAGE_X = 660;
constexpr int32_t PAGE_PITCH = Stepper::WIDTH + 20;

static lv_obj_t *s_pageScreen;
static std::unique_ptr<StitchImage> s_bedImage;
static lv_obj_t *s_fabricButton;
static lv_obj_t *s_name;
static lv_obj_t *s_details;
static lv_obj_t *s_note;
static Stepper s_firstNeedle;
static Stepper s_lastNeedle;
static Stepper s_rows;
static Stepper s_startRow;
static lv_obj_t *s_machineButton;
static lv_obj_t *s_repeatButton;
static lv_obj_t *s_sideButton;
static lv_obj_t *s_ribberButton;
static lv_obj_t *s_techniqueButton;
static lv_obj_t *s_saveButton;
static lv_obj_t *s_renameButton;
static lv_obj_t *s_deleteButton;

static uint8_t numNeedles() { return NUM_NEEDLES[static_cast<size_t>(s_settings.machine)]; }

/// The needles are counted from the center, like on the machine
static std::string needleName(int32_t needle) {
  const int32_t half = numNeedles() / 2;
  return needle < half ? "L " + std::to_string(half - needle) : "R " + std::to_string(needle - half + 1);
}

/// What the machine is going to knit, the first row is at the bottom
static void drawBedImage() {
  const int32_t cell = BED_IMAGE_WIDTH / numNeedles();
  const int32_t visibleRows = BED_IMAGE_HEIGHT / cell;
  const KnitRequest request = {s_current.pattern, s_settings};
  uint8_t line[MAX_LINE_BUFFER_LEN];
  int32_t lineRow = -1;
  s_bedImage->draw(cell, [&](int32_t needle, int32_t y) -> uint8_t {
    const int32_t row = visibleRows - 1 - y;
    if (row < 0 || row >= static_cast<int32_t>(s_settings.rows) || needle < s_settings.firstNeedle ||
        needle > s_settings.lastNeedle) {
      return needle < numNeedles() ? 15U : 0U;
    }
    if (row != lineRow) {
      selectNeedles(request, static_cast<uint32_t>(row), line);
      lineRow = row;
    }
    return (line[needle / 8] & (1U << (needle % 8))) == 0U ? 255U : 60U;
  });
}

static void updatePage() {
  static const char *const MACHINES[] = {"KH910/950", "KH900/930/940/965", "KH270"};
  const bool own = s_current.id != 0U;
  setText(s_name, s_current.name.c_str());
  setText(s_details, (sizeText(s_current.pattern) + " stitches").c_str());

  std::string note = warningText(s_current.pattern);
  if (usesRibber() && s_settings.secondPass) {
    note = std::string("Continue at the right side with yarn ") + (startColor(s_settings) == 0U ? "A." : "B.");
  }
  setTextColor(s_note, note.empty() ? COLOR_MUTED : COLOR_ATTENTION);
  if (note.empty() && usesRibber()) {
    note = "Yarn A: background, B: pattern. Main carriage: KC and both part buttons. Ribber: lili.";
  } else if (note.empty()) {
    static const char *const NOTES[] = {"Set the carriage for two colors. The selected needles knit the second one.",
                                        "Set the carriage to tuck. The needles that are not selected tuck.",
                                        "Set the carriage to slip. The needles that are not selected slip."};
    note = NOTES[static_cast<size_t>(s_current.technique)];
  }
  setText(s_note, note.c_str());

  s_firstNeedle.set(s_settings.firstNeedle, 0, s_settings.lastNeedle - 1);
  s_lastNeedle.set(s_settings.lastNeedle, s_settings.firstNeedle + 1, numNeedles() - 1);
  s_rows.set(static_cast<int32_t>(s_settings.rows), 1, 9999);
  s_startRow.set(static_cast<int32_t>(s_settings.startRow) + 1, 1, static_cast<int32_t>(s_settings.rows));

  setButtonText(s_machineButton, MACHINES[static_cast<size_t>(s_settings.machine)]);
  setButtonText(s_repeatButton, s_settings.repeatAcross ? "Repeat across" : "Once in the center");
  setButtonText(s_sideButton, s_settings.mirrored ? "Image: knit side" : "Image: purl side");
  setButtonText(s_techniqueButton, techniqueName(s_current.technique));
  setButtonText(s_ribberButton, s_settings.ribber ? "With ribber" : "Single bed");
  setVisible(s_ribberButton, s_current.technique == Technique::twoColors);
  setVisible(s_fabricButton, s_current.technique == Technique::twoColors);
  setVisible(s_techniqueButton, own || s_fromCard);
  setVisible(s_saveButton, s_fromCard);
  setVisible(s_renameButton, own);
  setVisible(s_deleteButton, own);
  drawBedImage();
}

static void onSettingChanged() {
  s_settings.firstNeedle = static_cast<uint8_t>(s_firstNeedle.value());
  s_settings.lastNeedle = static_cast<uint8_t>(s_lastNeedle.value());
  s_settings.rows = static_cast<uint32_t>(s_rows.value());
  const uint32_t startRow = std::min(static_cast<uint32_t>(s_startRow.value()), s_settings.rows) - 1U;
  if (startRow != s_settings.startRow) {
    s_settings.startRow = startRow;
    s_settings.secondPass = false;
  }
  updatePage();
}

static void onMachine(lv_event_t *) {
  // Keep the needles, counted from the center
  const int32_t oldHalf = numNeedles() / 2;
  s_settings.machine = static_cast<Machine_t>((static_cast<uint8_t>(s_settings.machine) + 1U) % NUM_MACHINES);
  const int32_t shift = numNeedles() / 2 - oldHalf;
  const int32_t first = LV_CLAMP(0, s_settings.firstNeedle + shift, numNeedles() - 2);
  const int32_t last = LV_CLAMP(first + 1, s_settings.lastNeedle + shift, numNeedles() - 1);
  s_settings.firstNeedle = static_cast<uint8_t>(first);
  s_settings.lastNeedle = static_cast<uint8_t>(last);
  updatePage();
}

static void onTechnique(lv_event_t *) {
  StoredPattern changed = s_current;
  changed.technique = static_cast<Technique>((static_cast<uint8_t>(changed.technique) + 1U) % 3U);
  if (s_fromCard) {
    s_current = changed; // the user can save it later
  } else {
    save(changed);
  }
  updatePage();
}

static void onKnit(lv_event_t *) {
  s_jobName = s_current.name;
  // It writes to the flash memory, so do it before the machine starts. The
  // pattern can be knitted even if this fails.
  s_store->saveSettings(s_settings);
  KnitRequest request = {s_current.pattern, s_settings};
  request.settings.ribber = usesRibber();
  s_startKnitting(request);
  patternsClose();
}

static void openPage() {
  updatePage();
  show(s_pageScreen);
}

static void createPageScreen() {
  s_pageScreen = createScreen();
  s_bedImage.reset(new StitchImage(s_pageScreen, 24, 15, BED_IMAGE_WIDTH, BED_IMAGE_HEIGHT, COLOR_GOOD));
  s_name = createLabel(s_pageScreen, FONT_LARGE, PAGE_X, 16);
  lv_obj_set_width(s_name, 716);
  lv_label_set_long_mode(s_name, LV_LABEL_LONG_MODE_DOTS);
  s_details = createLabel(s_pageScreen, FONT_SMALL, PAGE_X, 74);
  s_note = createLabel(s_pageScreen, FONT_SMALL, PAGE_X, 110);
  setTextColor(s_details, COLOR_MUTED);
  createButton(s_pageScreen, PAGE_X + 3 * PAGE_PITCH + 120, 16, 168, 76, "Back", FONT_MEDIUM,
               [](lv_event_t *) {
                 if (s_current.id != 0U) {
                   // It can be a changed copy of a ready-made pattern
                   s_tab = TAB_OWN;
                   closeSd();
                 }
                 openList();
               });

  constexpr int32_t STEPPER_Y = 156;
  s_firstNeedle.create(s_pageScreen, PAGE_X, STEPPER_Y, "From needle", onSettingChanged, needleName);
  s_lastNeedle.create(s_pageScreen, PAGE_X + PAGE_PITCH, STEPPER_Y, "To needle", onSettingChanged, needleName);
  s_rows.create(s_pageScreen, PAGE_X + 2 * PAGE_PITCH, STEPPER_Y, "Rows", onSettingChanged);
  s_startRow.create(s_pageScreen, PAGE_X + 3 * PAGE_PITCH, STEPPER_Y, "Start at row", onSettingChanged);

  constexpr int32_t BUTTON_Y = 288;
  constexpr int32_t BUTTON_HEIGHT = 76;
  s_machineButton =
      createButton(s_pageScreen, PAGE_X, BUTTON_Y, Stepper::WIDTH, BUTTON_HEIGHT, "", FONT_SMALL, onMachine);
  s_repeatButton = createButton(s_pageScreen, PAGE_X + PAGE_PITCH, BUTTON_Y, Stepper::WIDTH, BUTTON_HEIGHT, "",
                                FONT_SMALL, [](lv_event_t *) {
                                  s_settings.repeatAcross = !s_settings.repeatAcross;
                                  updatePage();
                                });
  s_sideButton = createButton(s_pageScreen, PAGE_X + 2 * PAGE_PITCH, BUTTON_Y, Stepper::WIDTH, BUTTON_HEIGHT, "",
                              FONT_SMALL, [](lv_event_t *) {
                                s_settings.mirrored = !s_settings.mirrored;
                                updatePage();
                              });
  s_ribberButton = createButton(s_pageScreen, PAGE_X + 3 * PAGE_PITCH, BUTTON_Y, Stepper::WIDTH, BUTTON_HEIGHT, "",
                                FONT_SMALL, [](lv_event_t *) {
                                  s_settings.ribber = !s_settings.ribber;
                                  s_settings.secondPass = false;
                                  updatePage();
                                });
  // Belongs to the pattern, everything below to the job
  s_techniqueButton = createButton(s_pageScreen, PAGE_X + 3 * PAGE_PITCH - 188, 16, Stepper::WIDTH, BUTTON_HEIGHT, "",
                                   FONT_SMALL, onTechnique);

  constexpr int32_t ACTION_Y = 380;
  constexpr int32_t ACTION_HEIGHT = 84;
  s_fabricButton = createButton(s_pageScreen, 24, ACTION_Y, BED_IMAGE_WIDTH, ACTION_HEIGHT, "Show knitted", FONT_MEDIUM,
                                [](lv_event_t *) { show(fabricOpen({s_current.pattern, s_settings})); });
  setButtonActive(
      createButton(s_pageScreen, PAGE_X, ACTION_Y, Stepper::WIDTH, ACTION_HEIGHT, "Knit", FONT_MEDIUM, onKnit), true);
  createButton(s_pageScreen, PAGE_X + PAGE_PITCH, ACTION_Y, Stepper::WIDTH, ACTION_HEIGHT, "Edit", FONT_MEDIUM,
               [](lv_event_t *) { openEditor(); });
  s_saveButton = createButton(s_pageScreen, PAGE_X + 2 * PAGE_PITCH, ACTION_Y, Stepper::WIDTH, ACTION_HEIGHT, "Save",
                              FONT_MEDIUM, [](lv_event_t *) {
                                askForName(proposeName(s_current.name), [](const std::string &name) {
                                  StoredPattern copy = s_current;
                                  copy.name = name;
                                  save(copy);
                                  updatePage();
                                });
                              });
  s_renameButton = createButton(s_pageScreen, PAGE_X + 2 * PAGE_PITCH, ACTION_Y, Stepper::WIDTH, ACTION_HEIGHT,
                                "Rename", FONT_MEDIUM, [](lv_event_t *) {
                                  askForName(s_current.name, [](const std::string &name) {
                                    StoredPattern renamed = s_current;
                                    renamed.name = name;
                                    save(renamed);
                                    updatePage();
                                  });
                                });
  s_deleteButton = createButton(s_pageScreen, PAGE_X + 3 * PAGE_PITCH, ACTION_Y, Stepper::WIDTH, ACTION_HEIGHT,
                                "Delete", FONT_MEDIUM, [](lv_event_t *) {
                                  showQuestion(s_pageScreen, "Delete this pattern? This cannot be undone.", "Cancel",
                                               "Delete", [] {
                                                 s_store->remove(s_current.id);
                                                 openList();
                                               });
                                });
}

// Editor

constexpr int32_t OVERVIEW_CELL = 3;
constexpr int32_t OVERVIEW_COLUMNS = EDITOR_OVERVIEW_WIDTH / OVERVIEW_CELL;
constexpr int32_t OVERVIEW_ROWS = EDITOR_OVERVIEW_HEIGHT / OVERVIEW_CELL;
constexpr int32_t MAX_COLUMN_LABELS = 12;
constexpr int32_t MAX_ROW_LABELS = 5;

static lv_obj_t *s_editorScreen;
static PatternEditor s_editor;
static lv_obj_t *s_grid;
static lv_obj_t *s_columnLabels[MAX_COLUMN_LABELS];
static lv_obj_t *s_rowLabels[MAX_ROW_LABELS];
static std::unique_ptr<StitchImage> s_overview;
static lv_obj_t *s_frame;
static lv_obj_t *s_info;
static lv_obj_t *s_undoButton;
static lv_obj_t *s_redoButton;
static lv_obj_t *s_moveButton;

static int32_t s_cell = EDITOR_CELL;
// Top left stitch of the visible part. The first row is always at the bottom,
// so `s_viewY` is negative if the pattern is lower than the grid.
static int32_t s_viewX = 0;
static int32_t s_viewY = 0;
static int32_t s_overviewY = 0;

static bool s_moving = false;   // the finger moves the pattern instead of drawing
static bool s_dragging = false; // ... and is on the grid
static lv_point_t s_dragStart;
static Pattern s_dragged;

static int32_t visibleColumns() { return EDITOR_GRID_WIDTH / s_cell; }
static int32_t visibleRows() { return EDITOR_GRID_HEIGHT / s_cell; }

static const Pattern &shownPattern() { return s_dragging ? s_dragged : s_editor.pattern(); }

struct Stitch {
  bool selected;
  bool repeat; // outside of the pattern
};

static Stitch stitchAt(const Pattern &pattern, int32_t x, int32_t y) {
  const int32_t width = pattern.width();
  const int32_t height = pattern.height();
  const bool inside = x >= 0 && x < width && y >= 0 && y < height;
  return {pattern.get(static_cast<uint16_t>((x % width + width) % width),
                      static_cast<uint16_t>((y % height + height) % height)),
          !inside};
}

static void drawGrid(lv_event_t *event) {
  lv_layer_t *layer = lv_event_get_layer(event);
  const Pattern &pattern = shownPattern();
  lv_draw_rect_dsc_t style;
  lv_draw_rect_dsc_init(&style);
  for (int32_t row = 0; row < visibleRows(); row++) {
    const int32_t y = EDITOR_GRID_Y + row * s_cell;
    if (y > layer->_clip_area.y2 || y + s_cell <= layer->_clip_area.y1) {
      continue;
    }
    for (int32_t column = 0; column < visibleColumns(); column++) {
      const int32_t x = EDITOR_GRID_X + column * s_cell;
      if (x > layer->_clip_area.x2 || x + s_cell <= layer->_clip_area.x1) {
        continue;
      }
      const Stitch stitch = stitchAt(pattern, s_viewX + column, s_viewY + row);
      style.bg_color = lv_color_hex(stitch.repeat ? (stitch.selected ? 0x23573CU : 0x161D22U)
                                                  : (stitch.selected ? COLOR_GOOD : 0x33404AU));
      const lv_area_t area = {x + 1, y + 1, x + s_cell - 2, y + s_cell - 2};
      lv_draw_rect(layer, &style, &area);
    }
  }
}

static void drawOverview() {
  const Pattern &pattern = shownPattern();
  s_overview->draw(OVERVIEW_CELL, [&](int32_t x, int32_t y) -> uint8_t {
    const Stitch stitch = stitchAt(pattern, x, s_overviewY + y);
    return stitch.repeat ? (stitch.selected ? 90U : 12U) : (stitch.selected ? 255U : 45U);
  });
}

/// Numbers of every fifth stitch and row
static void updateRulers() {
  const Pattern &pattern = shownPattern();
  int32_t used = 0;
  for (int32_t column = 0; column < visibleColumns() && used < MAX_COLUMN_LABELS; column++) {
    const int32_t number = s_viewX + column + 1;
    if (number % 5 == 0 && number <= pattern.width()) {
      setText(s_columnLabels[used], std::to_string(number).c_str());
      lv_obj_set_x(s_columnLabels[used], EDITOR_GRID_X + column * s_cell + s_cell / 2 - 30);
      used++;
    }
  }
  for (int32_t i = 0; i < MAX_COLUMN_LABELS; i++) {
    setVisible(s_columnLabels[i], i < used);
  }
  used = 0;
  for (int32_t row = 0; row < visibleRows() && used < MAX_ROW_LABELS; row++) {
    const int32_t number = pattern.height() - (s_viewY + row);
    if (number % 5 == 0 && number <= pattern.height()) {
      setText(s_rowLabels[used], std::to_string(number).c_str());
      lv_obj_set_y(s_rowLabels[used], EDITOR_GRID_Y + row * s_cell + s_cell / 2 - 16);
      used++;
    }
  }
  for (int32_t i = 0; i < MAX_ROW_LABELS; i++) {
    setVisible(s_rowLabels[i], i < used);
  }
}

static void updateInfo() {
  const Pattern &pattern = s_editor.pattern();
  const std::string warning = warningText(pattern);
  setText(s_info, (sizeText(pattern) + (warning.empty() ? "" : "  " + warning)).c_str());
  setTextColor(s_info, warning.empty() ? COLOR_MUTED : COLOR_ATTENTION);
  setTextColor(s_undoButton, s_editor.canUndo() ? COLOR_TEXT : COLOR_NEEDLE_IDLE);
  setTextColor(s_redoButton, s_editor.canRedo() ? COLOR_TEXT : COLOR_NEEDLE_IDLE);
}

static int32_t limitView(int32_t position, int32_t size, int32_t visible, bool atEnd) {
  return size <= visible ? (atEnd ? size - visible : 0) : LV_CLAMP(0, position, size - visible);
}

/// \param moveOverview `false` while the finger is on the overview
static void setView(int32_t x, int32_t y, bool moveOverview = true) {
  const Pattern &pattern = s_editor.pattern();
  s_viewX = limitView(x, pattern.width(), visibleColumns(), false);
  s_viewY = limitView(y, pattern.height(), visibleRows(), true);
  if (moveOverview) {
    s_overviewY = limitView(s_viewY + (visibleRows() - OVERVIEW_ROWS) / 2, pattern.height(), OVERVIEW_ROWS, true);
  }
  setVisible(s_frame, pattern.width() > visibleColumns() || pattern.height() > visibleRows());
  lv_obj_set_pos(s_frame, EDITOR_OVERVIEW_X + s_viewX * OVERVIEW_CELL, (s_viewY - s_overviewY) * OVERVIEW_CELL);
  lv_obj_set_size(s_frame, visibleColumns() * OVERVIEW_CELL, visibleRows() * OVERVIEW_CELL);
  updateRulers();
  lv_obj_invalidate(s_grid);
  if (moveOverview) {
    drawOverview();
  }
}

static void updateEditor() {
  setView(s_viewX, s_viewY);
  updateInfo();
}

static void applyToPattern(const Pattern &pattern) {
  s_editor.apply(pattern);
  updateEditor();
}

static void onGrid(lv_event_t *event) {
  const lv_event_code_t code = lv_event_get_code(event);
  lv_point_t point;
  lv_indev_get_point(lv_indev_active(), &point);
  const int32_t column = (point.x - EDITOR_GRID_X) / s_cell;
  const int32_t row = (point.y - EDITOR_GRID_Y) / s_cell;
  const bool onGrid = point.x >= EDITOR_GRID_X && point.y >= EDITOR_GRID_Y && column < visibleColumns() &&
                      row < visibleRows();

  if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    if (s_dragging) {
      s_dragging = false;
      s_editor.apply(s_dragged);
    }
    s_editor.endStroke();
    updateEditor();
    return;
  }
  if (!onGrid) {
    return;
  }

  if (s_moving) {
    if (code == LV_EVENT_PRESSED) {
      s_dragStart = {column, row};
      s_dragged = s_editor.pattern();
      s_dragging = true;
    } else if (s_dragging) {
      const Pattern moved = shifted(s_editor.pattern(), column - s_dragStart.x, row - s_dragStart.y);
      if (moved != s_dragged) {
        s_dragged = moved;
        lv_obj_invalidate(s_grid);
        drawOverview();
      }
    }
    return;
  }

  const Pattern before = s_editor.pattern();
  if (code == LV_EVENT_PRESSED) {
    s_editor.beginStroke(s_viewX + column, s_viewY + row);
  } else {
    s_editor.continueStroke(s_viewX + column, s_viewY + row);
  }
  if (s_editor.pattern() != before) {
    lv_obj_invalidate(s_grid);
    drawOverview();
  }
}

static void onOverview(lv_event_t *event) {
  if (lv_event_get_code(event) == LV_EVENT_PRESSED || lv_event_get_code(event) == LV_EVENT_PRESSING) {
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    // The overview does not move below the finger
    setView((point.x - EDITOR_OVERVIEW_X) / OVERVIEW_CELL - visibleColumns() / 2,
            s_overviewY + point.y / OVERVIEW_CELL - visibleRows() / 2, false);
  } else {
    updateEditor();
  }
}

static void saveAs(const std::string &name) {
  if (save({0U, name, s_current.technique, s_editor.pattern()})) {
    s_editor.markSaved();
  }
}

static void onSave(lv_event_t *) {
  if (s_current.id == 0U) {
    askForName(proposeName(s_current.name), saveAs);
  } else if (save({s_current.id, s_current.name, s_current.technique, s_editor.pattern()})) {
    s_editor.markSaved();
  }
}

static void leaveEditor() {
  if (s_current.name.empty()) {
    openList(); // a new pattern that has never been saved
  } else {
    openPattern(s_current);
  }
}

static void setMoving(bool moving) {
  s_moving = moving;
  setButtonActive(s_moveButton, moving);
}

static void openEditor() {
  s_editor.open(s_current.pattern);
  s_cell = EDITOR_CELL;
  setMoving(false);
  show(s_editorScreen);
  setView(0, MAX_PATTERN_HEIGHT); // the first row
  updateInfo();
}

static lv_obj_t *createEditorButton(int32_t row, int32_t column, const char *text, lv_event_cb_t callback) {
  return createButton(s_editorScreen, EDITOR_OVERVIEW_X + 4 + column * 149, 202 + row * 92, 139, 82, text, FONT_SMALL,
                      callback);
}

static void createEditorScreen() {
  s_editorScreen = createScreen();
  for (lv_obj_t *&label : s_columnLabels) {
    label = createLabel(s_editorScreen, FONT_SMALL, 0, 6);
    lv_obj_set_width(label, 60);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    setTextColor(label, COLOR_MUTED);
  }
  for (lv_obj_t *&label : s_rowLabels) {
    label = createLabel(s_editorScreen, FONT_SMALL, 0, 0);
    lv_obj_set_width(label, EDITOR_GRID_X - 4);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    setTextColor(label, COLOR_MUTED);
  }

  s_grid = createBox(s_editorScreen, EDITOR_GRID_X, EDITOR_GRID_Y, EDITOR_GRID_WIDTH, EDITOR_GRID_HEIGHT,
                     COLOR_BACKGROUND);
  lv_obj_set_clickable(s_grid, true);
  lv_obj_add_event_cb(s_grid, drawGrid, LV_EVENT_DRAW_MAIN, nullptr);
  s_overview.reset(new StitchImage(s_editorScreen, EDITOR_OVERVIEW_X, 0, EDITOR_OVERVIEW_WIDTH, EDITOR_OVERVIEW_HEIGHT,
                                   COLOR_GOOD));
  s_frame = createBox(s_editorScreen, 0, 0, 0, 0, COLOR_BACKGROUND);
  lv_obj_set_style_bg_opa(s_frame, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(s_frame, 3, 0);
  lv_obj_set_style_border_color(s_frame, lv_color_hex(COLOR_ATTENTION), 0);
  lv_obj_t *touchArea = createBox(s_editorScreen, EDITOR_OVERVIEW_X, 0, EDITOR_OVERVIEW_WIDTH, EDITOR_OVERVIEW_HEIGHT,
                                  COLOR_BACKGROUND);
  lv_obj_set_style_bg_opa(touchArea, LV_OPA_TRANSP, 0);
  lv_obj_set_clickable(touchArea, true);
  for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
    lv_obj_add_event_cb(s_grid, onGrid, code, nullptr);
    lv_obj_add_event_cb(touchArea, onOverview, code, nullptr);
  }
  s_info = createLabel(s_editorScreen, FONT_SMALL, EDITOR_OVERVIEW_X + 4, 158);
  lv_obj_set_width(s_info, EDITOR_OVERVIEW_WIDTH - 8);
  lv_label_set_long_mode(s_info, LV_LABEL_LONG_MODE_DOTS);

  s_undoButton = createEditorButton(0, 0, "Undo", [](lv_event_t *) {
    s_editor.undo();
    updateEditor();
  });
  s_redoButton = createEditorButton(0, 1, "Redo", [](lv_event_t *) {
    s_editor.redo();
    updateEditor();
  });
  createEditorButton(0, 2, "Zoom", [](lv_event_t *) {
    const int32_t bottom = s_viewY + visibleRows();
    s_cell = s_cell == EDITOR_CELL ? EDITOR_CELL / 2 : EDITOR_CELL;
    setView(s_viewX, bottom - visibleRows());
  });
  createEditorButton(0, 3, "Size", [](lv_event_t *) {
    askForSize("Size", s_editor.pattern().width(), s_editor.pattern().height(), true,
               [](uint16_t width, uint16_t height, Fill fill) {
                 applyToPattern(resized(s_editor.pattern(), width, height, fill));
               });
  });
  createEditorButton(1, 0, "Mirror", [](lv_event_t *) { applyToPattern(mirrored(s_editor.pattern())); });
  createEditorButton(1, 1, "Flip", [](lv_event_t *) { applyToPattern(flipped(s_editor.pattern())); });
  createEditorButton(1, 2, "Invert", [](lv_event_t *) { applyToPattern(inverted(s_editor.pattern())); });
  createEditorButton(1, 3, "Clear", [](lv_event_t *) {
    applyToPattern(Pattern(s_editor.pattern().width(), s_editor.pattern().height()));
  });
  createEditorButton(2, 0, "Back", [](lv_event_t *) {
    if (s_editor.isChanged()) {
      showQuestion(s_editorScreen, "Discard the changes that are not saved?", "Keep editing", "Discard", leaveEditor);
    } else {
      leaveEditor();
    }
  });
  s_moveButton = createEditorButton(2, 1, "Move", [](lv_event_t *) { setMoving(!s_moving); });
  createEditorButton(2, 2, "Save as", [](lv_event_t *) { askForName(proposeName(s_current.name), saveAs); });
  setButtonActive(createEditorButton(2, 3, "Save", onSave), true);
}

// Public functions

void patternsCreate(PatternStore *store, CardReader *card, StartKnitting startKnitting, void (*screenChanged)()) {
  s_store = store;
  s_card = card;
  s_startKnitting = startKnitting;
  s_screenChanged = screenChanged;
  s_store->loadSettings(&s_settings);
  createListScreen();
  createPageScreen();
  createEditorScreen();
  fabricCreate(store, [] { show(s_pageScreen); });
}

void patternsOpen() {
  openTab(s_store->patterns().empty() ? 1 : TAB_OWN);
  show(s_listScreen);
}

void patternsClose() {
  closeSd();
  show(nullptr);
}

void patternsContinue(uint32_t row, bool secondPass) {
  if (row > 0U) { // otherwise it has not been started yet
    s_settings.startRow = std::min(row, s_settings.rows) - 1U;
    s_settings.secondPass = secondPass;
  }
  updatePage();
  show(s_pageScreen);
}

lv_obj_t *patternsScreen() { return s_screen; }

const char *patternsJobName() { return s_jobName.c_str(); }

#endif // ARDUINO_AYAB_ESP32P4
