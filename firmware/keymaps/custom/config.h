/* Copyright 2020 Christopher Courtney, aka Drashna Jael're (@drashna) <drashna@live.com>
 * Copyright 2019 Sunjun Kim
 * Copyright 2020 Ploopy Corporation
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#define DYNAMIC_KEYMAP_LAYER_COUNT 8

/* Reserve EEPROM space for Maccel VIA custom config (pointing_device_accel_config_t = 20 bytes) */
#ifndef VIA_EEPROM_CUSTOM_CONFIG_SIZE
#    define VIA_EEPROM_CUSTOM_CONFIG_SIZE 20
#endif

/* Default Maccel (drashna/pointing_device_accel) curve parameters.
 * These are also tunable live in VIA under the "Mouse acceleration" menu.
 * Preview the curve interactively at: https://www.desmos.com/calculator/k9vr0y2gev
 */
#define POINTING_DEVICE_ACCEL_TAKEOFF 2.0
#define POINTING_DEVICE_ACCEL_GROWTH_RATE 0.25
#define POINTING_DEVICE_ACCEL_OFFSET 2.2
#define POINTING_DEVICE_ACCEL_LIMIT 0.2
