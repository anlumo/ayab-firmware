/*!
 * \file board_esp32p4.cpp
 * \brief Hardware access that is specific to the AYAB-ESP32-P4 board.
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

#include "board.h"

#if defined(ARDUINO_AYAB_ESP32P4) && !defined(AYAB_TESTS)

#include <esp_log.h>

#include "display/display.h"
#include "patterns/job.h"

void initBoard() {
  // The log messages of the system use the same serial port as the AYAB API
  esp_log_level_set("*", ESP_LOG_NONE);
  displayStart();
}

void updateBoard() {
  updatePatternJob();
  displayUpdate();
}

// The encoder handlers read analog pins, which is not allowed in an interrupt
// on the ESP32. So the interrupt only wakes up a task that calls the handler.
// The task runs on the same core as the main loop, with a higher priority:
// it suspends the main loop just like an interrupt does on the Arduino Uno.

constexpr UBaseType_t ENCODER_TASK_PRIORITY = 20U;
constexpr uint32_t ENCODER_TASK_STACK_SIZE = 4096U;

static TaskHandle_t encoderTask = nullptr;
static void (*volatile encoderHandler)() = nullptr;

static void IRAM_ATTR onEncoderEdge() {
  BaseType_t higherPriorityTaskWoken = pdFALSE;
  vTaskNotifyGiveFromISR(encoderTask, &higherPriorityTaskWoken);
  portYIELD_FROM_ISR(higherPriorityTaskWoken);
}

static void runEncoderHandler(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    encoderHandler();
  }
}

void attachEncoderInterrupt(uint8_t pin, void (*handler)()) {
  encoderHandler = handler;
  if (encoderTask == nullptr &&
      xTaskCreatePinnedToCore(runEncoderHandler, "encoder", ENCODER_TASK_STACK_SIZE, nullptr,
                              ENCODER_TASK_PRIORITY, &encoderTask, xPortGetCoreID()) != pdPASS) {
    return;
  }
  attachInterrupt(digitalPinToInterrupt(pin), onEncoderEdge, CHANGE);
}

#endif
