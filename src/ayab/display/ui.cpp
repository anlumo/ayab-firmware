/*!
 * \file ui.cpp
 * \brief The screens, made with LVGL.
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

#include "ui.h"

#include <lvgl.h>

#include "ui_widgets.h"

LV_FONT_DECLARE(ayab_font_row)
LV_FONT_DECLARE(ayab_font_title)

// Needle bed
constexpr int32_t BED_Y = 318;
constexpr int32_t BED_HEIGHT = 84;
constexpr int32_t MARKER_WIDTH = 108;
constexpr int32_t MARKER_HEIGHT = 56;

constexpr uint8_t NUM_SOLENOIDS = 16U;

static SendCommand s_sendCommand = nullptr;
static DisplayStatus s_status = {};

static lv_obj_t *s_mainScreen;
static lv_obj_t *s_title;
static lv_obj_t *s_hint;
static lv_obj_t *s_rowCaption;
static lv_obj_t *s_row;
static lv_obj_t *s_total;
static lv_obj_t *s_yarn;
static lv_obj_t *s_bed;
static lv_obj_t *s_marker;
static lv_obj_t *s_markerLabel;
static lv_obj_t *s_scale[5];
static lv_obj_t *s_patternsButton;
static lv_obj_t *s_testButton;
static lv_obj_t *s_stopButton;
static lv_obj_t *s_stopDialog = nullptr;
static lv_obj_t *s_version;

static lv_obj_t *s_testScreen;
static lv_obj_t *s_solenoids[NUM_SOLENOIDS];
enum { SENSOR_LEFT, SENSOR_RIGHT, NUM_SENSORS };
static lv_obj_t *s_sensorBar[NUM_SENSORS];
static lv_obj_t *s_sensorText[NUM_SENSORS];
enum { SIGNAL_KNIT, SIGNAL_LACE, SIGNAL_A, SIGNAL_B, SIGNAL_BELT, NUM_SIGNALS };
static lv_obj_t *s_signals[NUM_SIGNALS];

static void onButton(lv_event_t *event) {
  const auto packed = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(event)));
  s_sendCommand({static_cast<DisplayAction>(packed >> 8U), static_cast<uint8_t>(packed & 0xFFU)});
}

static lv_obj_t *createCommandButton(lv_obj_t *parent, int32_t x, int32_t y, int32_t width, int32_t height,
                                     const char *text, DisplayAction action, uint8_t value = 0U) {
  const uintptr_t packed = (static_cast<uintptr_t>(action) << 8U) | value;
  return createButton(parent, x, y, width, height, text, FONT_MEDIUM, onButton, reinterpret_cast<void *>(packed));
}

// Main screen

static int32_t needlePitch(uint8_t numNeedles) { return numNeedles > 112U ? 9 : 16; }

static int32_t needleX(int32_t needle, uint8_t numNeedles) {
  const int32_t pitch = needlePitch(numNeedles);
  return (UI_WIDTH - numNeedles * pitch) / 2 + needle * pitch;
}

/// The selected needles stick out, like on the machine
static void drawBed(lv_event_t *event) {
  lv_layer_t *layer = lv_event_get_layer(event);
  lv_draw_rect_dsc_t style;
  lv_draw_rect_dsc_init(&style);
  const int32_t width = needlePitch(s_status.numNeedles) - 2;
  for (uint8_t i = 0U; i < s_status.numNeedles; i++) {
    int32_t height = 20;
    uint32_t color = COLOR_NEEDLE_UNUSED;
    if (s_status.needles[i] == NeedleState::selected) {
      height = BED_HEIGHT;
      color = COLOR_GOOD;
    } else if (s_status.needles[i] == NeedleState::idle) {
      height = 44;
      color = COLOR_NEEDLE_IDLE;
    }
    style.bg_color = lv_color_hex(color);
    const int32_t x = needleX(i, s_status.numNeedles) + 1;
    const lv_area_t area = {x, BED_Y + BED_HEIGHT - height, x + width - 1, BED_Y + BED_HEIGHT - 1};
    lv_draw_rect(layer, &style, &area);
  }
}

static bool isStoppable(const DisplayStatus &status) {
  return status.patternJob && status.view != DisplayView::finished;
}

static void askToStop(lv_event_t *) {
  s_stopDialog = showQuestion(s_mainScreen, "Stop knitting? You can continue with the same row later.", "Keep knitting",
                              "Stop knitting", [] {
                                s_sendCommand({DisplayAction::stopPattern, 0U});
                                patternsContinue(s_status.row, s_status.secondPass);
                              });
  lv_obj_add_event_cb(s_stopDialog, [](lv_event_t *) { s_stopDialog = nullptr; }, LV_EVENT_DELETE, nullptr);
}

static void createMainScreen() {
  s_mainScreen = createScreen();

  s_title = createLabel(s_mainScreen, &ayab_font_title, MARGIN, 32);
  s_hint = createLabel(s_mainScreen, FONT_MEDIUM, MARGIN, 128);
  lv_label_set_long_mode(s_hint, LV_LABEL_LONG_MODE_WRAP);

  s_row = createLabel(s_mainScreen, &ayab_font_row, 0, 0);
  lv_obj_align(s_row, LV_ALIGN_TOP_RIGHT, -MARGIN, 36);
  s_rowCaption = createLabel(s_mainScreen, FONT_LARGE, 0, 0);
  s_total = createLabel(s_mainScreen, FONT_LARGE, 0, 0);
  s_yarn = createLabel(s_mainScreen, FONT_LARGE, 900, 130);
  setTextColor(s_rowCaption, COLOR_MUTED);

  s_bed = createBox(s_mainScreen, 0, BED_Y, UI_WIDTH, BED_HEIGHT, COLOR_BACKGROUND);
  lv_obj_set_style_bg_opa(s_bed, LV_OPA_TRANSP, 0);
  lv_obj_add_event_cb(s_bed, drawBed, LV_EVENT_DRAW_MAIN, nullptr);
  for (lv_obj_t *&label : s_scale) {
    label = createLabel(s_mainScreen, FONT_SMALL, 0, BED_Y + BED_HEIGHT + 12);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(label, 100);
    setTextColor(label, COLOR_MUTED);
  }

  s_marker = createBox(s_mainScreen, 0, BED_Y - MARKER_HEIGHT - 10, MARKER_WIDTH, MARKER_HEIGHT, COLOR_TEXT);
  lv_obj_set_style_radius(s_marker, 10, 0);
  s_markerLabel = createLabel(s_marker, FONT_MEDIUM, 0, 0);
  setTextColor(s_markerLabel, COLOR_BACKGROUND);
  lv_obj_center(s_markerLabel);

  s_patternsButton = createButton(s_mainScreen, MARGIN, 332, 360, 100, "Patterns", FONT_MEDIUM,
                                  [](lv_event_t *) { patternsOpen(); });
  setButtonActive(s_patternsButton, true);
  s_testButton = createCommandButton(s_mainScreen, MARGIN + 384, 332, 360, 100, "Hardware test", DisplayAction::startTest);
  s_stopButton = createButton(s_mainScreen, 900, 28, 200, 88, "Stop", FONT_MEDIUM, askToStop);
  char text[48];
  snprintf(text, sizeof(text), "Firmware %u.%u.%u", FW_VERSION_MAJ, FW_VERSION_MIN, FW_VERSION_PATCH);
  s_version = createLabel(s_mainScreen, FONT_SMALL, 0, 0, text);
  setTextColor(s_version, COLOR_MUTED);
  lv_obj_align(s_version, LV_ALIGN_BOTTOM_RIGHT, -MARGIN, -MARGIN);
}

static const char *machineName(Machine_t machine) {
  switch (machine) {
  case Machine_t::Kh910:
    return "KH910, KH950";
  case Machine_t::Kh930:
    return "KH900, KH930, KH940, KH965";
  case Machine_t::Kh270:
    return "KH270";
  default:
    return "";
  }
}

static const char *errorText(Err_t error) {
  switch (error) {
  case ErrorCode::checksum_error:
  case ErrorCode::expected_longer_message:
    return "The computer sent a damaged message. Try again, or use another USB cable.";
  case ErrorCode::needle_value_invalid:
    return "The pattern does not fit on the needle bed. Check the needles in the AYAB app.";
  case ErrorCode::no_machine_type:
    return "Choose the machine type in the AYAB app.";
  default:
    return "The machine was not ready for the computer. Start again in the AYAB app.";
  }
}

struct ViewText {
  const char *title;
  uint32_t color;
  const char *hint;
};

static ViewText viewText(DisplayView view) {
  switch (view) {
  case DisplayView::idle:
    return {"Ready to knit", COLOR_TEXT, "Start knitting in the AYAB app, or choose a stored pattern."};
  case DisplayView::findCarriage:
    return {"Move the carriage", COLOR_ATTENTION,
            "Start outside a turn mark and move it inwards."};
  case DisplayView::ready:
    return {"Ready", COLOR_GOOD, "Waiting for the computer to send the first row."};
  case DisplayView::knitting:
    return {"Knitting", COLOR_GOOD, nullptr};
  case DisplayView::waitingForLine:
    return {"Stop", COLOR_BAD, "The computer has not sent the next row. Check the USB cable and the AYAB app."};
  case DisplayView::lastPass:
    return {"Pattern complete", COLOR_ATTENTION, "Move across once more to finish."};
  case DisplayView::finished:
    return {"Finished", COLOR_GOOD, "Start the next pattern here or in the AYAB app."};
  default:
    return {"Error", COLOR_BAD, "Check the AYAB app."};
  }
}

static void updateRow(const DisplayStatus &status) {
  const bool visible = status.row > 0U;
  setVisible(s_row, visible);
  setVisible(s_rowCaption, visible);
  setVisible(s_total, visible && status.patternJob && status.view != DisplayView::finished);
  if (!visible) {
    return;
  }
  char text[16];
  snprintf(text, sizeof(text), "%lu", static_cast<unsigned long>(status.row));
  bool changed = setText(s_row, text);
  // The PC does not send the row, only the lines for each color
  const char *caption = status.severalColors && !status.patternJob ? "Pass" : status.view == DisplayView::finished ? "Rows" : "Row";
  changed = setText(s_rowCaption, caption) || changed;
  snprintf(text, sizeof(text), "of %lu", static_cast<unsigned long>(status.totalRows));
  changed = setText(s_total, text) || changed;
  if (changed) {
    lv_obj_align_to(s_rowCaption, s_row, LV_ALIGN_OUT_LEFT_TOP, -28, 6);
    lv_obj_align_to(s_total, s_row, LV_ALIGN_OUT_LEFT_BOTTOM, -28, -4);
  }
}

static void updateBed(const DisplayStatus &status, bool visible, bool changed) {
  setVisible(s_bed, visible);
  for (lv_obj_t *label : s_scale) {
    setVisible(label, visible);
  }
  const bool carriageKnown = status.carriage != Carriage_t::NoCarriage && status.view != DisplayView::findCarriage;
  setVisible(s_marker, visible && carriageKnown);
  if (!visible) {
    return;
  }
  if (changed) {
    // The needles are counted from the center
    const int32_t half = status.numNeedles / 2;
    for (int32_t i = 0; i < 5; i++) {
      const int32_t distance = LV_ABS(i - 2) * half / 2;
      char text[8];
      snprintf(text, sizeof(text), "%d", static_cast<int>(distance));
      setText(s_scale[i], text);
      lv_obj_set_x(s_scale[i], needleX(i * half / 2, status.numNeedles) - 50);
    }
    lv_obj_invalidate(s_bed);
  }

  const char carriage = status.carriage == Carriage_t::Lace ? 'L' : status.carriage == Carriage_t::Garter ? 'G' : 'K';
  char text[16];
  if (status.direction == Direction_t::Left) {
    snprintf(text, sizeof(text), LV_SYMBOL_LEFT " %c", carriage);
  } else {
    snprintf(text, sizeof(text), "%c " LV_SYMBOL_RIGHT, carriage);
  }
  setText(s_markerLabel, text);
  // The carriage can leave the needle bed, but the marker stays on the display
  int32_t x = needleX(status.carriageNeedle, status.numNeedles) - MARKER_WIDTH / 2;
  x = LV_CLAMP(4, x, UI_WIDTH - MARKER_WIDTH - 4);
  if (x != lv_obj_get_style_x(s_marker, LV_PART_MAIN)) {
    lv_obj_set_x(s_marker, x);
  }
}

/// Neither the PC nor a stored pattern uses the machine
static bool isMachineIdle(DisplayView view) { return view == DisplayView::idle || view == DisplayView::finished; }

static void updateMainScreen(const DisplayStatus &status, bool bedChanged) {
  ViewText text = viewText(status.view);
  uint32_t hintColor = COLOR_MUTED;
  if (status.view == DisplayView::knitting) {
    text.hint = status.patternJob ? patternsJobName() : machineName(status.machine);
  } else if (status.view == DisplayView::findCarriage && status.patternJob) {
    text.hint = "Start outside a turn mark and move it to the other side. This selects the needles of the first row.";
  }
  const char yarn = static_cast<char>('A' + status.color % 26);
  char buffer[80];
  if (status.ribber && status.view == DisplayView::findCarriage) {
    // Then the yarn is always changed at the left side
    snprintf(buffer, sizeof(buffer), "Start at the %s side with yarn %c, outside the turn mark.",
             status.secondPass ? "right" : "left", yarn);
    text.hint = buffer;
  } else if (status.yarnChange && (status.view == DisplayView::knitting || status.view == DisplayView::lastPass)) {
    snprintf(buffer, sizeof(buffer), "Change to yarn %c", yarn);
    text.title = buffer;
    text.color = COLOR_ATTENTION;
  }
  if (status.error != ErrorCode::success && (status.view == DisplayView::idle || status.view == DisplayView::ready ||
                                             status.view == DisplayView::findCarriage)) {
    text.hint = errorText(status.error);
    hintColor = COLOR_BAD;
  }
  const bool showYarn = status.severalColors && status.row > 0U && status.view != DisplayView::finished;
  setVisible(s_yarn, showYarn);
  setText(s_yarn, (std::string("Yarn ") + yarn).c_str());
  const int32_t hintWidth = showYarn ? 830 : 1080;
  if (lv_obj_get_style_width(s_hint, LV_PART_MAIN) != hintWidth) {
    lv_obj_set_width(s_hint, hintWidth);
  }
  setText(s_title, text.title);
  setTextColor(s_title, text.color);
  setText(s_hint, text.hint);
  setTextColor(s_hint, hintColor);

  const bool canTest = isMachineIdle(status.view);
  setVisible(s_testButton, canTest);
  setVisible(s_patternsButton, canTest);
  setVisible(s_stopButton, isStoppable(status));
  if (s_stopDialog != nullptr && !isStoppable(status)) {
    closeDialog(s_stopDialog);
    s_stopDialog = nullptr;
  }
  setVisible(s_version, canTest);
  updateRow(status);
  updateBed(status, !canTest && status.numNeedles > 0U, bedChanged);
}

// Hardware test

static void createTestScreen() {
  s_testScreen = createScreen();
  createLabel(s_testScreen, FONT_LARGE, MARGIN, 36, "Hardware test");
  createCommandButton(s_testScreen, 1420, 20, 216, 88, "Beep", DisplayAction::beep);
  createCommandButton(s_testScreen, 1656, 20, 216, 88, "Exit", DisplayAction::quitTest);

  constexpr int32_t PITCH = 115;
  for (uint8_t i = 0U; i < NUM_SOLENOIDS; i++) {
    char text[4];
    snprintf(text, sizeof(text), "%u", i);
    s_solenoids[i] =
        createCommandButton(s_testScreen, MARGIN + i * PITCH, 132, PITCH - 16, 88, text, DisplayAction::toggleSolenoid, i);
  }
  createCommandButton(s_testScreen, MARGIN, 244, 216, 88, "All on", DisplayAction::allSolenoids, 1U);
  createCommandButton(s_testScreen, MARGIN + 236, 244, 216, 88, "All off", DisplayAction::allSolenoids, 0U);
  createCommandButton(s_testScreen, MARGIN + 472, 244, 216, 88, "Alternate", DisplayAction::alternate);

  static const char *const SIGNAL_NAMES[NUM_SIGNALS] = {"KH910 K", "KH910 L", "Encoder A", "Encoder B", "Belt phase"};
  for (int32_t i = 0; i < NUM_SIGNALS; i++) {
    s_signals[i] = createBox(s_testScreen, 792 + i * 218, 256, 208, 64, COLOR_BACKGROUND);
    lv_obj_set_style_radius(s_signals[i], 32, 0);
    lv_obj_set_style_border_width(s_signals[i], 2, 0);
    lv_obj_set_style_border_color(s_signals[i], lv_color_hex(COLOR_NEEDLE_IDLE), 0);
    lv_obj_center(createLabel(s_signals[i], FONT_SMALL, 0, 0, SIGNAL_NAMES[i]));
  }

  constexpr int32_t BAR_WIDTH = 888;
  for (int32_t i = 0; i < NUM_SENSORS; i++) {
    const int32_t x = MARGIN + i * (BAR_WIDTH + 48);
    s_sensorText[i] = createLabel(s_testScreen, FONT_SMALL, x, 356);
    s_sensorBar[i] = lv_bar_create(s_testScreen);
    lv_obj_remove_style_all(s_sensorBar[i]);
    lv_obj_set_pos(s_sensorBar[i], x, 404);
    lv_obj_set_size(s_sensorBar[i], BAR_WIDTH, 36);
    lv_bar_set_range(s_sensorBar[i], 0, 1023);
    lv_obj_set_style_bg_opa(s_sensorBar[i], LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_sensorBar[i], lv_color_hex(COLOR_SURFACE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_sensorBar[i], LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_sensorBar[i], lv_color_hex(COLOR_INFO), LV_PART_INDICATOR);
    // Beyond these limits, a carriage is detected
    for (int32_t limit : {FILTER_L_MIN[static_cast<uint8_t>(Machine_t::Kh930)],
                          FILTER_L_MAX[static_cast<uint8_t>(Machine_t::Kh930)]}) {
      createBox(s_testScreen, x + limit * BAR_WIDTH / 1023, 396, 4, 52, COLOR_ATTENTION);
    }
  }
}

static void updateTestScreen(const DisplayStatus &status) {
  const HardwareSample &hardware = status.hardware;
  for (uint8_t i = 0U; i < NUM_SOLENOIDS; i++) {
    const bool on = (hardware.solenoids & (1U << i)) != 0U;
    setBackground(s_solenoids[i], on ? COLOR_GOOD : COLOR_SURFACE);
    setTextColor(s_solenoids[i], on ? COLOR_BACKGROUND : COLOR_TEXT);
  }

  const bool signals[NUM_SIGNALS] = {hardware.knitSignal, hardware.laceSignal, hardware.encoderA, hardware.encoderB,
                                     hardware.beltPhase};
  for (int32_t i = 0; i < NUM_SIGNALS; i++) {
    setBackground(s_signals[i], signals[i] ? COLOR_INFO : COLOR_BACKGROUND);
    setTextColor(s_signals[i], signals[i] ? COLOR_BACKGROUND : COLOR_MUTED);
  }

  const uint16_t values[NUM_SENSORS] = {hardware.hallLeft, hardware.hallRight};
  static const char *const NAMES[NUM_SENSORS] = {"Left sensor", "Right sensor"};
  for (int32_t i = 0; i < NUM_SENSORS; i++) {
    const char *carriage = "no carriage";
    if (values[i] > FILTER_L_MAX[static_cast<uint8_t>(Machine_t::Kh930)]) {
      carriage = "K carriage";
    } else if (values[i] < FILTER_L_MIN[static_cast<uint8_t>(Machine_t::Kh930)]) {
      carriage = "L carriage";
    }
    char text[48];
    snprintf(text, sizeof(text), "%s: %u, %s", NAMES[i], values[i], carriage);
    setText(s_sensorText[i], text);
    if (lv_bar_get_value(s_sensorBar[i]) != values[i]) {
      lv_bar_set_value(s_sensorBar[i], values[i], LV_ANIM_OFF);
    }
  }
}

// Public functions

/*!
 * \brief Rotate rendered pixels from the landscape layout to the portrait panel.
 * \param area Area in the landscape layout.
 * \param pixels Rendered pixels, RGB565.
 * \param rotated Result, same size as `pixels`.
 * \return Area on the panel.
 */
lv_area_t uiRotate(lv_display_t *display, const lv_area_t *area, const uint8_t *pixels, uint8_t *rotated) {
  lv_area_t panelArea = *area;
  lv_display_rotate_area(display, &panelArea);
  const int32_t width = lv_area_get_width(area);
  const int32_t height = lv_area_get_height(area);
  lv_draw_rotate(pixels, rotated, width, height, lv_draw_buf_width_to_stride(width, LV_COLOR_FORMAT_RGB565),
                 lv_draw_buf_width_to_stride(height, LV_COLOR_FORMAT_RGB565), UI_ROTATION, LV_COLOR_FORMAT_RGB565);
  return panelArea;
}

static void showScreen() {
  lv_obj_t *screen = s_mainScreen;
  if (s_status.view == DisplayView::test) {
    screen = s_testScreen;
  } else if (isMachineIdle(s_status.view) && patternsScreen() != nullptr) {
    // They stay open in the background while the PC is using the machine
    screen = patternsScreen();
  }
  if (lv_screen_active() != screen) {
    lv_screen_load(screen);
  }
}

/*!
 * \brief Create all screens.
 * \param sendCommand Function that is called when a button is touched.
 * \param startKnitting Function that is called to knit a stored pattern.
 * \param store Patterns of the user.
 * \param card SD card with more patterns.
 */
void uiCreate(SendCommand sendCommand, StartKnitting startKnitting, PatternStore *store, CardReader *card) {
  s_sendCommand = sendCommand;
  patternsCreate(store, card, startKnitting, showScreen);
  createMainScreen();
  createTestScreen();
  updateMainScreen(s_status, true);
  lv_screen_load(s_mainScreen);
}

/*!
 * \brief Show a new status.
 */
void uiUpdate(const DisplayStatus &status) {
  const bool bedChanged =
      status.numNeedles != s_status.numNeedles || memcmp(status.needles, s_status.needles, sizeof(status.needles)) != 0;
  s_status = status;

  if (status.view == DisplayView::test) {
    updateTestScreen(status);
  } else {
    updateMainScreen(status, bedChanged);
  }
  showScreen();
}

#endif // ARDUINO_AYAB_ESP32P4
