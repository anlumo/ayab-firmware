/*!
 * \file main.cpp
 * \brief Test of the WiFi chip (ESP32-C5) on the Waveshare ESP32-P4-WIFI6-DB module.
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

// Each step prints its result, and all results are shown again at the end.
// Nothing is saved: neither the password, nor anything on the SD card.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <SD_MMC.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp32-hal-hosted.h>
#include <esp_heap_caps.h>
#include <esp_hosted.h>
#include <esp_system.h>

#include "page.h"

constexpr char HOST_NAME[] = "ayab-test";
constexpr uint32_t CONNECT_TIMEOUT = 20000U;  // ms
constexpr uint32_t BROWSER_TIMEOUT = 180000U; // ms
constexpr int NUM_RESTARTS = 5;
constexpr size_t MAX_LOST_MEMORY = 2048U; // bytes for each restart of WiFi

enum Step : uint32_t {
  module,
  card,
  chipLink,
  scan,
  connection,
  browser,
  cardAndWifi,
  wifiAfterCard,
  restarts,
  NUM_STEPS
};

static const char *const STEP_NAMES[NUM_STEPS] = {
    "Module",
    "SD card without WiFi",
    "Link to the WiFi chip",
    "Search for networks",
    "Connect",
    "Files from the browser",
    "SD card while WiFi is on",
    "Start WiFi while the SD card is in use",
    "Switch WiFi off and on",
};

enum class Result : uint8_t { notRun, passed, failed, skipped };

struct Outcome {
  Result result;
  String detail;
};

static Outcome s_outcomes[NUM_STEPS];
static String s_network;
static String s_password;

// Survives a crash, so that the step can be named after the restart
constexpr uint32_t STEP_VALID = 0x41594142U;
RTC_NOINIT_ATTR static uint32_t s_stepValid;
RTC_NOINIT_ATTR static uint32_t s_currentStep;

static void begin(Step step) {
  s_currentStep = step;
  s_stepValid = STEP_VALID;
  Serial.printf("\n=== %u/%u %s\n", static_cast<unsigned>(step) + 1U, static_cast<unsigned>(NUM_STEPS),
                STEP_NAMES[step]);
}

static bool finish(Step step, Result result, const String &detail) {
  static const char *const NAMES[] = {"NOT RUN", "PASSED", "FAILED", "SKIPPED"};
  s_outcomes[step] = {result, detail};
  s_stepValid = 0U;
  Serial.printf("--> %s: %s\n", NAMES[static_cast<size_t>(result)], detail.c_str());
  return result == Result::passed;
}

static bool check(Step step, bool ok, const String &detail) {
  return finish(step, ok ? Result::passed : Result::failed, detail);
}

/// \param secret Do not show what is typed.
static String readLine(const char *question, bool secret = false) {
  Serial.print(question);
  while (Serial.available() > 0) {
    Serial.read();
  }
  String line;
  for (;;) {
    const int c = Serial.read();
    if (c < 0) {
      delay(5);
    } else if (c == '\r' || c == '\n') {
      if (c == '\r') {
        delay(5);
        if (Serial.peek() == '\n') {
          Serial.read();
        }
      }
      Serial.println();
      return line;
    } else if (c == '\b' || c == 0x7F) {
      if (!line.isEmpty()) {
        line.remove(line.length() - 1U);
        Serial.print("\b \b");
      }
    } else {
      line += static_cast<char>(c);
      Serial.print(secret ? '*' : static_cast<char>(c));
    }
  }
}

static void testModule() {
  begin(Step::module);
  const String chip = ESP.getChipModel();
  const uint32_t revision = ESP.getChipRevision();
  const uint32_t flash = ESP.getFlashChipSize() >> 20U;
  const uint32_t psram = ESP.getPsramSize() >> 20U;
  char text[96];
  snprintf(text, sizeof(text), "%s, revision %u.%u, %u MB flash, %u MB PSRAM", chip.c_str(),
           static_cast<unsigned>(revision / 100U), static_cast<unsigned>(revision % 100U),
           static_cast<unsigned>(flash), static_cast<unsigned>(psram));
  check(Step::module, chip.startsWith("ESP32-P4") && flash >= 16U && psram >= 16U, text);
}

/// The same settings as in the firmware. The card is only read.
static bool mountCard() { return SD_MMC.begin("/sdcard", false, false, SDMMC_FREQ_DEFAULT, 1U); }

/// \return Number of bytes that have been read, at most 1 MB, or -1 after an error
static long readCard() {
  constexpr size_t LIMIT = 1U << 20U;
  static uint8_t buffer[4096];
  File root = SD_MMC.open("/");
  if (!root) {
    return -1L;
  }
  size_t total = 0U;
  for (File file = root.openNextFile(); file && total < LIMIT; file = root.openNextFile()) {
    if (file.isDirectory()) {
      continue;
    }
    size_t left = std::min<size_t>(file.size(), LIMIT - total);
    while (left > 0U) {
      const size_t size = file.read(buffer, std::min(left, sizeof(buffer)));
      if (size == 0U) {
        return -1L;
      }
      left -= size;
      total += size;
    }
  }
  return static_cast<long>(total);
}

static void testCard() {
  begin(Step::card);
  if (!mountCard()) {
    finish(Step::card, Result::skipped, "no readable card (FAT32), the other steps with a card are skipped, too");
    return;
  }
  const long size = readCard();
  SD_MMC.end();
  check(Step::card, size >= 0L, size < 0L ? String("read error") : String(size / 1024L) + " KB read");
}

static bool hasCard() { return s_outcomes[Step::card].result == Result::passed; }

/// Needs an answer from the WiFi chip, not only from the memory of the ESP32-P4
static bool isLinkAlive() {
  uint32_t chipId = 0U;
  char name[20] = {};
  return esp_hosted_get_cp_info(&chipId, name, sizeof(name)) == ESP_OK && name[0] != '\0';
}

static bool testLink() {
  begin(Step::chipLink);
  WiFi.persistent(false);
  const uint32_t start = millis();
  if (!WiFi.mode(WIFI_STA)) {
    return finish(Step::chipLink, Result::failed, "no connection to the WiFi chip");
  }
  const uint32_t duration = millis() - start;
  uint32_t host[3];
  uint32_t chip[3];
  hostedGetHostVersion(&host[0], &host[1], &host[2]);
  hostedGetSlaveVersion(&chip[0], &chip[1], &chip[2]);
  const String target = hostedGetSlaveTargetName();
  char text[128];
  snprintf(text, sizeof(text), "%s with ESP-Hosted %u.%u.%u, this program has %u.%u.%u, started in %u ms",
           target.c_str(), static_cast<unsigned>(chip[0]), static_cast<unsigned>(chip[1]),
           static_cast<unsigned>(chip[2]), static_cast<unsigned>(host[0]), static_cast<unsigned>(host[1]),
           static_cast<unsigned>(host[2]), static_cast<unsigned>(duration));
  return check(Step::chipLink, target == "esp32c5" && isLinkAlive(), text);
}

static bool testScan() {
  begin(Step::scan);
  const int count = WiFi.scanNetworks();
  int fast = 0;
  for (int i = 0; i < count; i++) {
    const bool is5GHz = WiFi.channel(i) > 14;
    fast += is5GHz ? 1 : 0;
    Serial.printf("%3d: %4d dBm, channel %3d, %s GHz  %s\n", i + 1, static_cast<int>(WiFi.RSSI(i)),
                  static_cast<int>(WiFi.channel(i)), is5GHz ? "5  " : "2.4", WiFi.SSID(i).c_str());
  }
  // No 5 GHz network is not an error, there might be none
  return check(Step::scan, count > 0, String(std::max(count, 0)) + " networks, " + fast + " of them with 5 GHz");
}

static bool connectToNetwork() {
  WiFi.setHostname(HOST_NAME);
  WiFi.begin(s_network.c_str(), s_password.c_str());
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < CONNECT_TIMEOUT) {
    delay(100);
  }
  return WiFi.status() == WL_CONNECTED;
}

static bool testConnection() {
  begin(Step::connection);
  const int count = WiFi.scanComplete();
  const String choice = readLine("Number or name of the network, only Enter to skip: ");
  if (choice.isEmpty()) {
    return finish(Step::connection, Result::skipped, "no network chosen");
  }
  const long number = choice.toInt();
  s_network = number >= 1L && number <= count && String(number) == choice ? WiFi.SSID(number - 1L) : choice;
  s_password = readLine("Password, not shown and not saved: ", true);
  const uint32_t start = millis();
  if (!connectToNetwork()) {
    return finish(Step::connection, Result::failed, String("status ") + static_cast<int>(WiFi.status()));
  }
  return check(Step::connection, true,
               WiFi.localIP().toString() + ", channel " + WiFi.channel() + ", " + WiFi.RSSI() + " dBm, after " +
                   (millis() - start) + " ms");
}

static WebServer s_server(80);
static uint32_t s_checksum = 0U;
static bool s_browserFinished = false;
static String s_browserDetail;
static bool s_browserOk = false;

static void createServer() {
  s_server.on("/", HTTP_GET, [] { s_server.send(200, "text/html", PAGE); });
  s_server.on(
      "/upload", HTTP_POST, [] { s_server.send(200, "text/plain", String(s_checksum)); },
      [] {
        const HTTPRaw &raw = s_server.raw();
        if (raw.status == RAW_START) {
          s_checksum = 0U;
        } else if (raw.status == RAW_WRITE) {
          for (size_t i = 0U; i < raw.currentSize; i++) {
            s_checksum = s_checksum * 31U + raw.buf[i]; // the same as in page.h
          }
        }
      });
  s_server.on("/result", HTTP_POST, [] {
    s_server.send(200, "text/plain", "ok");
    const long count = s_server.arg("count").toInt();
    const long wrong = s_server.arg("wrong").toInt();
    const long failed = s_server.arg("failed").toInt();
    const long ms = std::max(1L, s_server.arg("ms").toInt());
    const long size = s_server.arg("size").toInt();
    s_browserOk = count > 0L && wrong == 0L && failed == 0L;
    s_browserDetail = String(count) + " files, " + wrong + " wrong, " + failed + " failed, " +
                      (count * size / ms * 1000L / 1024L) + " KB/s";
    s_browserFinished = true;
  });
}

static void testBrowser() {
  begin(Step::browser);
  const bool hasName = MDNS.begin(HOST_NAME);
  s_server.begin();
  Serial.printf("Open http://%s in a browser in the same network.\n", WiFi.localIP().toString().c_str());
  if (hasName) {
    Serial.printf("If you like, try http://%s.local as well.\n", HOST_NAME);
  }
  Serial.println("The page starts by itself. Press Enter to skip.");
  while (Serial.available() > 0) {
    Serial.read();
  }
  const uint32_t start = millis();
  bool skipped = false;
  while (!s_browserFinished && !skipped && millis() - start < BROWSER_TIMEOUT) {
    s_server.handleClient();
    skipped = Serial.available() > 0;
    delay(1);
  }
  for (int i = 0; i < 100; i++) { // let the browser receive the last answer
    s_server.handleClient();
    delay(2);
  }
  s_server.stop();
  MDNS.end();
  if (!s_browserFinished) {
    finish(Step::browser, skipped ? Result::skipped : Result::failed, skipped ? "by the user" : "no result in time");
    return;
  }
  check(Step::browser, s_browserOk, s_browserDetail);
}

static void testCardAndWifi() {
  begin(Step::cardAndWifi);
  if (!hasCard()) {
    finish(Step::cardAndWifi, Result::skipped, "no card");
    return;
  }
  const bool mounted = mountCard();
  const long size = mounted ? readCard() : -1L;
  const bool aliveBefore = isLinkAlive();
  if (mounted) {
    SD_MMC.end();
  }
  const bool aliveAfter = isLinkAlive();
  check(Step::cardAndWifi, size >= 0L && aliveBefore && aliveAfter,
        String(mounted ? "card mounted" : "card not mounted") + ", " + std::max(size, 0L) / 1024L +
            " KB read, WiFi chip answers: " + (aliveBefore ? "yes" : "no") + " with the card, " +
            (aliveAfter ? "yes" : "no") + " after it");
}

static void testWifiAfterCard() {
  begin(Step::wifiAfterCard);
  if (!hasCard()) {
    finish(Step::wifiAfterCard, Result::skipped, "no card");
    return;
  }
  WiFi.mode(WIFI_OFF);
  if (!mountCard()) {
    finish(Step::wifiAfterCard, Result::failed, "the card cannot be used after WiFi");
    WiFi.mode(WIFI_STA);
    return;
  }
  const bool started = WiFi.mode(WIFI_STA) && isLinkAlive();
  const bool readable = readCard() >= 0L;
  SD_MMC.end();
  check(Step::wifiAfterCard, started && readable,
        String("WiFi ") + (started ? "starts" : "does not start") + ", card " +
            (readable ? "readable" : "not readable"));
  if (!started) { // the next step needs a new start
    WiFi.mode(WIFI_OFF);
    WiFi.mode(WIFI_STA);
  }
}

static void testRestarts() {
  begin(Step::restarts);
  size_t first = 0U;
  size_t last = 0U;
  for (int i = 0; i < NUM_RESTARTS; i++) {
    const bool off = WiFi.mode(WIFI_OFF);
    delay(200);
    last = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    first = i == 0 ? last : first;
    Serial.printf("%d: off, %u bytes of internal memory are free\n", i + 1, static_cast<unsigned>(last));
    const bool on = off && WiFi.mode(WIFI_STA) && isLinkAlive();
    if (!on) {
      finish(Step::restarts, Result::failed, String("restart ") + (i + 1) + (off ? ": not started" : ": not stopped"));
      return;
    }
  }
  const long lost = (static_cast<long>(first) - static_cast<long>(last)) / (NUM_RESTARTS - 1);
  const bool reconnected = s_outcomes[Step::connection].result != Result::passed || connectToNetwork();
  check(Step::restarts, reconnected && lost <= static_cast<long>(MAX_LOST_MEMORY),
        String(NUM_RESTARTS) + " times, " + lost + " bytes lost each time" +
            (reconnected ? "" : ", but no connection to the network"));
}

static void showSummary() {
  static const char *const NAMES[] = {"not run", "PASSED ", "FAILED ", "skipped"};
  Serial.println("\n=== Summary");
  for (size_t i = 0U; i < NUM_STEPS; i++) {
    Serial.printf("%s  %s: %s\n", NAMES[static_cast<size_t>(s_outcomes[i].result)], STEP_NAMES[i],
                  s_outcomes[i].detail.c_str());
  }
  Serial.println("\nPress the reset button to start again.");
}

static void runTests() {
  testModule();
  testCard();
  if (!testLink()) {
    return;
  }
  testScan();
  if (testConnection()) {
    testBrowser();
  }
  testCardAndWifi();
  testWifiAfterCard();
  testRestarts();
}

void setup() {
  Serial.begin(115200);
  const esp_reset_reason_t reason = esp_reset_reason();
  Serial.println("\nTest of the WiFi chip on the ESP32-P4-WIFI6-DB module");
  if (reason != ESP_RST_POWERON && s_stepValid == STEP_VALID && s_currentStep < NUM_STEPS) {
    Serial.printf("\nThe module has restarted during the step \"%s\" (reason %d).\n", STEP_NAMES[s_currentStep],
                  static_cast<int>(reason));
    Serial.println("The messages before this restart show the cause.");
  }
  s_stepValid = 0U;
  // Also stops an endless loop of restarts
  readLine("Press Enter to start. ");
  createServer();
  runTests();
  s_password = "";
  WiFi.mode(WIFI_OFF);
  showSummary();
}

void loop() { delay(1000); }
