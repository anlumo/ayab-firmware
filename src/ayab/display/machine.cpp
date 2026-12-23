/*!
 * \file machine.cpp
 * \brief What the display reads from the firmware, and the commands it sends.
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

#include "machine.h"

#include "../knitter.h"
#include "../solenoids.h"
#include "../tester.h"

/*!
 * \brief Take a snapshot of the firmware state.
 *
 * The sensors are read only during the hardware test, so that the display
 * never slows down the encoder handler while knitting.
 */
MachineSample sampleMachine() {
  MachineSample sample = {};
  sample.state = GlobalFsm::getState();
  sample.machine = GlobalKnitter::getMachineType();
  sample.carriage = GlobalEncoders::getCarriage();
  sample.direction = GlobalEncoders::getDirection();
  sample.position = GlobalEncoders::getPosition();
  sample.error = GlobalCom::getError();

  const KnittingJob job = GlobalKnitter::getJob();
  sample.startNeedle = job.startNeedle;
  sample.stopNeedle = job.stopNeedle;
  sample.lineNumber = job.lineNumber;
  sample.lineRequested = job.lineRequested;
  sample.lastLine = job.lastLine;
  sample.color = GlobalCom::getLineColor();
  if (job.line != nullptr) {
    memcpy(sample.line, job.line, sizeof(sample.line));
  } else {
    memset(sample.line, 0xFF, sizeof(sample.line)); // no needle selected
  }

  if (sample.state == OpState::test) {
    HardwareSample &hardware = sample.hardware;
    hardware.solenoids = GlobalSolenoids::getSolenoids();
    hardware.hallLeft = readHallSensor(EOL_PIN_L);
    hardware.hallRight = readHallSensor(EOL_PIN_R);
    hardware.knitSignal = digitalRead(EOL_PIN_R_K) == HIGH;
    hardware.laceSignal = digitalRead(EOL_PIN_R_L) == HIGH;
    hardware.encoderA = digitalRead(ENC_PIN_A) == HIGH;
    hardware.encoderB = digitalRead(ENC_PIN_B) == HIGH;
    hardware.beltPhase = digitalRead(ENC_PIN_C) == HIGH;
  }
  return sample;
}

/*!
 * \brief Is a job complete, and no new one started?
 *
 * After the last line, the firmware goes back to `init`, and from there to
 * `ready` as soon as the carriage passes a turn mark.
 */
bool isJobFinished(OpState_t state, bool lastLine) {
  return lastLine && (state == OpState::init || state == OpState::ready);
}

static void setAllSolenoids(uint16_t state) {
  const uint8_t message[] = {static_cast<uint8_t>(AYAB_API::setAllCmd), highByte(state), lowByte(state)};
  GlobalTester::setAllCmd(message, sizeof(message));
}

/*!
 * \brief Execute a command from the touch screen.
 *
 * The commands are ignored while the PC is using the machine.
 */
void execute(const DisplayCommand &command) {
  const OpState_t state = GlobalFsm::getState();
  if (command.action == DisplayAction::startTest) {
    if (state == OpState::wait_for_machine || isJobFinished(state, GlobalKnitter::getJob().lastLine)) {
      GlobalTester::startTest(GlobalKnitter::getMachineType());
    }
    return;
  }
  if (state != OpState::test) {
    return;
  }

  switch (command.action) {
  case DisplayAction::quitTest:
    GlobalTester::stopCmd();
    setAllSolenoids(0x0000U); // do not leave them energized
    GlobalTester::quitCmd();
    break;

  case DisplayAction::toggleSolenoid:
    if (command.value < 16U) {
      GlobalTester::stopCmd();
      setAllSolenoids(GlobalSolenoids::getSolenoids() ^ (1U << command.value));
    }
    break;

  case DisplayAction::allSolenoids:
    GlobalTester::stopCmd();
    setAllSolenoids(command.value != 0U ? SOLENOIDS_BITMASK : 0x0000U);
    break;

  case DisplayAction::alternate:
    GlobalTester::autoTestCmd();
    break;

  case DisplayAction::beep:
    GlobalTester::beepCmd();
    break;

  default:
    break;
  }
}

#endif // ARDUINO_AYAB_ESP32P4
