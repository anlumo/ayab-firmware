/*!
 * \file model.cpp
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

#ifdef ARDUINO_AYAB_ESP32P4

#include "model.h"

#include "../knitter.h"

/*!
 * \brief Work out the new status.
 * \param sample Snapshot of the firmware state.
 * \param now Current time in ms.
 */
const DisplayStatus &DisplayModel::update(const MachineSample &sample, uint32_t now) {
  m_status.machine = sample.machine;
  // During a pattern job, it can only be a request of the PC that was refused
  m_status.error = sample.pattern.active ? ErrorCode::success : sample.error;
  m_status.hardware = sample.hardware;
  m_status.carriage = sample.carriage;
  m_status.direction = sample.direction;

  const auto machine = static_cast<uint8_t>(sample.machine);
  const bool machineKnown = machine < NUM_MACHINES;
  m_status.numNeedles = machineKnown ? NUM_NEEDLES[machine] : 0U;
  m_status.carriageNeedle =
      static_cast<int16_t>(sample.position - (machineKnown ? END_LEFT_PLUS_OFFSET[machine] : 0));

  countRows(sample);
  m_status.view = selectView(sample, now);
  updateNeedles(sample);
  m_lastState = sample.state;
  return m_status;
}

/*!
 * \brief Count the rows of the job.
 *
 * The firmware only knows the line number modulo 256. It is incremented when
 * the next line is requested, and starts with 0.
 */
void DisplayModel::countRows(const MachineSample &sample) {
  if (sample.state == OpState::knit) {
    const uint32_t previousLines = m_lines;
    if (m_lastState != OpState::knit) {
      // It is 255 before the first request
      m_lines = static_cast<uint8_t>(sample.lineNumber + 1U);
      m_status.severalColors = false;
      m_status.color = 0U;
      m_status.yarnChange = false;
    } else {
      m_lines += static_cast<uint8_t>(sample.lineNumber - m_lastLineNumber);
    }
    m_lastLineNumber = sample.lineNumber;
    updateYarn(sample, m_lines != previousLines);
  } else {
    m_status.yarnChange = false;
    if (!isJobFinished(sample.state, sample.lastLine)) {
      m_lines = 0U;
      m_status.severalColors = false;
    }
  }

  if (sample.pattern.active) {
    m_status.patternJob = true;
    m_status.totalRows = sample.pattern.rows;
    m_status.ribber = sample.pattern.ribber;
    m_status.severalColors = sample.pattern.ribber;
    m_startPass = sample.pattern.startPass;
    if (m_lines <= 1U) {
      m_status.color = sample.pattern.startColor;
    }
  } else if (!isJobFinished(sample.state, sample.lastLine)) {
    m_status.patternJob = false;
    m_status.totalRows = 0U;
    m_status.ribber = false;
    m_startPass = 0U;
  }

  // The last line is an empty one that is added to the pattern
  const uint32_t passes = sample.lastLine && m_lines > 0U ? m_lines - 1U : m_lines;
  const uint32_t currentPass = m_startPass + (passes > 0U ? passes - 1U : 0U);
  const uint32_t passesPerRow = m_status.ribber ? 2U : 1U;
  m_status.row = passes > 0U ? currentPass / passesPerRow + 1U : 0U;
  m_status.secondPass = currentPass % passesPerRow != 0U;
}

/*!
 * \brief Work out which yarn is needed.
 * \param nextLine The next line has been requested since the last sample.
 *
 * The color of a line belongs to the needles that are being selected. They are
 * knitted in the next pass, so the yarn is always one line behind.
 */
void DisplayModel::updateYarn(const MachineSample &sample, bool nextLine) {
  if (nextLine && m_lines > 1U) {
    m_status.yarnChange = m_lineColor != m_status.color;
    m_status.color = m_lineColor;
  } else if (m_status.carriageNeedle >= sample.startNeedle && m_status.carriageNeedle <= sample.stopNeedle) {
    m_status.yarnChange = false;
  }

  // `sample.color` belongs to the previous line until the next one arrives. The
  // PC always sends color 0 for single bed knitting.
  if (!sample.lineRequested && !sample.lastLine && m_lines > 0U) {
    m_lineColor = sample.color;
    m_status.severalColors = m_status.severalColors || sample.color != 0U;
    if (m_lines == 1U) {
      m_status.color = m_lineColor; // the first pass only selects needles
    }
  }
}

DisplayView DisplayModel::selectView(const MachineSample &sample, uint32_t now) {
  if (sample.state != OpState::knit || !sample.lineRequested) {
    m_waiting = false;
  } else if (!m_waiting) {
    m_waiting = true;
    m_waitingSince = now;
  }

  if (isJobFinished(sample.state, sample.lastLine)) {
    return DisplayView::finished;
  }
  switch (sample.state) {
  case OpState::init:
    return DisplayView::findCarriage;
  case OpState::ready:
    return DisplayView::ready;
  case OpState::knit:
    if (sample.lastLine) {
      return DisplayView::lastPass;
    }
    return m_waiting && now - m_waitingSince >= LINE_TIMEOUT ? DisplayView::waitingForLine : DisplayView::knitting;
  case OpState::test:
    return DisplayView::test;
  case OpState::error:
    return DisplayView::error;
  default:
    return DisplayView::idle;
  }
}

void DisplayModel::updateNeedles(const MachineSample &sample) {
  const bool job = sample.state == OpState::knit;
  for (uint8_t i = 0U; i < MAX_NEEDLES; i++) {
    NeedleState needle = NeedleState::unused;
    if (job && i < m_status.numNeedles && i >= sample.startNeedle && i <= sample.stopNeedle) {
      const bool selected = (sample.line[i / 8U] & (1U << (i % 8U))) == 0U;
      needle = selected ? NeedleState::selected : NeedleState::idle;
    }
    m_status.needles[i] = needle;
  }
}

#endif // ARDUINO_AYAB_ESP32P4
