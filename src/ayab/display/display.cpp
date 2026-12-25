/*!
 * \file display.cpp
 * \brief Task of the display, and its connection to the main loop.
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

#if defined(ARDUINO_AYAB_ESP32P4) && !defined(AYAB_TESTS)

#include "display.h"

#include <LittleFS.h>
#include <SD_MMC.h>
#include <esp_heap_caps.h>

#include "machine.h"
#include "model.h"
#include "panel.h"
#include "ui.h"
#include "../patterns/card.h"
#include "../patterns/job.h"
#include "../patterns/store.h"

// The main loop and the encoder task run on core 1. The display has core 0 for
// itself, so that it never delays the selection of the needles. The two sides
// only exchange copies of data with queues.

constexpr BaseType_t DISPLAY_CORE = 0;
constexpr UBaseType_t DISPLAY_TASK_PRIORITY = 1U;
constexpr uint32_t DISPLAY_TASK_STACK_SIZE = 16384U;

constexpr uint32_t SAMPLE_PERIOD = 20U; // ms
constexpr UBaseType_t MAX_COMMANDS = 8U;

constexpr char PATTERN_DIRECTORY[] = "/littlefs";
constexpr char CARD_DIRECTORY[] = "/sdcard";

// LVGL renders this many lines at once
constexpr size_t BUFFER_LINES = 24U;
constexpr size_t BUFFER_SIZE = UI_WIDTH * BUFFER_LINES * sizeof(uint16_t);
constexpr size_t BUFFER_ALIGNMENT = 128U; // cache line of the external memory

static QueueHandle_t s_samples = nullptr;  // only the newest one
static QueueHandle_t s_commands = nullptr; // from the touch screen
static QueueHandle_t s_requests = nullptr; // pointers, the receiver deletes the object
static uint8_t *s_rotated = nullptr;

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels) {
  const lv_area_t panelArea = uiRotate(display, area, pixels, s_rotated);
  panelDraw(panelArea.x1, panelArea.y1, lv_area_get_width(&panelArea), lv_area_get_height(&panelArea), s_rotated);
  lv_display_flush_ready(display);
}

static void readTouch(lv_indev_t *, lv_indev_data_t *data) {
  const TouchPoint touch = panelReadTouch();
  data->point.x = touch.x;
  data->point.y = touch.y;
  data->state = touch.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static uint8_t *allocateBuffer() {
  return static_cast<uint8_t *>(
      heap_caps_aligned_alloc(BUFFER_ALIGNMENT, BUFFER_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
}

static void startKnitting(const KnitRequest &request) {
  // The main loop gets its own copy, because the pattern can be edited later
  auto *copy = new KnitRequest(request);
  if (xQueueSend(s_requests, &copy, 0) != pdTRUE) {
    delete copy;
  }
}

static PatternStore *openStore() {
  // Uses the partition that is called `spiffs` in the partition table. It is
  // formatted at the first start.
  LittleFS.begin(true, PATTERN_DIRECTORY, 10, "spiffs");
  static PatternStore store(PATTERN_DIRECTORY);
  store.load();
  return &store;
}

/// The pins and the power supply of the card are defined by the board
static bool mountCard() {
  // Never format it. The slowest speed is enough for small images, and does not
  // need the change to 1.8 V.
  return SD_MMC.begin(CARD_DIRECTORY, false, false, SDMMC_FREQ_DEFAULT, 1U);
}

static void unmountCard() { SD_MMC.end(); }

static bool initGraphics() {
  uint8_t *buffer = allocateBuffer();
  s_rotated = allocateBuffer();
  if (buffer == nullptr || s_rotated == nullptr) {
    return false;
  }
  lv_init();
  lv_tick_set_cb([]() { return static_cast<uint32_t>(millis()); });
  lv_display_t *display = lv_display_create(PANEL_WIDTH, PANEL_HEIGHT);
  lv_display_set_rotation(display, UI_ROTATION);
  lv_display_set_buffers(display, buffer, nullptr, BUFFER_SIZE, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush);
  lv_indev_t *touch = lv_indev_create();
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, readTouch);
  static CardReader card(CARD_DIRECTORY, mountCard, unmountCard);
  uiCreate([](const DisplayCommand &command) { xQueueSend(s_commands, &command, 0); }, startKnitting, openStore(),
           &card);
  return true;
}

static void runDisplay(void *) {
  // The firmware works without a display, too
  if (!panelInit() || !initGraphics()) {
    vTaskDelete(nullptr);
    return;
  }
  static DisplayModel model;
  for (;;) {
    MachineSample sample;
    if (xQueuePeek(s_samples, &sample, 0) == pdTRUE) {
      uiUpdate(model.update(sample, millis()));
    }
    lv_timer_handler();
    delay(10);
  }
}

/*!
 * \brief Start the task of the display.
 */
void displayStart() {
  s_samples = xQueueCreate(1, sizeof(MachineSample));
  s_commands = xQueueCreate(MAX_COMMANDS, sizeof(DisplayCommand));
  s_requests = xQueueCreate(1, sizeof(KnitRequest *));
  if (s_samples != nullptr && s_commands != nullptr && s_requests != nullptr) {
    xTaskCreatePinnedToCore(runDisplay, "display", DISPLAY_TASK_STACK_SIZE, nullptr, DISPLAY_TASK_PRIORITY, nullptr,
                            DISPLAY_CORE);
  }
}

/*!
 * \brief Send the firmware state to the display, and execute commands of the touch screen.
 */
void displayUpdate() {
  static uint32_t lastTime = 0U;
  if (s_samples == nullptr || s_commands == nullptr || s_requests == nullptr) {
    return;
  }
  DisplayCommand command;
  while (xQueueReceive(s_commands, &command, 0) == pdTRUE) {
    execute(command);
  }
  KnitRequest *request;
  if (xQueueReceive(s_requests, &request, 0) == pdTRUE) {
    startPatternJob(std::unique_ptr<const KnitRequest>(request));
  }
  const uint32_t now = millis();
  if (now - lastTime >= SAMPLE_PERIOD) {
    lastTime = now;
    const MachineSample sample = sampleMachine();
    xQueueOverwrite(s_samples, &sample);
  }
}

#endif
