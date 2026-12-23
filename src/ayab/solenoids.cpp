/*!
 * \file solenoids.cpp
 * \brief Class containing methods that control the needles
 *    via solenoids connected to IO expanders on the device.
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
 *    Original Work Copyright 2013 Christian Obersteiner, Andreas Müller
 *    Modified Work Copyright 2020-3 Sturla Lange, Tom Price
 *    http://ayab-knitting.com
 */

#include "solenoids.h"

#ifdef ARDUINO_AYAB_ESP32P4
// MCP23017 registers of port A, each followed by the one of port B
constexpr uint8_t MCP23017_IODIRA = 0x00U;
constexpr uint8_t MCP23017_OLATA = 0x14U;

constexpr uint32_t EXPANDER_I2C_FREQUENCY = 400000U;

static void writeExpander(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(I2Caddr_expander);
  Wire.write(reg);
  Wire.write(lowByte(value));
  Wire.write(highByte(value));
  Wire.endTransmission();
}

uint16_t solenoidsToExpander(uint16_t state) {
  // Solenoids 8..15 are connected to GPA0..GPA7, 0..7 to GPB7..GPB0.
  uint8_t portB = 0U;
  for (uint8_t i = 0; i < 8; i++) {
    if (bitRead(state, i)) {
      bitSet(portB, 7 - i);
    }
  }
  return static_cast<uint16_t>(portB << 8) | highByte(state);
}
#endif

/*!
 * \brief Initialize I2C connection for solenoids.
 */
void Solenoids::init() {
#ifdef ARDUINO_AYAB_ESP32P4
#ifndef AYAB_TESTS
  Wire.begin(EXPANDER_PIN_SDA, EXPANDER_PIN_SCL, EXPANDER_I2C_FREQUENCY);
#endif
  // The expander keeps its state when only the processor is reset, so
  // switch off all solenoids before enabling the outputs.
  writeExpander(MCP23017_OLATA, 0x0000U);
  writeExpander(MCP23017_IODIRA, 0x0000U);
#else
  mcp_0.begin(I2Caddr_sol1_8);
  mcp_1.begin(I2Caddr_sol9_16);

  for (uint8_t i = 0; i < SOLENOID_BUFFER_SIZE / 2; i++) {
    mcp_0.pinMode(i, OUTPUT);
    mcp_1.pinMode(i, OUTPUT);
  }
#endif
  solenoidState = 0x0000U;
}

/*!
 * \brief Set the state of a solenoid.
 *
 * \param solenoid The solenoid number to set (0 to 15).
 * \param state The state to set the solenoid to.
 */
void Solenoids::setSolenoid(uint8_t solenoid, bool state) {
  if (solenoid > (SOLENOID_BUFFER_SIZE - 1)) {
    // Solenoid buffer is 16 bits (zero-indexed).
    return;
  }

  uint16_t oldState = solenoidState;
  if (state) {
    bitSet(solenoidState, solenoid);
  } else {
    bitClear(solenoidState, solenoid);
  }
  if (oldState != solenoidState) {
#if !defined(AYAB_TESTS) || defined(ARDUINO_AYAB_ESP32P4)
    write(solenoidState);
#endif
  }
}

/*!
 * \brief Set the state of all the solenoids.
 *
 * \param state Two bytes describing the state of the solenoids,
 * one bit per solenoid.
 */
void Solenoids::setSolenoids(uint16_t state) {
  if (state != solenoidState) {
    solenoidState = state;
#if !defined(AYAB_TESTS) || defined(ARDUINO_AYAB_ESP32P4)
    write(state);
#endif
  }
}

/*
 * Private Methods
 */

/*!
 * Write to the I2C port expanders.
 *
 * Low level function, mapping to actual wiring
 * is done here.
 *
 * \param newState Two bytes describing the state of the solenoids,
 * one bit per solenoid.
 */
// GCOVR_EXCL_START
void Solenoids::write(uint16_t newState) {
  (void)newState;
#ifdef ARDUINO_AYAB_ESP32P4
  writeExpander(MCP23017_OLATA, solenoidsToExpander(newState));
#else
  mcp_0.writeGPIO(lowByte(newState));
  mcp_1.writeGPIO(highByte(newState));
#endif
}
// GCOVR_EXCL_STOP
