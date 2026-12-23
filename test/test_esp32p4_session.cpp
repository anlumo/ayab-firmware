/*!`
 * \file test_esp32p4_session.cpp
 * \brief Tests of whole sessions with the PC on the AYAB-ESP32-P4 board, with the real classes.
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

#include <gtest/gtest.h>

#include <initializer_list>
#include <vector>

#include <beeper.h>
#include <com.h>
#include <encoders.h>
#include <fsm.h>
#include <knitter.h>
#include <solenoids.h>
#include <tester.h>
#include <Wire.h>

using namespace ::testing;

static Beeper beeper;
static Com com;
static Encoders encoders;
static Fsm fsm;
static Knitter knitter;
static Solenoids solenoids;
static Tester tester;

BeeperInterface *GlobalBeeper::m_instance = &beeper;
ComInterface *GlobalCom::m_instance = &com;
EncodersInterface *GlobalEncoders::m_instance = &encoders;
FsmInterface *GlobalFsm::m_instance = &fsm;
KnitterInterface *GlobalKnitter::m_instance = &knitter;
SolenoidsInterface *GlobalSolenoids::m_instance = &solenoids;
TesterInterface *GlobalTester::m_instance = &tester;

class Esp32P4SessionTest : public ::testing::Test {
protected:
  void SetUp() override {
    arduinoMock = arduinoMockInstance();
    wireMock = WireMockInstance();
    EXPECT_CALL(*arduinoMock, pinMode).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, digitalWrite).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, analogWrite).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, digitalRead).Times(AnyNumber());
    EXPECT_CALL(*arduinoMock, analogRead).WillRepeatedly(Return(1500));
    EXPECT_CALL(*arduinoMock, millis).Times(AnyNumber());
    EXPECT_CALL(*wireMock, beginTransmission(_)).Times(AnyNumber());
    EXPECT_CALL(*wireMock, write(An<uint8_t>())).Times(AnyNumber());
    EXPECT_CALL(*wireMock, endTransmission()).Times(AnyNumber());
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

  // A message from the PC, followed by one run of the main loop
  void receive(AYAB_API_t id, std::vector<uint8_t> data) {
    data.insert(data.begin(), static_cast<uint8_t>(id));
    data.push_back(crc8(data));
    com.onPacketReceived(data.data(), data.size());
    GlobalFsm::dispatch();
  }

  void reqInit(Machine_t machine) {
    receive(AYAB_API::reqInit, {static_cast<uint8_t>(machine)});
  }

  ArduinoMock *arduinoMock;
  WireMock *wireMock;
};

// Opening the serial port resets the Arduino Uno, but not this board: the PC
// starts the next job while the firmware is still in the state of the last one.
class Esp32P4NextSessionTest : public Esp32P4SessionTest, public WithParamInterface<OpState_t> {};

TEST_P(Esp32P4NextSessionTest, test_reqInit_is_accepted_in_any_state) {
  reqInit(Machine_t::Kh930);
  GlobalFsm::setState(GetParam());
  GlobalFsm::dispatch();
  ASSERT_EQ(GlobalFsm::getState(), GetParam());

  reqInit(Machine_t::Kh910);
  EXPECT_EQ(GlobalFsm::getState(), OpState::init);
  EXPECT_EQ(GlobalKnitter::getMachineType(), Machine_t::Kh910);
  EXPECT_EQ(encoders.getMachineType(), Machine_t::Kh910);
}

INSTANTIATE_TEST_SUITE_P(AllStates, Esp32P4NextSessionTest,
                         Values(OpState::wait_for_machine, OpState::init, OpState::ready,
                                OpState::knit, OpState::test));

TEST_F(Esp32P4SessionTest, test_reqInit_with_wrong_checksum_does_not_stop_the_job) {
  reqInit(Machine_t::Kh930);
  GlobalFsm::setState(OpState::knit);
  GlobalFsm::dispatch();
  std::vector<uint8_t> message = {static_cast<uint8_t>(AYAB_API::reqInit), static_cast<uint8_t>(Machine_t::Kh910)};
  message.push_back(crc8(message) ^ 1U);
  com.onPacketReceived(message.data(), message.size());
  GlobalFsm::dispatch();
  EXPECT_EQ(GlobalFsm::getState(), OpState::knit);
  EXPECT_EQ(GlobalKnitter::getMachineType(), Machine_t::Kh930);
}
