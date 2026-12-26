# PlatformIO would write to the first serial port that it finds, which can be
# another device. So the port has to be given for this test.
import sys

from SCons.Script import COMMAND_LINE_TARGETS

Import("env")

WRITING = {"upload", "uploadfs", "erase", "erase_upload", "uploadfsota", "bootloader"}
if WRITING & {str(target) for target in COMMAND_LINE_TARGETS} and not env.subst("$UPLOAD_PORT"):
    sys.exit("Nothing was written. Name the serial port of the module: --upload-port /dev/serial/by-id/...")
