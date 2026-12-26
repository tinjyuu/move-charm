#!/bin/sh
set -eu
cd "$(dirname "$0")"
board='esp32:esp32:esp32p4:ChipVariant=postv3,PSRAM=enabled,USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB'
exec "${ARDUINO_CLI:-arduino-cli}" compile --fqbn "$board" "$@" MoveCharm
