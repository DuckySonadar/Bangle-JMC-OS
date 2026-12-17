#!/bin/sh
# Build Raspberry Pi's debugprobe (CMSIS-DAP) firmware for an Adafruit KB2040.
#
#   tools/debugprobe-kb2040/build.sh [work-directory]
#
# Needs git, cmake, python3, a host C/C++ compiler and the Arm GNU toolchain
# (arm-none-eabi-gcc). The result is
# <work-directory>/build/debugprobe_on_adafruit_kb2040.uf2.
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
WORK=${1:-"$PWD/debugprobe-kb2040-work"}

# Pinned so the build is repeatable.
DEBUGPROBE_REV=262f9625d75a2bad8d76cc228ee5e21ca3a64d3a
PICO_SDK_TAG=2.3.1

mkdir -p "$WORK"
cd "$WORK"

if [ ! -d pico-sdk ]; then
	git clone --depth 1 --branch "$PICO_SDK_TAG" \
		https://github.com/raspberrypi/pico-sdk.git pico-sdk
	git -C pico-sdk submodule update --init --depth 1 lib/tinyusb
fi

if [ ! -d debugprobe ]; then
	git clone https://github.com/raspberrypi/debugprobe.git debugprobe
	git -C debugprobe checkout -q "$DEBUGPROBE_REV"
	git -C debugprobe submodule update --init --depth 1 freertos
fi

cp "$HERE/board_kb2040_config.h" debugprobe/include/
if ! grep -q ADAFRUIT_KB2040 debugprobe/include/board_config.h; then
	git -C debugprobe apply "$HERE/board_config.patch"
fi

cmake -S debugprobe -B build \
	-DPICO_SDK_PATH="$WORK/pico-sdk" \
	-DPICO_BOARD=adafruit_kb2040
cmake --build build --parallel

ls -l build/debugprobe_on_adafruit_kb2040.uf2
