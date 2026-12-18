# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(jmc_os)

# Stamp the build with the git revision for the splash and system screens.
execute_process(
  COMMAND git describe --always --dirty --abbrev=7
  WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
  OUTPUT_VARIABLE JMC_BUILD
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET)
if(NOT JMC_BUILD)
  set(JMC_BUILD "dev")
endif()
target_compile_definitions(app PRIVATE JMC_BUILD="${JMC_BUILD}")

target_include_directories(app PRIVATE src src/ui)
target_sources(app PRIVATE
  src/main.c
  src/early_init.c
  src/wdog.c
  src/lcd.c
  src/hw.c
  src/power.c
  src/store.c
  src/clock.c
  src/ble.c
  src/ancs.c
  src/inbox.c
  src/rules.c
  src/ui/gfx.c
  src/ui/fonts.c
  src/ui/caltime.c
  src/ui/screens.c
)
