# SPDX-License-Identifier: Apache-2.0
#
# Normal installs go over Bluetooth through the Espruino DFU bootloader (see
# docs/FLASHING.md). These runners are only for people who have opened the
# watch and wired up the SWD pads.
board_runner_args(jlink "--device=nRF52840_xxAA" "--speed=4000")
board_runner_args(pyocd "--target=nrf52840" "--frequency=4000000")
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
include(${ZEPHYR_BASE}/boards/common/pyocd.board.cmake)
