/*!`
 * \file test_esp32p4.cpp
 * \brief Tests for the parts that are specific to the AYAB-ESP32-P4 board.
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

#include <vector>

#include <beeper.h>
#include <board.h>
#include <encoders.h>
#include <solenoids.h>
#include <Wire.h>

using namespace ::testing;

// The solenoid drivers are wired to the MCP23017 like this:
//   solenoids 0..7  -> GPB7..GPB0 (reversed)
//   solenoids 8..15 -> GPA0..GPA7
// The expander value has port A in the low byte and port B in the high byte.

TEST(Esp32P4SolenoidsTest, test_solenoids_8_to_15_are_on_port_A_in_order) {
  for (uint8_t i = 0; i < 8; i++) {
    EXPECT_EQ(solenoidsToExpander(1U << (8 + i)), 1U << i) << "solenoid " << 8 + i;
  }
}

TEST(Esp32P4SolenoidsTest, test_solenoids_0_to_7_are_on_port_B_reversed) {
  for (uint8_t i = 0; i < 8; i++) {
    EXPECT_EQ(solenoidsToExpander(1U << i), 1U << (15 - i)) << "solenoid " << +i;
  }
}

// The analog sensor inputs see 0.6 x the sensor voltage. The values must have
// the scale of the Arduino Uno: 0..1023 for a sensor voltage of 0..5V.

constexpr int IDLE_MV = 1500; // sensor at 2.5V, no magnet

class Esp32P4EncodersTest : public ::testing::Test {
protected:
  void SetUp() override {
    arduinoMock = arduinoMockInstance();
  }

  void TearDown() override {
    releaseArduinoMock();
  }

  uint16_t leftHallValue(int millivolts) {
    EXPECT_CALL(*arduinoMock, analogRead(EOL_PIN_L)).WillOnce(Return(millivolts));
    return encoders.getHallValue(Direction_t::Left);
  }

  // The right sensor of the KH910/950 has two digital signals
  Carriage_t passRightSensorKh910(int knitSignal, int laceSignal) {
    encoders.init(Machine_t::Kh910);
    EXPECT_CALL(*arduinoMock, digitalRead(EOL_PIN_R_K)).WillRepeatedly(Return(knitSignal));
    EXPECT_CALL(*arduinoMock, digitalRead(EOL_PIN_R_L)).WillRepeatedly(Return(laceSignal));
    return stepLeft();
  }

  Carriage_t passRightSensorKh930(int millivolts) {
    encoders.init(Machine_t::Kh930);
    EXPECT_CALL(*arduinoMock, analogRead(EOL_PIN_R)).WillRepeatedly(Return(millivolts));
    return stepLeft();
  }

  // One encoder step to the left
  Carriage_t stepLeft() {
    EXPECT_CALL(*arduinoMock, digitalRead(ENC_PIN_A)).WillOnce(Return(HIGH)).WillOnce(Return(LOW));
    EXPECT_CALL(*arduinoMock, digitalRead(ENC_PIN_B)).WillOnce(Return(LOW)).WillOnce(Return(HIGH));
    EXPECT_CALL(*arduinoMock, digitalRead(ENC_PIN_C)).WillRepeatedly(Return(LOW));
    EXPECT_CALL(*arduinoMock, analogRead(EOL_PIN_L)).WillRepeatedly(Return(IDLE_MV));
    encoders.encA_interrupt();
    encoders.encA_interrupt();
    return encoders.getCarriage();
  }

  ArduinoMock *arduinoMock;
  Encoders encoders;
};

TEST_F(Esp32P4EncodersTest, test_hall_value_has_the_scale_of_the_uno) {
  encoders.init(Machine_t::Kh930);
  EXPECT_EQ(leftHallValue(0), 0U);
  EXPECT_EQ(leftHallValue(1500), 511U);
  EXPECT_EQ(leftHallValue(3000), 1023U);
}

TEST_F(Esp32P4EncodersTest, test_hall_value_is_limited_to_10_bits) {
  encoders.init(Machine_t::Kh930);
  EXPECT_EQ(leftHallValue(3300), 1023U);
}

TEST_F(Esp32P4EncodersTest, test_kh910_knit_carriage) {
  EXPECT_EQ(passRightSensorKh910(LOW, LOW), Carriage_t::Knit);
  EXPECT_EQ(encoders.getPosition(), END_RIGHT_MINUS_OFFSET[0]);
}

TEST_F(Esp32P4EncodersTest, test_kh910_lace_carriage) {
  EXPECT_EQ(passRightSensorKh910(HIGH, HIGH), Carriage_t::Lace);
}

TEST_F(Esp32P4EncodersTest, test_kh910_no_carriage) {
  EXPECT_EQ(passRightSensorKh910(HIGH, LOW), Carriage_t::NoCarriage);
}

TEST_F(Esp32P4EncodersTest, test_kh930_carriage_at_the_right_sensor) {
  EXPECT_EQ(passRightSensorKh930(300), Carriage_t::Lace);
  EXPECT_EQ(passRightSensorKh930(IDLE_MV), Carriage_t::NoCarriage);
  EXPECT_EQ(passRightSensorKh930(2500), Carriage_t::Knit);
}

TEST_F(Esp32P4EncodersTest, test_kh910_right_hall_value_follows_the_knit_signal) {
  encoders.init(Machine_t::Kh910);
  EXPECT_CALL(*arduinoMock, digitalRead(EOL_PIN_R_K)).WillOnce(Return(HIGH)).WillOnce(Return(LOW));
  EXPECT_EQ(encoders.getHallValue(Direction_t::Right), 1023U);
  EXPECT_EQ(encoders.getHallValue(Direction_t::Right), 0U);
}

constexpr uint8_t MCP23017_REG_IODIRA = 0x00;
constexpr uint8_t MCP23017_REG_OLATA = 0x14;

class Esp32P4ExpanderTest : public ::testing::Test {
protected:
  void SetUp() override {
    arduinoMock = arduinoMockInstance();
    wireMock = WireMockInstance();
  }

  void TearDown() override {
    releaseWireMock();
    releaseArduinoMock();
  }

  // Two consecutive registers, for port A and port B
  void expectWrite(uint8_t reg, uint8_t portA, uint8_t portB) {
    EXPECT_CALL(*wireMock, beginTransmission(0x20));
    EXPECT_CALL(*wireMock, write(TypedEq<uint8_t>(reg)));
    EXPECT_CALL(*wireMock, write(TypedEq<uint8_t>(portA)));
    EXPECT_CALL(*wireMock, write(TypedEq<uint8_t>(portB)));
    EXPECT_CALL(*wireMock, endTransmission());
  }

  ArduinoMock *arduinoMock;
  WireMock *wireMock;
  Solenoids solenoids;
};

TEST_F(Esp32P4ExpanderTest, test_init_switches_off_before_enabling_the_outputs) {
  InSequence s;
  expectWrite(MCP23017_REG_OLATA, 0x00, 0x00);
  expectWrite(MCP23017_REG_IODIRA, 0x00, 0x00);
  solenoids.init();
}

TEST_F(Esp32P4ExpanderTest, test_setSolenoids_writes_both_ports) {
  InSequence s;
  expectWrite(MCP23017_REG_OLATA, 0x01, 0x80);
  solenoids.setSolenoids(0x0101);
}

TEST_F(Esp32P4ExpanderTest, test_setSolenoid_writes_both_ports) {
  InSequence s;
  expectWrite(MCP23017_REG_OLATA, 0x00, 0x01);
  solenoids.setSolenoid(7, true);
}

class Esp32P4OutputTest : public ::testing::Test {
protected:
  void SetUp() override {
    arduinoMock = arduinoMockInstance();
  }

  void TearDown() override {
    releaseArduinoMock();
  }

  ArduinoMock *arduinoMock;
};

// The LEDs are connected between 3.3V and the pin
TEST_F(Esp32P4OutputTest, test_leds_are_active_low) {
  EXPECT_CALL(*arduinoMock, digitalWrite(LED_PIN_A, LOW));
  writeLed(LED_PIN_A, HIGH);
  EXPECT_CALL(*arduinoMock, digitalWrite(LED_PIN_B, HIGH));
  writeLed(LED_PIN_B, LOW);
}

// The buzzer is switched by a transistor: it needs a square wave to make a
// sound, and must be without current when it is silent.
TEST_F(Esp32P4OutputTest, test_buzzer_is_off_between_and_after_the_beeps) {
  unsigned long now = 0;
  std::vector<int> duty;
  EXPECT_CALL(*arduinoMock, millis).WillRepeatedly([&] { return now; });
  EXPECT_CALL(*arduinoMock, analogWrite(PIEZO_PIN, _))
      .WillRepeatedly([&](uint8_t, int value) { duty.push_back(value); });

  Beeper beeper;
  beeper.init(true);
  beeper.finishedLine();
  for (int i = 0; i < 100; i++) {
    now += 10;
    beeper.schedule();
  }
  EXPECT_EQ(duty, (std::vector<int>{0, 128, 0, 128, 0, 128, 0, 0}));
}

TEST_F(Esp32P4OutputTest, test_init_silences_the_buzzer) {
  // `init()` is called for each new job, maybe in the middle of a beep
  EXPECT_CALL(*arduinoMock, analogWrite(PIEZO_PIN, 0));
  Beeper beeper;
  beeper.init(true);
}

int main(int argc, char *argv[]) {
  ::testing::InitGoogleMock(&argc, argv);
  return RUN_ALL_TESTS();
}
