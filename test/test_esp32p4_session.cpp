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

#include "esp32p4_session.h"

#include <initializer_list>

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

// The carriage moves far out of the needle bed, for example into a color changer
struct Overshoot {
  Machine_t machine;
  uint8_t startNeedle;
  uint8_t stopNeedle;
  int left; // needles beyond the end of the needle bed
  int right;
};

class Esp32P4OvershootTest : public Esp32P4SessionTest, public WithParamInterface<Overshoot> {
protected:
  static constexpr int PASSES = 9;

  /// \return Solenoids at every needle of the needle bed
  std::vector<uint16_t> knit(int left, int right) {
    const Overshoot &job = GetParam();
    lastNeedle = NUM_NEEDLES[static_cast<uint8_t>(job.machine)] - 1;
    reqInit(job.machine);
    carriageNeedle = -20;
    moveTo(3);
    moveTo(-20);
    receive(AYAB_API::reqStart, {job.startNeedle, job.stopNeedle, 0U});
    loop();
    uint8_t lines = 0U;
    std::vector<uint16_t> solenoids;
    afterStep = [&] {
      if (GlobalKnitter::getJob().lineRequested) {
        sendLine(GlobalKnitter::getJob().lineNumber, 0U, false, static_cast<uint8_t>(37U * lines + 11U));
        lines++;
      }
      if (carriageNeedle >= 0 && carriageNeedle <= lastNeedle) {
        solenoids.push_back(GlobalSolenoids::getSolenoids());
      }
    };
    for (int pass = 1; pass <= PASSES; pass++) {
      moveTo(pass % 2 == 1 ? lastNeedle + right : -left);
      EXPECT_EQ(lines, pass + 1) << "pass " << pass; // the next line has been requested
      EXPECT_EQ(status().carriageNeedle, carriageNeedle);
    }
    afterStep = nullptr;
    return solenoids;
  }
};

constexpr int Esp32P4OvershootTest::PASSES;

TEST_P(Esp32P4OvershootTest, test_no_line_is_skipped) {
  const std::vector<uint16_t> expected = knit(28, 28); // just far enough to finish the line
  EXPECT_EQ(knit(GetParam().left, GetParam().right), expected);
}

INSTANTIATE_TEST_SUITE_P(Distances, Esp32P4OvershootTest,
                         Values(Overshoot{Machine_t::Kh910, 0U, 199U, 35, 35}, Overshoot{Machine_t::Kh910, 0U, 199U, 50, 28},
                                Overshoot{Machine_t::Kh910, 0U, 199U, 120, 28}, Overshoot{Machine_t::Kh910, 0U, 199U, 28, 120},
                                Overshoot{Machine_t::Kh910, 50U, 149U, 120, 120}, Overshoot{Machine_t::Kh930, 0U, 199U, 120, 120},
                                Overshoot{Machine_t::Kh270, 0U, 111U, 120, 120}));

// Display

using Esp32P4DisplayTest = Esp32P4SessionTest;

/// Records the messages to the PC
class Esp32P4DamagedLineTest : public Esp32P4SessionTest {
protected:
  void SetUp() override {
    Esp32P4SessionTest::SetUp();
    serialMock = serialMockInstance();
    EXPECT_CALL(*serialMock, begin(_)).Times(AnyNumber());
    EXPECT_CALL(*serialMock, write(An<uint8_t>())).Times(AnyNumber());
    EXPECT_CALL(*serialMock, write(An<const uint8_t *>(), _)).WillRepeatedly([this](const uint8_t *data, size_t size) {
      if (size >= 4U && data[1] == static_cast<uint8_t>(AYAB_API::reqLine)) { // after the start of the frame
        requests.push_back(data[2]);
      }
      return size;
    });
    // The other tests work without a serial port
    globalCom = GlobalCom::m_instance;
    GlobalCom::m_instance = &recordedCom;
    GlobalCom::init();
    startJob(0U, 199U);
    sendLine(0U, 0U, false, 0x0FU);
    moveTo(230);
    ASSERT_EQ(requests, std::vector<uint8_t>({0U, 1U}));
    requests.clear();
    before = needles();
  }

  void TearDown() override {
    GlobalCom::m_instance = globalCom;
    releaseSerialMock();
    Esp32P4SessionTest::TearDown();
  }

  static std::vector<uint8_t> needles() {
    const uint8_t *line = GlobalKnitter::getJob().line;
    return {line, line + 25};
  }

  static std::vector<uint8_t> message(uint8_t lineNumber, uint8_t pattern) {
    std::vector<uint8_t> data = {static_cast<uint8_t>(AYAB_API::cnfLine), lineNumber, 0U, 0U};
    data.insert(data.end(), 25U, pattern);
    data.push_back(crc8(data));
    return data;
  }

  static void send(const std::vector<uint8_t> &data) {
    GlobalCom::onPacketReceived(data.data(), data.size());
    loop();
  }

  Com recordedCom;
  ComInterface *globalCom = nullptr;
  SerialMock *serialMock = nullptr;
  std::vector<uint8_t> requests;
  std::vector<uint8_t> before;
};

TEST_F(Esp32P4DamagedLineTest, test_damaged_needles_are_not_used) {
  std::vector<uint8_t> damaged = message(1U, 0xF0U);
  damaged[10] ^= 0x04U;
  send(damaged);
  EXPECT_EQ(needles(), before);
  EXPECT_TRUE(GlobalKnitter::getJob().lineRequested);
}

TEST_F(Esp32P4DamagedLineTest, test_a_damaged_line_is_requested_again) {
  std::vector<uint8_t> damaged = message(1U, 0xF0U);
  damaged[10] ^= 0x04U;
  send(damaged);
  EXPECT_EQ(requests, std::vector<uint8_t>({1U}));
  // The number can be the damaged part, too
  damaged = message(1U, 0xF0U);
  damaged[1] ^= 0x80U;
  send(damaged);
  EXPECT_EQ(requests, std::vector<uint8_t>({1U, 1U}));
  // The PC sends it once more, and the job continues
  send(message(1U, 0xF0U));
  EXPECT_EQ(needles(), std::vector<uint8_t>(25U, 0x0FU));
  EXPECT_FALSE(GlobalKnitter::getJob().lineRequested);
  EXPECT_EQ(requests.size(), 2U);
}

TEST_F(Esp32P4DamagedLineTest, test_a_line_with_missing_bytes_is_requested_again) {
  std::vector<uint8_t> damaged = message(1U, 0xF0U);
  damaged.erase(damaged.begin() + 10);
  send(damaged);
  EXPECT_EQ(needles(), before);
  EXPECT_EQ(requests, std::vector<uint8_t>({1U}));
}

TEST_F(Esp32P4DamagedLineTest, test_needles_of_another_line_are_not_used) {
  send(message(7U, 0xF0U));
  EXPECT_EQ(needles(), before);
  EXPECT_EQ(requests, std::vector<uint8_t>({1U}));
}

TEST_F(Esp32P4DamagedLineTest, test_a_line_without_a_request_changes_nothing) {
  send(message(1U, 0xF0U));
  const std::vector<uint8_t> accepted = needles();
  requests.clear();
  send(message(1U, 0x33U));
  EXPECT_EQ(needles(), accepted);
  std::vector<uint8_t> damaged = message(2U, 0x33U);
  damaged[29] ^= 0x01U;
  send(damaged);
  EXPECT_EQ(needles(), accepted);
  EXPECT_TRUE(requests.empty());
}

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
  moveTo(20);
  sendLine(2U, 0U);
  EXPECT_TRUE(status().severalColors);
  startJob(80U, 119U);
  EXPECT_FALSE(status().severalColors);
  EXPECT_FALSE(status().yarnChange);
  EXPECT_EQ(status().color, 0U);
}

// Each pass knits the needles that have been selected in the one before
TEST_F(Esp32P4DisplayTest, test_yarn_of_the_current_pass) {
  const uint8_t colors[] = {0U, 1U, 1U, 0U, 0U, 1U, 1U}; // two colors with the ribber
  startJob(80U, 119U);
  sendLine(0U, colors[0]);
  EXPECT_EQ(status().color, 0U);
  EXPECT_FALSE(status().yarnChange);
  for (uint8_t line = 1U; line < sizeof(colors); line++) {
    const bool left = line % 2U == 0U;
    moveTo(left ? 20 : 180);
    for (int i = 0; i < 2; i++) { // before and after the answer of the PC
      EXPECT_EQ(status().color, colors[line - 1U]) << int(line);
      EXPECT_EQ(status().yarnChange, left) << int(line); // where the color changer is
      sendLine(line, colors[line]);
    }
    moveTo(left ? 70 : 130);
    EXPECT_EQ(status().yarnChange, left) << int(line);
    moveTo(left ? 90 : 110);
    EXPECT_FALSE(status().yarnChange) << int(line);
    EXPECT_EQ(status().color, colors[line - 1U]) << int(line);
  }
  moveTo(180);
  sendLine(7U, 0U, true, 0x00U); // the empty line at the end
  EXPECT_EQ(status().view, DisplayView::lastPass);
  EXPECT_EQ(status().color, 1U);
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
