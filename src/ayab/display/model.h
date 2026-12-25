/*!
 * \file model.h
 * \brief Works out what the display shows, independent of the graphics library.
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

#ifndef DISPLAY_MODEL_H_
#define DISPLAY_MODEL_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "machine.h"

/// The PC normally answers a line request at once. Warn after this time.
constexpr uint32_t LINE_TIMEOUT = 700U; // ms

constexpr uint8_t MAX_NEEDLES = 200U;

enum class DisplayView : uint8_t {
  idle,         // waiting for the PC
  findCarriage, // waiting for the carriage to pass a turn mark
  ready,        // waiting for the PC to start the job
  knitting,
  waitingForLine, // the PC does not send the next line
  lastPass,       // pattern complete, one more pass to end the job
  finished,
  test,
  error
};

enum class NeedleState : uint8_t { unused, idle, selected };

struct DisplayStatus {
  DisplayView view;
  Machine_t machine;
  Err_t error;

  // Job
  uint32_t row;       // current row, starts with 1, 0 = none yet
  bool patternJob;    // a stored pattern, without the PC
  uint32_t totalRows; // 0 = unknown, the PC does not send it
  bool ribber;        // the stored pattern needs two passes per row, one for each color
  bool secondPass;    // of the current row, or of the row where the job is going to start
  bool severalColors; // one pass per color
  uint8_t color;      // yarn for the current pass, 0 = A
  bool yarnChange;    // it is a different one than before, until the carriage reaches the needles
  uint8_t numNeedles; // 0 = unknown machine
  NeedleState needles[MAX_NEEDLES];

  // Carriage
  Carriage_t carriage;
  Direction_t direction;
  int16_t carriageNeedle; // can be outside of the needle bed

  HardwareSample hardware;
};

class DisplayModel {
public:
  const DisplayStatus &update(const MachineSample &sample, uint32_t now);

private:
  void countRows(const MachineSample &sample);
  void updateYarn(const MachineSample &sample, bool nextLine);
  DisplayView selectView(const MachineSample &sample, uint32_t now);
  void updateNeedles(const MachineSample &sample);

  DisplayStatus m_status = {};
  OpState_t m_lastState = OpState::wait_for_machine;
  uint8_t m_lastLineNumber = 0U;
  uint32_t m_lines = 0U; // lines requested in this job
  uint8_t m_lineColor = 0U; // of the needles that are being selected
  uint32_t m_startPass = 0U; // of a stored pattern
  bool m_waiting = false;
  uint32_t m_waitingSince = 0U;
};

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_MODEL_H_
