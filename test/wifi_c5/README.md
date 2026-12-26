# Test of the WiFi chip

A program for the Waveshare ESP32-P4-WIFI6-DB module alone, without the AYAB board. It finds out if the firmware can use the ESP32-C5 on the module, before anything is built on it.

**Status: compiled, not run on a module yet.**

## Why it needs its own build

The libraries of the Arduino framework are made for modules with an ESP32-C6. When they find another chip, they stop the program (`Identified slave [esp32c5] != Expected [esp32c6]`), and it restarts again and again. `custom_sdkconfig` in `platformio.ini` compiles the libraries for the ESP32-C5. The AYAB firmware needs the same setting as soon as it uses WiFi.

## Run it

Needed: the module with its antenna, a USB-C cable, and a phone or computer in the same network. A microSD card (FAT32) with some files is optional. The card is only read.

> [!WARNING]
> This replaces the program on the device at the serial port. Unplug other boards, or look up the right port first with `ls -l /dev/serial/by-id/`. Without `--upload-port`, nothing is written.

```bash
cd test/wifi_c5
export PLATFORMIO_CORE_DIR=~/.platformio-c5   # keeps the libraries of the AYAB firmware
pio run --target upload --upload-port /dev/serial/by-id/usb-...
pio device monitor --port /dev/serial/by-id/usb-...
```

The first build compiles all libraries and downloads several gigabytes. Without the separate folder, PlatformIO installs the framework again each time you change between this test and the firmware.

Press Enter in the monitor to start. The test asks for the network and its password. The password is not shown and not saved.

## Steps

| Step | Passed if |
| --- | --- |
| Module | it is an ESP32-P4 with enough memory |
| SD card without WiFi | the files can be read, skipped without a card |
| Link to the WiFi chip | an ESP32-C5 answers. Shows the versions of ESP-Hosted on both sides. |
| Search for networks | at least one is found. Also counts the ones with 5 GHz. |
| Connect | the module gets an address within 20 seconds |
| Files from the browser | 40 files with 25 KB, the size of the largest pattern, arrive without a mistake. Open the address that is shown, the page does the rest. |
| SD card while WiFi is on | the card can be read, and the WiFi chip answers with the card and after it |
| Start WiFi while the SD card is in use | WiFi starts, and the card is still readable |
| Switch WiFi off and on | works 5 times, connects again, and loses at most 2 KB of memory each time |

If the module crashes, it names the step after the restart and waits for Enter.

## What the results mean

- **Link failed:** the firmware on the ESP32-C5 does not answer, or is too old. Nothing else can work then.
- **A step with the SD card failed:** both use the same controller. The firmware then has to close the card before it starts WiFi, or the other way round.
- **Switching off and on failed:** WiFi cannot be limited to its own screen without a restart of the board.

Keep the whole output of the monitor, it shows the reason for a failure. It contains the names of the networks nearby.
