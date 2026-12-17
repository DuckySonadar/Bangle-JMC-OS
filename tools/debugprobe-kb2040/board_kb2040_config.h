/*
 * SPDX-License-Identifier: MIT
 *
 * Based on include/board_pico_config.h from Raspberry Pi's debugprobe,
 * Copyright (c) 2023 Raspberry Pi (Trading) Ltd. MIT License: see
 * LICENSE.debugprobe in this folder.
 *
 * debugprobe pin set-up for an Adafruit KB2040, for programming a Bangle.js 2
 * over SWD. Copied into debugprobe's include/ by build.sh.
 *
 * SWD stays on GPIO2 and GPIO3, the same GPIOs as debugprobe's own Pico
 * build. The KB2040 labels them D2 and D3.
 *
 * Left out compared with the Pico build:
 * - The target reset pin. The Bangle.js 2 has no reset contact, and the Pico
 *   build's choice (GPIO1) is also the RX pin of debugprobe's debug UART.
 * - The USB LED. The KB2040 has no plain LED on a GPIO, only a NeoPixel.
 *
 * The KB2040's longer crystal start-up delay comes from the Pico SDK's
 * adafruit_kb2040 board file, selected with -DPICO_BOARD=adafruit_kb2040.
 */

#ifndef BOARD_KB2040_CONFIG_H_
#define BOARD_KB2040_CONFIG_H_

#define PROBE_IO_RAW
#define PROBE_CDC_UART

/* PIO config */
#define PROBE_SM 0
#define PROBE_PIN_OFFSET 2
#define PROBE_PIN_SWCLK (PROBE_PIN_OFFSET + 0) /* GPIO2, labelled D2 */
#define PROBE_PIN_SWDIO (PROBE_PIN_OFFSET + 1) /* GPIO3, labelled D3 */

/*
 * USB serial bridge, as on the Pico build: uart1 on GPIO4 (D4, TX) and GPIO5
 * (D5, RX). uart0 on GPIO0/GPIO1 (the pins labelled TX and RX) carries
 * debugprobe's own debug messages.
 */
#define PROBE_UART_TX 4
#define PROBE_UART_RX 5
#define PROBE_UART_INTERFACE uart1
#define PROBE_UART_BAUDRATE 115200

#define PROBE_PRODUCT_STRING "Debugprobe on KB2040 (CMSIS-DAP)"

#endif
