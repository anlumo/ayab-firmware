/*!
 * \file panel.cpp
 * \brief Driver for the Waveshare 8.8-DSI-TOUCH-A display.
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

#include "panel.h"

#include <Wire.h>
#include <esp_lcd_mipi_dsi.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_ldo_regulator.h>

// The I2C bus is in the display cable. It is not the one of the solenoids.
constexpr uint8_t PANEL_PIN_SDA = 7U;
constexpr uint8_t PANEL_PIN_SCL = 8U;
constexpr uint32_t PANEL_I2C_FREQUENCY = 100000U;

// Power and backlight controller of the display
constexpr uint8_t CONTROL_ADDRESS = 0x45U;
constexpr uint8_t CONTROL_POWER = 0x95U;
constexpr uint8_t CONTROL_BRIGHTNESS = 0x96U;
constexpr uint8_t BRIGHTNESS = 200U;

// Touch controller GT9271
constexpr uint8_t TOUCH_ADDRESSES[] = {0x5DU, 0x14U};
constexpr uint16_t TOUCH_RESOLUTION = 0x8048U;
constexpr uint16_t TOUCH_STATUS = 0x814EU;
constexpr uint16_t TOUCH_POINT = 0x814FU;

// The supply of the MIPI DSI interface is an internal regulator of the ESP32-P4
constexpr int DSI_LDO_CHANNEL = 3;
constexpr int DSI_LDO_MILLIVOLTS = 2500;

static esp_lcd_panel_handle_t s_panel = nullptr;
static SemaphoreHandle_t s_drawn = nullptr;
static uint8_t s_touchAddress = 0U; // 0 = no touch controller found
static uint16_t s_touchWidth = PANEL_WIDTH;
static uint16_t s_touchHeight = PANEL_HEIGHT;
static TouchPoint s_touch = {0, 0, false};

static bool writeControl(uint8_t reg, uint8_t value) {
  Wire1.beginTransmission(CONTROL_ADDRESS);
  Wire1.write(reg);
  Wire1.write(value);
  return Wire1.endTransmission() == 0;
}

static bool readTouch(uint16_t reg, uint8_t *data, size_t size) {
  Wire1.beginTransmission(s_touchAddress);
  Wire1.write(highByte(reg));
  Wire1.write(lowByte(reg));
  if (Wire1.endTransmission() != 0 || Wire1.requestFrom(s_touchAddress, size) != size) {
    return false;
  }
  return Wire1.readBytes(data, size) == size;
}

static void initTouch() {
  for (uint8_t address : TOUCH_ADDRESSES) {
    s_touchAddress = address;
    uint8_t data[4];
    if (readTouch(TOUCH_RESOLUTION, data, sizeof(data))) {
      const uint16_t width = data[0] | (data[1] << 8);
      const uint16_t height = data[2] | (data[3] << 8);
      if (width != 0U && height != 0U) {
        s_touchWidth = width;
        s_touchHeight = height;
      }
      return;
    }
  }
  s_touchAddress = 0U;
}

static bool IRAM_ATTR onDrawn(esp_lcd_panel_handle_t, esp_lcd_dpi_panel_event_data_t *, void *) {
  BaseType_t higherPriorityTaskWoken = pdFALSE;
  xSemaphoreGiveFromISR(s_drawn, &higherPriorityTaskWoken);
  return higherPriorityTaskWoken == pdTRUE;
}

static bool initVideo() {
  esp_ldo_channel_config_t ldoConfig = {};
  ldoConfig.chan_id = DSI_LDO_CHANNEL;
  ldoConfig.voltage_mv = DSI_LDO_MILLIVOLTS;
  esp_ldo_channel_handle_t ldo = nullptr;
  if (esp_ldo_acquire_channel(&ldoConfig, &ldo) != ESP_OK) {
    return false;
  }

  esp_lcd_dsi_bus_config_t busConfig = {};
  busConfig.num_data_lanes = 2;
  busConfig.lane_bit_rate_mbps = 1300;
  esp_lcd_dsi_bus_handle_t bus = nullptr;
  if (esp_lcd_new_dsi_bus(&busConfig, &bus) != ESP_OK) {
    return false;
  }

  esp_lcd_dbi_io_config_t commandConfig = {};
  commandConfig.lcd_cmd_bits = 8;
  commandConfig.lcd_param_bits = 8;
  esp_lcd_panel_io_handle_t io = nullptr;
  if (esp_lcd_new_panel_io_dbi(bus, &commandConfig, &io) != ESP_OK) {
    return false;
  }

  esp_lcd_dpi_panel_config_t videoConfig = {};
  videoConfig.dpi_clk_src = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
  videoConfig.dpi_clock_freq_mhz = 75; // 60 Hz
  videoConfig.in_color_format = LCD_COLOR_FMT_RGB565;
  videoConfig.num_fbs = 1;
  videoConfig.video_timing.h_size = PANEL_WIDTH;
  videoConfig.video_timing.v_size = PANEL_HEIGHT;
  videoConfig.video_timing.hsync_pulse_width = 50;
  videoConfig.video_timing.hsync_back_porch = 50;
  videoConfig.video_timing.hsync_front_porch = 50;
  videoConfig.video_timing.vsync_pulse_width = 20;
  videoConfig.video_timing.vsync_back_porch = 20;
  videoConfig.video_timing.vsync_front_porch = 20;
  if (esp_lcd_new_panel_dpi(bus, &videoConfig, &s_panel) != ESP_OK ||
      esp_lcd_dpi_panel_enable_dma2d(s_panel) != ESP_OK) {
    return false;
  }

  s_drawn = xSemaphoreCreateBinary();
  esp_lcd_dpi_panel_event_callbacks_t callbacks = {};
  callbacks.on_color_trans_done = onDrawn;
  if (s_drawn == nullptr || esp_lcd_dpi_panel_register_event_callbacks(s_panel, &callbacks, nullptr) != ESP_OK) {
    return false;
  }

  // Do not send a software reset, the picture would stay black.
  if (esp_lcd_panel_init(s_panel) != ESP_OK) {
    return false;
  }
  struct Command {
    uint8_t command;
    uint32_t delayAfter; // ms
  };
  constexpr Command COMMANDS[] = {
      {0x36U, 0U},   // orientation and color order: normal, RGB
      {0x11U, 120U}, // leave sleep mode
      {0x29U, 20U},  // display on
  };
  for (const Command &command : COMMANDS) {
    const uint8_t parameter = 0x00U;
    if (esp_lcd_panel_io_tx_param(io, command.command, &parameter, 1) != ESP_OK) {
      return false;
    }
    delay(command.delayAfter);
  }
  return true;
}

/*!
 * \brief Switch on the display.
 * \return `false` if no display is connected, or if it does not work.
 *
 * Takes more than a second. The values and the order are from
 * https://github.com/waveshareteam/Waveshare-ESP32-components (esp_lcd_ota7290b) and
 * https://github.com/patfelst/waveshare-p4-88-dsi, which was tested with this display.
 */
bool panelInit() {
  Wire1.begin(PANEL_PIN_SDA, PANEL_PIN_SCL, PANEL_I2C_FREQUENCY);
  if (!writeControl(CONTROL_POWER, 0x11U)) {
    return false; // no display connected
  }
  bool ok = writeControl(CONTROL_POWER, 0x17U);
  ok = writeControl(CONTROL_BRIGHTNESS, 0U) && ok;
  delay(100);
  ok = writeControl(CONTROL_BRIGHTNESS, 0xFFU) && ok;
  delay(1000);
  if (!ok || !initVideo()) {
    return false;
  }
  writeControl(CONTROL_BRIGHTNESS, BRIGHTNESS);
  initTouch();
  return true;
}

/*!
 * \brief Copy pixels to the display, and wait until this is done.
 * \param pixels Pixels in the format RGB565, in memory that is suitable for DMA.
 */
void panelDraw(int32_t x, int32_t y, int32_t width, int32_t height, const void *pixels) {
  if (esp_lcd_panel_draw_bitmap(s_panel, x, y, x + width, y + height, pixels) == ESP_OK) {
    xSemaphoreTake(s_drawn, pdMS_TO_TICKS(100));
  }
}

/*!
 * \brief Read the touch controller.
 * \return Position on the panel. The last one if there is no news.
 */
TouchPoint panelReadTouch() {
  uint8_t status = 0U;
  if (s_touchAddress == 0U || !readTouch(TOUCH_STATUS, &status, sizeof(status)) || (status & 0x80U) == 0U) {
    return s_touch;
  }

  uint8_t data[5]; // number of the finger, x, y
  s_touch.pressed = false;
  if ((status & 0x0FU) != 0U && readTouch(TOUCH_POINT, data, sizeof(data))) {
    const int32_t x = data[1] | (data[2] << 8);
    const int32_t y = data[3] | (data[4] << 8);
    s_touch.x = constrain(x * PANEL_WIDTH / s_touchWidth, 0, PANEL_WIDTH - 1);
    s_touch.y = constrain(y * PANEL_HEIGHT / s_touchHeight, 0, PANEL_HEIGHT - 1);
    s_touch.pressed = true;
  }

  // Ready for the next one
  Wire1.beginTransmission(s_touchAddress);
  Wire1.write(highByte(TOUCH_STATUS));
  Wire1.write(lowByte(TOUCH_STATUS));
  Wire1.write(0U);
  Wire1.endTransmission();
  return s_touch;
}

#endif
