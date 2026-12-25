/*!
 * \file machine.h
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

#ifndef DISPLAY_MACHINE_H_
#define DISPLAY_MACHINE_H_

#ifdef ARDUINO_AYAB_ESP32P4

#include "../com.h"
#include "../encoders.h"
#include "../fsm.h"
#include "../patterns/job.h"

// Everything in this file must be called from the main loop only.

/// State of the hardware inputs and outputs, only valid in `OpState::test`
struct HardwareSample {
  uint16_t solenoids;
  uint16_t hallLeft;  // 0..1023 for 0..5V
  uint16_t hallRight; // 0..1023 for 0..5V
  bool knitSignal;    // right sensor of the KH910/950, active low
  bool laceSignal;    // right sensor of the KH910/950, active high
  bool encoderA;
  bool encoderB;
  bool beltPhase;
};

/// Snapshot of the firmware state
struct MachineSample {
  OpState_t state;
  Machine_t machine;
  Carriage_t carriage;
  Direction_t direction;
  Position_t position;
  uint8_t startNeedle;
  uint8_t stopNeedle;
  uint8_t lineNumber; // last line requested from the PC, modulo 256
  bool lineRequested; // the PC has not sent that line yet
  bool lastLine;
  uint8_t color;
  uint8_t line[MAX_LINE_BUFFER_LEN]; // needles of the current line, bit = 0: selected
  Err_t error;                       // reason why the last request of the PC was refused
  PatternProgress pattern;           // job without the PC
  HardwareSample hardware;
};

enum class DisplayAction : uint8_t {
  startTest,
  quitTest,
  toggleSolenoid, // value = number of the solenoid
  allSolenoids,   // value = 1: on, 0: off
  alternate,
  beep,
  stopPattern // job without the PC
};

struct DisplayCommand {
  DisplayAction action;
  uint8_t value;
};

MachineSample sampleMachine();
void execute(const DisplayCommand &command);

#endif // ARDUINO_AYAB_ESP32P4

#endif // DISPLAY_MACHINE_H_
