# AYAB-ESP32-P4 firmware: documentation

These documents describe the firmware for the AYAB-ESP32-P4 board: knitting with the AYAB app, the touch display, and knitting stored patterns without a computer. The board itself is described in [ayab-hardware](https://github.com/anlumo/ayab-hardware/blob/main/docs/README.md).

| Document | For | Content |
| --- | --- | --- |
| [User guide](user-guide.md) | knitters | from switching on to a finished piece, messages on the display, troubleshooting |
| [Patterns](patterns.md) | knitters and developers | file format, how needles are selected, ribber, SD card, warnings, previews |
| [Architecture](architecture.md) | developers | tasks, states, data flow, storage, differences from the Arduino Uno |
| [Serial protocol](serial-protocol.md) | developers | AYAB API version 6, with recorded examples and known issues |
| [Development](development.md) | developers | building, tests, adding features |
| [Patterns over WiFi](wifi-transfer.md) | developers | proposal, **not implemented** |

The folder [doc/](../doc) is older. It has the screenshots and two documents of the original firmware.

## Status

**Nothing here has run on real hardware yet.** Everything was tested on a PC, with simulated sensors, carriage and display.

| Feature | Simulated and tested | On hardware |
| --- | --- | --- |
| Knitting with the AYAB app | yes | no |
| Display, touch, hardware test | screens yes, drivers only compiled | no |
| Stored patterns, editor, library | yes | no |
| Two colors with the ribber | yes, compared with the AYAB app | no |
| Patterns from an SD card | reading images yes, card driver only compiled | no |
| Previews of the knitted piece | yes, the look was judged by eye | no |
| Patterns over WiFi | not implemented, there is only a [test for the module](../test/wifi_c5/README.md) | no |

Supported machines: KH910/950, KH900/930/940/965 and KH270.
