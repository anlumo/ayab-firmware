# Patterns over WiFi

**Status: proposal, not implemented.** It was only checked if it is possible. The firmware has no WiFi code.

## Goal

Send patterns from a phone or computer to the board, without an SD card and without installing an app.

1. Tap *WiFi* on the display, choose the network and enter its password on the display.
2. Open the address that the display shows, for example `http://ayab.local`.
3. Choose an image on the web page, check the preview and save it to *My patterns*.

Useful additions:

- The page makes larger pictures smaller and reduces them to two colors. The browser can do this, so the board only receives finished patterns.
- Download the patterns of the board as a backup.

## Decisions to make

| Topic | Proposal | Reason |
| --- | --- | --- |
| When is WiFi on? | only while its screen is open | It cannot disturb knitting, and nothing is written to the flash memory during a job. |
| Protection of the page | none | It is only reachable while the screen is open. But everybody in the same network can add patterns then. |
| Password of the network | saved on the board | It would not be encrypted. |
| Format | PBM, like the saved files | `decodePattern()` already checks it. |

## What was checked

- **Hardware:** the module has an ESP32-C5 for WiFi. It is connected to the ESP32-P4 with SDIO: clock 18, command 19, data 14 to 17, reset 54. The AYAB board uses none of these pins. The SD card has its own interface (slot 0, WiFi is slot 1).
- **Antenna:** the UM version of the module needs an external one.
- **Size:** a test build with WiFi, a web server and mDNS worked. It was only compiled, not started.

  | | Program | RAM |
  | --- | --- | --- |
  | Now | 1230712 bytes (18.8 %) | 30404 bytes (9.3 %) |
  | With WiFi | 1786518 bytes (27.3 %) | 41028 bytes (12.5 %) |

  This build still used the libraries for the ESP32-C6, so it would not run on the module. The size should be similar with the right ones.

- **Speed:** the network code of the framework runs on core 0, like the display. The needles use core 1.

## Risks

- **WiFi chip:** the libraries of the Arduino framework only accept an ESP32-C6, and stop the program when they find the ESP32-C5 of this module. They have to be compiled again with `custom_sdkconfig`, like in [`test/wifi_c5`](../test/wifi_c5/README.md). That works, but was not tried on a module yet.
- **Versions:** the framework contains ESP-Hosted 2.13.1. The firmware file for the ESP32-C5 in Waveshare's repository contains the version 2.12.9. Whether they work together has to be tested. It is not known which version is on a delivered module.
- **SD card and WiFi together** are not tested, they share the same controller.

## Steps

1. Run [`test/wifi_c5`](../test/wifi_c5/README.md) on the module, before anything else is built.
2. Web page and receiving patterns, tested on a PC like the rest.
3. Screen for the network and the password.
4. Test on the module: transfer, SD card and WiFi one after the other, then knitting with WiFi switched off again.
