# SPDX-License-Identifier: Apache-2.0
# Same overlap suppression as Nordic's own nRF52840 boards.
list(APPEND EXTRA_DTC_FLAGS "-Wno-unique_unit_address_if_enabled")
