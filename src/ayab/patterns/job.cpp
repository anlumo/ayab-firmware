/*!
 * \file job.cpp
 * \brief Knits a stored pattern without the PC.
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

#include "job.h"

#include "../beeper.h"
#include "../com.h"
#include "../knitter.h"
#include "../solenoids.h"

static std::unique_ptr<const KnitRequest> s_request; // `nullptr` if there is no job
static bool s_knitting = false;                      // the carriage has been found
static uint32_t s_nextPass = 0U;
static uint8_t s_line[MAX_LINE_BUFFER_LEN];

/*!
 * \brief Can a stored pattern be knitted now, or is the PC using the machine?
 */
bool isMachineFree() {
  const OpState_t state = GlobalFsm::getState();
  return !isPatternJobActive() &&
         (state == OpState::wait_for_machine || isJobFinished(state, GlobalKnitter::getJob().lastLine));
}

/*!
 * \brief Start to knit a stored pattern.
 * \param request Pattern and settings, kept until the end of the job.
 * \return Error code (0 = success, other values = error).
 *
 * The first pass starts as soon as the carriage passes a turn mark.
 */
Err_t startPatternJob(std::unique_ptr<const KnitRequest> request) {
  if (request == nullptr) {
    return ErrorCode::null_pointer_argument;
  }
  if (!isMachineFree()) {
    return ErrorCode::wrong_machine_state;
  }
  Err_t error = checkSettings(request->settings);
  if (error != ErrorCode::success) {
    return error;
  }
  resetForNextJob();
  error = GlobalKnitter::initMachine(request->settings.machine);
  if (error == ErrorCode::success) {
    s_knitting = false;
    s_nextPass = startPass(request->settings);
    s_request = std::move(request);
  }
  return error;
}

/*!
 * \brief Stop the job at once, and switch off the solenoids.
 */
void stopPatternJob() {
  if (!isPatternJobActive()) {
    return;
  }
  s_request.reset();
  detachInterrupt(digitalPinToInterrupt(ENC_PIN_A));
  resetForNextJob();
  GlobalSolenoids::setSolenoids(0x0000U);
}

/*!
 * \brief Do what the PC does in a normal job. Call it after `GlobalFsm::dispatch()`.
 */
void updatePatternJob() {
  if (!isPatternJobActive()) {
    return;
  }
  const JobSettings &settings = s_request->settings;
  const OpState_t state = GlobalFsm::getState();
  if (!s_knitting) {
    if (state == OpState::ready) {
      GlobalBeeper::init(true);
      memset(s_line, 0xFF, sizeof(s_line));
      s_knitting = GlobalKnitter::startKnitting(settings.firstNeedle, settings.lastNeedle, s_line, false) ==
                   ErrorCode::success;
    }
    return;
  }
  if (state != OpState::knit) {
    s_request.reset(); // finished
    return;
  }

  const KnittingJob job = GlobalKnitter::getJob();
  if (!job.lineRequested) {
    return;
  }
  // Like the PC, add an empty line. `Knitter` ends the job after it.
  const bool last = s_nextPass >= numPasses(settings);
  if (last) {
    memset(s_line, 0xFF, sizeof(s_line));
  } else {
    selectPass(*s_request, s_nextPass, s_line);
    s_nextPass++;
  }
  GlobalKnitter::setNextLine(job.lineNumber);
  if (last) {
    GlobalKnitter::setLastLine();
  }
}

bool isPatternJobActive() { return s_request != nullptr; }

PatternProgress getPatternProgress() {
  if (!isPatternJobActive()) {
    return {};
  }
  const JobSettings &settings = s_request->settings;
  const uint32_t currentPass = s_nextPass > 0U ? s_nextPass - 1U : 0U;
  return {true,          settings.ribber, passColor(settings, currentPass), startColor(settings), startPass(settings),
          settings.rows};
}

#endif // ARDUINO_AYAB_ESP32P4
