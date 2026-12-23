/*!
 * \file board.h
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
 *    Original Work Copyright 2013-2015 Christian Obersteiner, Andreas Müller
 *    Modified Work Copyright 2020-3 Sturla Lange, Tom Price
 *    http://ayab-knitting.com
 */

#ifndef BOARD_H_
#define BOARD_H_

#include <Arduino.h>

// Determine board type
#if defined(__AVR_ATmega168__) || defined(__AVR_ATmega328P__)
// Arduino Uno

// Pin Assignments
constexpr uint8_t EOL_PIN_R = A0; // Analog
constexpr uint8_t EOL_PIN_L = A1; // Analog
constexpr uint8_t EOL_PIN_R_L = 7;
constexpr uint8_t EOL_PIN_R_DETECT = 8;

constexpr uint8_t ENC_PIN_A = 2;
constexpr uint8_t ENC_PIN_B = 3;

constexpr uint8_t ENC_PIN_C = 4;

constexpr uint8_t LED_PIN_A = 5; // green LED
constexpr uint8_t LED_PIN_B = 6; // yellow LED

constexpr uint8_t PIEZO_PIN = 9;

#ifdef DBG_NOMACHINE               // Turn on to use DBG_BTN_PIN as EOL Trigger
constexpr uint8_t DBG_BTN_PIN = 7; // DEBUG BUTTON
#endif

constexpr uint8_t I2Caddr_sol1_8 = 0x0U;  ///< I2C Address of solenoids 1 - 8
constexpr uint8_t I2Caddr_sol9_16 = 0x1U; ///< I2C Address of solenoids 9 - 16

/// Board-specific initialization, called first
inline void initBoard() {}

/// Board-specific part of the main loop
inline void updateBoard() {}

/// Switch an LED on (HIGH) or off (LOW)
inline void writeLed(uint8_t pin, uint8_t state) { digitalWrite(pin, state); }

/// Call a function on each edge of an encoder signal
__attribute__((always_inline)) inline void attachEncoderInterrupt(uint8_t pin, void (*handler)()) {
  attachInterrupt(digitalPinToInterrupt(pin), handler, CHANGE);
}

#elif defined(ARDUINO_AYAB_ESP32P4)
// AYAB-ESP32-P4 (Waveshare ESP32-P4-WIFI6-DB module)

// Pin Assignments
constexpr uint8_t EOL_PIN_R = 22;   // Analog, all machines except KH910/950
constexpr uint8_t EOL_PIN_L = 23;   // Analog
constexpr uint8_t EOL_PIN_R_K = 21; // KH910/950 knit signal, active low
constexpr uint8_t EOL_PIN_R_L = 20; // KH910/950 lace signal, active high

constexpr uint8_t ENC_PIN_A = 33;
constexpr uint8_t ENC_PIN_B = 32;

constexpr uint8_t ENC_PIN_C = 27;

constexpr uint8_t LED_PIN_A = 30; // green LED, active low
constexpr uint8_t LED_PIN_B = 29; // yellow LED, active low

constexpr uint8_t PIEZO_PIN = 26;

#ifdef DBG_NOMACHINE                // Turn on to use DBG_BTN_PIN as EOL Trigger
constexpr uint8_t DBG_BTN_PIN = 28; // user button
#endif

constexpr uint8_t EXPANDER_PIN_SDA = 3;
constexpr uint8_t EXPANDER_PIN_SCL = 2;
constexpr uint8_t I2Caddr_expander = 0x20U; ///< I2C Address of the MCP23017

/// Board-specific initialization, called first, see board_esp32p4.cpp
void initBoard();

/// Board-specific part of the main loop, see board_esp32p4.cpp
void updateBoard();

/// Switch an LED on (HIGH) or off (LOW)
inline void writeLed(uint8_t pin, uint8_t state) { digitalWrite(pin, state == LOW ? HIGH : LOW); }

/// Call a function on each edge of an encoder signal, see board_esp32p4.cpp
void attachEncoderInterrupt(uint8_t pin, void (*handler)());

#else
#error "untested board"
#endif

#endif // BOARD_H_
