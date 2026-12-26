# Development

## Build

```bash
git clone --recurse-submodules --branch ayab-esp32p4 https://github.com/anlumo/ayab-firmware.git
cd ayab-firmware
pio run --environment ayab-esp32p4                  # only build
pio run --environment ayab-esp32p4 --target upload  # build and write to the board
```

- The first build downloads several gigabytes.
- **Unplug all other boards before an upload**, or add `--upload-port /dev/serial/by-id/...`. PlatformIO takes the first serial port that it finds, and replaces the program on that device.
- The module needs an ESP32-P4 with chip revision 3.1 or later. Older ones need another board definition and were not tried.
- `scripts/preBuild.py` creates `src/ayab/version.h` from the last Git tag. Without a tag, the version is 0.0.0.
- Always build `uno` too. Its memory is nearly full, and the changes for the ESP32-P4 must not make it larger.

## Tests

No hardware is needed. The tests use GoogleTest and replace the Arduino functions.

```bash
export CMAKE_POLICY_VERSION_MINIMUM=3.5  # for CMake 4
cmake -S test -B build_test
cmake --build build_test -j8
ctest --test-dir build_test
```

| Program | Tests | Content |
| --- | --- | --- |
| `ayab_test_uno` | 75 | original firmware |
| `ayab_test_knitter` | 28 | original firmware, `Knitter` alone |
| `ayab_test_esp32p4` | 136 | board, jobs with a simulated carriage, patterns, previews |
| `ayab_test_display_ui` | 66 | screens and SD card, only with `-DDISPLAY_TESTS=ON` |

The screens are operated like by a user, and are saved as images in the current directory:

```bash
cmake -S test -B build_display -DDISPLAY_TESTS=ON
cmake --build build_display --target ayab_test_display_ui -j8
mkdir -p images && cd images
../build_display/ayab_test_display_ui
```

Useful to know:

- `test/esp32p4_session.h` simulates the carriage, the sensors and the app: `moveTo(needle)`, `receive(id, data)`.
- Test the carriage far outside of the needle bed, too. A color changer needs up to 120 needles of space in the tests.
- `test/test.sh` needs `gcovr`. Without it, the script fails after the tests have passed.
- Copied submodules can break the test setup. Use `git submodule update --init`.
- [`test/wifi_c5`](../test/wifi_c5/README.md) is a separate program for the module, not a unit test.
- Find memory errors with `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -g"` and the same for `CMAKE_C_FLAGS`.

## Before a commit

1. All tests pass, and both environments build.
2. Changed screens were looked at as images. Tests do not find poor contrast or crowded text.
3. New code for the ESP32-P4 is inside `#ifdef ARDUINO_AYAB_ESP32P4`.
4. The rules in [Architecture](architecture.md#tasks) are kept: no flash access while knitting, and no direct calls from the display task.
5. README, screenshots in `doc/display` and these documents are up to date.

## Add a ready-made pattern

Add an entry to [`library.cpp`](../src/ayab/patterns/library.cpp): name, technique, width, height and the rows as text, where `X` is a drawn stitch. The first row of the text is the top one. A pattern must fit together at all edges and must not cause a warning, and no two needles side by side may tuck. The tests check this.

## Add a screen

1. Put decisions into `display/model` or `patterns/`, without LVGL, and test them there.
2. Build the screen with the functions in `display/ui_widgets.h`, so that buttons and colors look the same everywhere.
3. Use characters from ASCII only, the fonts have no others.
4. Test it in `test/test_display_ui.cpp`, with a job of the computer that starts while the screen is open.

## Compare with the AYAB app

If the selection of needles changes, compare it with the app instead of only testing it against your own idea. Its Python code can be used without the user interface: `ayab.engine.mode` creates the passes, and `ayab.engine.control` the needles. Random patterns with different sizes and positions find more than a few chosen ones. In the app, the most frequent color is yarn A, so draw less than half of the stitches.

## Tools

| Tool | Version |
| --- | --- |
| PlatformIO platform | pioarduino 61.04.00, with Arduino 4.0.0 |
| LVGL | 9.6.1 |
| Board definition | `esp32-p4_r3` |
