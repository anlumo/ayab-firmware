## AYAB - All Yarns Are Beautiful


_The goal of the AYAB project is to provide an alternative way to control the famous Brother KH-9xx range of knitting machines using a computer_

http://ayab-knitting.com


-----

# AYAB Firmware

This is the firmware for the Arduino-based hardware that is part of the AYAB project.

## Branching Model

**Development of the latest and upcoming features happens on the 'main' branch.** For each major release, a dedicated maintenance branch is created to manage bug fixes, security patches, and backporting for that specific release. These branches follow the naming convention <version>-maint (e.g. *0.95-maint*). This approach allows us to continue forward development while ensuring stability and long-term support for previous versions.

## Updating your AYAB firmware

In [ayab-desktop](https://github.com/AllYarnsAreBeautiful/ayab-desktop): go to Tools \> Load AYAB Firmware.

## Development Environment

### Compiling the firmware

To set up a working development environment follow these steps:

 1. Clone the repository and update all submodules.

    Ubuntu (>= 22.04):
    ```bash
    sudo apt install -y git
    git clone --recurse-submodules https://github.com/AllYarnsAreBeautiful/ayab-firmware.git ayab
    ```
    
    > **_NOTE:_**  If you checkout a non master branch you need to update submodules again
    ```bash
    git submodule update --init --recursive
    ```
    
 2. The AYAB firmware uses [PlatformIO](https://platform.io/) to build the binaries.
    Please [download the PlatformIO plugin](https://platformio.org/install/integration) for your favorite IDE, i.e. VSCode.
    Then, open the ayab-firmware project and hit Build and/or Upload to compile and upload to hardware.

### Building for the AYAB-ESP32-P4 board

The environment `ayab-esp32p4` is for the AYAB-ESP32-P4 board with a Waveshare ESP32-P4-WIFI6-DB module (chip revision 3.1 or later). It has not been tested on hardware yet. Connect the USB-C port of the module and run:

```bash
platformio run --environment ayab-esp32p4 --target upload
```

Unplug other boards before this. PlatformIO takes the first serial port that it finds.

The first build downloads several gigabytes of tools.

The folder [docs/](docs/README.md) has a user guide, and describes the architecture, the pattern files, the serial protocol and the tests.

#### Display

A Waveshare 8.8-DSI-TOUCH-A display is optional. Connect it to the DSI socket and the 5V supply of the module. It shows what to do next, the current row, the selected needles and the position of the carriage. The hardware test and the stored patterns can be used with the touch screen when the computer is not knitting.

The screenshots are from the tests, with invented data.

![Start screen](doc/display/idle.png)

![Move the carriage to start](doc/display/find_carriage.png)

![Knitting a pattern](doc/display/knitting.png)

![Finished](doc/display/finished.png)

![Hardware test](doc/display/test.png)

If the picture is upside down, change `UI_ROTATION` in `src/ayab/display/ui.h`.

##### Stored patterns

The board can also knit patterns without the computer. Tap *Patterns* on the display.

![Ready-made patterns](doc/display/patterns.png)

![Settings for knitting a pattern](doc/display/pattern.png)

- There are ready-made patterns for two colors, tuck and slip. They cannot be changed, but *Edit* and *Save* create a copy.
- Own patterns can have up to 200 stitches and 1000 rows. The dark stitches in the editor are repeats, so that you can see how the edges fit together. The first row is at the bottom.
- A warning is shown for long floats, and for needles that tuck or slip in too many rows.
- The preview beside the settings shows what is going to be selected on the needle bed. *Image: purl side* is the same as the normal setting of the AYAB app, *Image: knit side* mirrors the pattern.
- After *Stop*, the pattern can be continued with the same row. If the power fails, enter the row at *Start at row*.
- While a stored pattern is being knitted, the board refuses requests from the computer.
- The patterns are saved in the flash memory, as images in the PBM format.

##### Preview of the knitted piece

*Show knitted* shows how a pattern looks after knitting, with the needles and rows from the settings.

![Preview of a two-color pattern](doc/display/preview.png)

![Preview of a tuck pattern](doc/display/preview_tuck.png)

![Preview of a slip pattern](doc/display/preview_slip.png)

- Two-color patterns are shown from the knit side. The purl side faces you while you are knitting, so the preview is mirrored compared to the needles. Letters have to be readable here, otherwise change *Image: purl side* to *Image: knit side*.
- Tuck and slip patterns are shown from the purl side, where the texture is. This is an approximation: held stitches are drawn longer, and pull the rows around them together. The real fabric also changes its size, tuck patterns become wider and shorter.
- Choose the colors of the yarns at the right. Yarn A is the background and yarn B the pattern. They are only used for the preview.
- Move the piece with a finger, and use *Zoom* to see more or less of it.
- The stitches have the usual proportions of plain knitting, 5 stitches are as wide as 7 rows are high. The real proportions depend on the yarn and the tension.

##### Patterns on an SD card

Tap *SD card* to use images on a card in the microSD slot of the module.

![Patterns on an SD card](doc/display/sd_card.png)

- The card needs the FAT32 format. Cards with 64 GB or more are usually sold with exFAT, which cannot be read.
- Save the patterns as PNG images with one pixel for each stitch, and up to 200 x 1000 pixels. Images with 16 bits per color cannot be used. Binary PBM images are possible, too.
- The dark color becomes the drawn stitches, which are bright on the display. The light one or transparent pixels are the background. Use only two colors. *Invert* in the editor swaps them.
- Up to 100 patterns are shown for each folder.
- The patterns can be knitted directly from the card. *Save* copies them to the board, so that they are available without the card.
- The card can be removed as soon as all patterns are shown. The board never writes to it.

##### Editor

The editor shows a part of the pattern, the orange frame marks its position. *Zoom* shows more stitches at once.

![Editor](doc/display/editor.png)

![Editor, zoomed out](doc/display/editor_zoom.png)

![Name of a pattern](doc/display/editor_name.png)

##### Two colors with the ribber

With *With ribber*, a two-color pattern is knitted as double bed jacquard, like *Ribber: Classic* with two colors in the AYAB app. There are no floats, because the ribber knits the yarn that is not needed in the front. The firmware does not control the ribber or the color changer, for example KR-830, KR-850 and KRC-830.

![Settings with the ribber](doc/display/pattern_ribber.png)

![The yarn has to be changed](doc/display/ribber_change.png)

![Knitting with the ribber](doc/display/ribber_knitting.png)

- Yarn A knits the empty stitches of the pattern, yarn B the drawn ones.
- Each row needs two passes of the carriage. The yarn is changed after every second pass, always at the left side, where the color changer is. The display shows which yarn is needed.
- Start with the carriage at the left side. If you stop at the right side, continue there: the row has still to get its second color.
- Settings of the carriages: KC and both part buttons on the main carriage, lili on the ribber carriage. The ribber needs an even number of needles. See [Double Bed Jacquard](https://manual.ayab-knitting.com/0.95/how_to_knit/dbj_2-color/) in the AYAB manual.

Patterns with more than two colors still need the computer.

##### Tests

The screens can be tested without the hardware. This saves an image of each one in the current directory:

```bash
cmake -S test -B build_display -DDISPLAY_TESTS=ON
cmake --build build_display --target ayab_test_display_ui
build_display/ayab_test_display_ui
```

### Enabling stack overflow detection

You can build a version of the firmware that will try to detect memory corruption due to stack overflow as soon as it happens.

 1. Open the `platformio.ini` file and uncomment the line that contains `-DENABLE_STACK_CANARY=1`

 2. Build and upload the firmware to your Arduino board

 3. Use the firmware as you would normally. If at any point the firmware stops responding to the AYAB desktop application, and you see the yellow LED flashing repeatedly, congratulations: you have hit a stack overflow condition. Please open an issue in this repository describing what you were doing when the problem occurred.

### Unit tests and code analysis

 1. Install the [Arduino.mk](https://github.com/sudar/Arduino-Makefile) package and setup environment variables.
    This is required to run the unit tests.

    Ubuntu:
    ```bash
    sudo apt install -y arduino-mk cmake
    export ARDMK_DIR=/usr/share/arduino
    ```

    MacOS:
    ```bash
    brew tap sudar/arduino-mk
    brew install arduino-mk
    ```
 Running `./test/test.sh` should work now.


 2. Install `clang-format`, `gcovr`, and update `gcc` to version 9.

    Ubuntu:
    ```bash
    sudo apt install -y clang-format gcovr \
                        gcc-9 g++-9 cpp-9 gcc-9-base gcc-10-base \
                        libgcc-9-dev libstdc++-9-dev
    ```

    MacOS:
    ```bash
    brew install clang-format gcovr gcc
    ```

 3. Install [pre-commit](https://pre-commit.com/) and use it to install git hooks.

    Ubuntu:
    ```bash
    sudo apt install -y pre-commit
    pre-commit install
    ```

    MacOS:
    ```bash
    pip3 install --user pre-commit
    pre-commit install
    ```

 4. Optionally create a pre-push hook:

    ```bash
    cat << SNIPPET >> .git/hooks/pre-push
    #!/bin/bash
    set -e
    pio run
    ./test/test.sh -c
    SNIPPET
    chmod +x .git/hooks/pre-push
    ```
## CI/CD on GitHub

### Triggering a new build

A new build is triggered when a new tag is created, either starting with

* v (i.e. v1.0.0), or
* test (i.e. test230517)

Convention for the test-tag is to suffix the current date in the YYMMdd format. If there is already an existing test build for a single day, attach a letter.
The test tags and releases will be manually removed from time for a better overview.

The tag can be pushed from your local environment, or via the ["Draft a new Release"](https://github.com/AllYarnsAreBeautiful/ayab-desktop/releases/new) button on the GitHub website.
