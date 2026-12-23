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
#include <display/machine.h>
#include <display/model.h>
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
    EXPECT_CALL(*arduinoMock, digitalRead).WillRepeatedly([this](uint8_t pin) { return pins[pin]; });
    EXPECT_CALL(*arduinoMock, analogRead).WillRepeatedly([this](uint8_t pin) {
      return pin == EOL_PIN_L ? hallLeft : hallRight;
    });
    EXPECT_CALL(*arduinoMock, millis).WillRepeatedly([this] { return now; });
    EXPECT_CALL(*wireMock, beginTransmission(_)).Times(AnyNumber());
    EXPECT_CALL(*wireMock, write(An<uint8_t>())).Times(AnyNumber());
    EXPECT_CALL(*wireMock, endTransmission()).Times(AnyNumber());
    pins[EOL_PIN_R_K] = HIGH;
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
    hallRight = carriageNeedle == 199 ? 2500 : 1500;
    pins[ENC_PIN_A] = HIGH;
    pins[ENC_PIN_B] = direction == Direction_t::Right ? HIGH : LOW;
    GlobalKnitter::m_instance->isr();
    GlobalFsm::dispatch();
    pins[ENC_PIN_A] = LOW;
    pins[ENC_PIN_B] = !pins[ENC_PIN_B];
    GlobalKnitter::m_instance->isr();
    GlobalFsm::dispatch();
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
    data.insert(data.end(), 25, pattern);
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
  DisplayModel model;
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

// Display

using Esp32P4DisplayTest = Esp32P4SessionTest;

TEST_F(Esp32P4DisplayTest, test_views_before_the_job) {
  EXPECT_EQ(status().view, DisplayView::idle);
  EXPECT_EQ(status().numNeedles, 0U);
  reqInit(Machine_t::Kh930);
  EXPECT_EQ(status().view, DisplayView::findCarriage);
  EXPECT_EQ(status().numNeedles, 200U);
  prepareJob();
  EXPECT_EQ(status().view, DisplayView::ready);
  EXPECT_EQ(status().carriage, Carriage_t::Knit);
}

TEST_F(Esp32P4DisplayTest, test_carriage_needle) {
  prepareJob();
  moveTo(100);
  EXPECT_EQ(status().carriageNeedle, 100);
  EXPECT_EQ(status().direction, Direction_t::Right);
  moveTo(-10);
  EXPECT_EQ(status().carriageNeedle, -10);
  EXPECT_EQ(status().direction, Direction_t::Left);
}

TEST_F(Esp32P4DisplayTest, test_needles_of_the_line) {
  startJob(80U, 119U);
  EXPECT_EQ(status().row, 1U);
  EXPECT_EQ(status().needles[79], NeedleState::unused);
  EXPECT_EQ(status().needles[80], NeedleState::idle);
  sendLine(0U, 0U, false, 0x0FU); // needles 0..3 of each group of 8
  EXPECT_EQ(status().view, DisplayView::knitting);
  EXPECT_EQ(status().needles[79], NeedleState::unused);
  EXPECT_EQ(status().needles[80], NeedleState::selected);
  EXPECT_EQ(status().needles[83], NeedleState::selected);
  EXPECT_EQ(status().needles[84], NeedleState::idle);
  EXPECT_EQ(status().needles[119], NeedleState::idle);
  EXPECT_EQ(status().needles[120], NeedleState::unused);
}

TEST_F(Esp32P4DisplayTest, test_whole_job) {
  constexpr int ROWS = 300; // the line number has only 8 bits
  startJob(80U, 119U);
  for (int row = 1; row <= ROWS; row++) {
    ASSERT_EQ(status().row, static_cast<uint32_t>(row));
    sendLine(static_cast<uint8_t>(row - 1));
    ASSERT_EQ(status().row, static_cast<uint32_t>(row));
    ASSERT_EQ(status().view, DisplayView::knitting);
    moveTo(row % 2 ? 180 : 20);
  }
  // The PC sends an empty line after the pattern
  sendLine(static_cast<uint8_t>(ROWS), 0U, true, 0x00U);
  EXPECT_EQ(status().view, DisplayView::lastPass);
  EXPECT_EQ(status().row, static_cast<uint32_t>(ROWS));
  moveTo(180);
  EXPECT_EQ(status().view, DisplayView::finished);
  EXPECT_EQ(status().row, static_cast<uint32_t>(ROWS));

  reqInit(Machine_t::Kh930);
  EXPECT_EQ(status().view, DisplayView::findCarriage);
  EXPECT_EQ(status().row, 0U);
}

TEST_F(Esp32P4DisplayTest, test_second_job_starts_with_row_1) {
  startJob(80U, 119U);
  sendLine(0U);
  moveTo(180);
  sendLine(1U);
  EXPECT_EQ(status().row, 2U);
  startJob(80U, 119U);
  EXPECT_EQ(status().row, 1U);
}

TEST_F(Esp32P4DisplayTest, test_warning_if_the_pc_does_not_answer) {
  startJob(80U, 119U);
  sendLine(0U);
  moveTo(180);
  EXPECT_EQ(status().view, DisplayView::knitting);
  now += LINE_TIMEOUT - 1U;
  EXPECT_EQ(status().view, DisplayView::knitting);
  now += 1U;
  EXPECT_EQ(status().view, DisplayView::waitingForLine);
  sendLine(1U);
  EXPECT_EQ(status().view, DisplayView::knitting);
}

TEST_F(Esp32P4DisplayTest, test_color_is_shown_only_with_several_colors) {
  startJob(80U, 119U);
  sendLine(0U, 0U);
  EXPECT_FALSE(status().severalColors);
  moveTo(180);
  sendLine(1U, 1U);
  EXPECT_TRUE(status().severalColors);
  EXPECT_EQ(status().color, 1U);
  moveTo(20);
  sendLine(2U, 0U);
  EXPECT_TRUE(status().severalColors);
  EXPECT_EQ(status().color, 0U);
  startJob(80U, 119U);
  EXPECT_FALSE(status().severalColors);
}

TEST_F(Esp32P4DisplayTest, test_refused_request) {
  prepareJob();
  EXPECT_EQ(status().error, ErrorCode::success);
  receive(AYAB_API::reqStart, {100U, 250U, 0U});
  EXPECT_EQ(status().error, ErrorCode::needle_value_invalid);
  receive(AYAB_API::reqStart, {80U, 119U, 0U});
  EXPECT_EQ(status().error, ErrorCode::success);
}

TEST_F(Esp32P4DisplayTest, test_hardware_test) {
  execute({DisplayAction::startTest, 0U});
  GlobalFsm::dispatch();
  EXPECT_EQ(status().view, DisplayView::test);

  execute({DisplayAction::toggleSolenoid, 3U});
  EXPECT_EQ(status().hardware.solenoids, 0x0008U);
  execute({DisplayAction::toggleSolenoid, 15U});
  EXPECT_EQ(status().hardware.solenoids, 0x8008U);
  execute({DisplayAction::toggleSolenoid, 3U});
  EXPECT_EQ(status().hardware.solenoids, 0x8000U);
  execute({DisplayAction::allSolenoids, 1U});
  EXPECT_EQ(status().hardware.solenoids, 0xFFFFU);

  hallLeft = 3000;
  hallRight = 0;
  pins[EOL_PIN_R_L] = HIGH;
  pins[ENC_PIN_C] = HIGH;
  EXPECT_EQ(status().hardware.hallLeft, 1023U);
  EXPECT_EQ(status().hardware.hallRight, 0U);
  EXPECT_TRUE(status().hardware.knitSignal);
  EXPECT_TRUE(status().hardware.laceSignal);
  EXPECT_TRUE(status().hardware.beltPhase);

  execute({DisplayAction::quitTest, 0U});
  GlobalFsm::dispatch();
  EXPECT_EQ(status().view, DisplayView::idle);
  EXPECT_EQ(GlobalSolenoids::getSolenoids(), 0x0000U); // without current
}

TEST_F(Esp32P4DisplayTest, test_alternate_runs_until_the_next_solenoid_command) {
  execute({DisplayAction::startTest, 0U});
  GlobalFsm::dispatch();
  execute({DisplayAction::alternate, 0U});
  now += TEST_LOOP_DELAY;
  GlobalFsm::dispatch();
  EXPECT_EQ(status().hardware.solenoids, 0xAAAAU);
  now += TEST_LOOP_DELAY;
  GlobalFsm::dispatch();
  EXPECT_EQ(status().hardware.solenoids, 0x5555U);
  execute({DisplayAction::allSolenoids, 0U});
  now += TEST_LOOP_DELAY;
  GlobalFsm::dispatch();
  EXPECT_EQ(status().hardware.solenoids, 0x0000U);
}

TEST_F(Esp32P4DisplayTest, test_touch_cannot_disturb_a_job) {
  startJob(80U, 119U);
  sendLine(0U);
  const uint16_t solenoids = GlobalSolenoids::getSolenoids();
  for (DisplayAction action : {DisplayAction::startTest, DisplayAction::quitTest, DisplayAction::toggleSolenoid,
                               DisplayAction::allSolenoids, DisplayAction::alternate, DisplayAction::beep}) {
    execute({action, 0U});
    GlobalFsm::dispatch();
    EXPECT_EQ(GlobalFsm::getState(), OpState::knit);
    EXPECT_EQ(GlobalSolenoids::getSolenoids(), solenoids);
  }
}

TEST_F(Esp32P4DisplayTest, test_hardware_test_is_possible_after_a_job) {
  startJob(80U, 119U);
  sendLine(0U, 0U, true);
  moveTo(180);
  ASSERT_EQ(status().view, DisplayView::finished);
  execute({DisplayAction::startTest, 0U});
  GlobalFsm::dispatch();
  EXPECT_EQ(status().view, DisplayView::test);
  execute({DisplayAction::quitTest, 0U});
  GlobalFsm::dispatch();
  EXPECT_EQ(status().view, DisplayView::idle);
}
