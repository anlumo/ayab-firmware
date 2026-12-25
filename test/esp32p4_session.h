/*!`
 * \file esp32p4_session.h
 * \brief A simulated knitting machine and PC for tests on the AYAB-ESP32-P4 board, with the real classes.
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

#ifndef ESP32P4_SESSION_H_
#define ESP32P4_SESSION_H_

#include <gtest/gtest.h>

#include <functional>
#include <vector>

#include <beeper.h>
#include <com.h>
#include <display/machine.h>
#include <display/model.h>
#include <encoders.h>
#include <fsm.h>
#include <knitter.h>
#include <patterns/job.h>
#include <solenoids.h>
#include <tester.h>
#include <Wire.h>

using namespace ::testing;

class Esp32P4SessionTest : public ::testing::Test {
protected:
  void SetUp() override {
    arduinoMock = arduinoMockInstance();
    wireMock = WireMockInstance();
    EXPECT_CALL(*arduinoMock, pinMode).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, digitalWrite).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, analogWrite).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, digitalRead).WillRepeatedly([this](uint8_t pin) { return pins[pin]; });
    EXPECT_CALL(*arduinoMock, analogRead).WillRepeatedly([this](uint8_t pin) {
      return pin == EOL_PIN_L ? hallLeft : hallRight;
    });
    EXPECT_CALL(*arduinoMock, millis).WillRepeatedly([this] { return now; });
    EXPECT_CALL(*wireMock, beginTransmission(_)).Times(AnyNumber());
    EXPECT_CALL(*wireMock, write(An<uint8_t>())).Times(AnyNumber());
    EXPECT_CALL(*wireMock, endTransmission()).Times(AnyNumber());
    pins[EOL_PIN_R_K] = HIGH;
    stopPatternJob();
    GlobalFsm::init();
    GlobalKnitter::init();
  }

  void TearDown() override {
    releaseWireMock();
    releaseArduinoMock();
  }

  static uint8_t crc8(const std::vector<uint8_t> &data) {
    uint8_t crc = 0;
    for (uint8_t byte : data) {
      crc ^= byte;
      for (int i = 0; i < 8; i++) {
        crc = (crc & 1) ? (crc >> 1) ^ 0x8C : crc >> 1;
      }
    }
    return crc;
  }

  // One run of the main loop
  static void loop() {
    GlobalFsm::dispatch();
    updatePatternJob();
  }

  // A message from the PC, followed by one run of the main loop
  void receive(AYAB_API_t id, std::vector<uint8_t> data) {
    data.insert(data.begin(), static_cast<uint8_t>(id));
    data.push_back(crc8(data));
    GlobalCom::onPacketReceived(data.data(), data.size());
    loop();
    status(); // the display takes samples all the time
  }

  void reqInit(Machine_t machine) {
    receive(AYAB_API::reqInit, {static_cast<uint8_t>(machine)});
  }

  // Move the carriage by one needle: one period of the encoder signals
  void step(Direction_t direction) {
    carriageNeedle += direction == Direction_t::Right ? 1 : -1;
    // The knit carriage has a north pole, the sensors are at the first and the last needle
    hallLeft = carriageNeedle == 0 ? 2500 : 1500;
    hallRight = carriageNeedle == lastNeedle ? 2500 : 1500;
    pins[EOL_PIN_R_K] = carriageNeedle == lastNeedle ? LOW : HIGH; // KH910
    pins[ENC_PIN_A] = HIGH;
    pins[ENC_PIN_B] = direction == Direction_t::Right ? HIGH : LOW;
    GlobalKnitter::m_instance->isr();
    loop();
    pins[ENC_PIN_A] = LOW;
    pins[ENC_PIN_B] = !pins[ENC_PIN_B];
    GlobalKnitter::m_instance->isr();
    loop();
    if (afterStep) {
      afterStep();
    }
    trace.push_back(GlobalSolenoids::getSolenoids());
  }

  void moveTo(int needle) {
    while (carriageNeedle != needle) {
      step(needle > carriageNeedle ? Direction_t::Right : Direction_t::Left);
    }
  }

  // Up to the state `ready`, with the carriage at the left side
  void prepareJob() {
    reqInit(Machine_t::Kh930);
    carriageNeedle = -20;
    moveTo(10);
    ASSERT_EQ(GlobalFsm::getState(), OpState::ready);
    moveTo(-25);
  }

  void startJob(uint8_t startNeedle, uint8_t stopNeedle) {
    prepareJob();
    receive(AYAB_API::reqStart, {startNeedle, stopNeedle, 0U});
    GlobalFsm::dispatch();
    ASSERT_EQ(GlobalFsm::getState(), OpState::knit);
  }

  void sendLine(uint8_t lineNumber, uint8_t color = 0U, bool last = false, uint8_t pattern = 0x0FU) {
    std::vector<uint8_t> data = {lineNumber, color, static_cast<uint8_t>(last)};
    data.insert(data.end(), LINE_BUFFER_LEN[static_cast<uint8_t>(GlobalKnitter::getMachineType())], pattern);
    receive(AYAB_API::cnfLine, data);
  }

  const DisplayStatus &status() { return model.update(sampleMachine(), now); }

  ArduinoMock *arduinoMock;
  WireMock *wireMock;

  unsigned long now = 0;
  int pins[64] = {0};
  int hallLeft = 1500; // mV
  int hallRight = 1500; // mV
  int carriageNeedle = 0;
  int lastNeedle = 199; // position of the right sensor
  DisplayModel model;

  std::function<void()> afterStep; // what the PC does
  std::vector<uint16_t> trace;     // solenoids after each step
};

#endif // ESP32P4_SESSION_H_
