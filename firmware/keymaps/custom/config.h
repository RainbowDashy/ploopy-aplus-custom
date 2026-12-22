/* Copyright 2020 Christopher Courtney, aka Drashna Jael're (@drashna) <drashna@live.com>
 * Copyright 2019 Sunjun Kim
 * Copyright 2020 Ploopy Corporation
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#define DYNAMIC_KEYMAP_LAYER_COUNT 8

/* Custom DPI tiers (default: 2000 DPI). */
#define PLOOPY_DPI_OPTIONS { 800, 1600, 2000 }
#define PLOOPY_DPI_OPTION_COUNT 3
#define PLOOPY_DPI_DEFAULT 2

/* Default Maccel (drashna/pointing_device_accel) curve parameters.
 * These are also tunable live in VIA under the "Mouse acceleration" menu.
 * Preview the curve interactively at: https://www.desmos.com/calculator/k9vr0y2gev
 */
#define POINTING_DEVICE_ACCEL_TAKEOFF 2.0
#define POINTING_DEVICE_ACCEL_GROWTH_RATE 0.25
#define POINTING_DEVICE_ACCEL_OFFSET 2.2
#define POINTING_DEVICE_ACCEL_LIMIT 0.2

/* Continuous stepping gesture settings for Gesture Layer (Layer 3).
 * Step distance scales with active DPI: threshold = current_dpi / divisor
 * - Regular gestures (divisor 4): 0.25 in ≈ 6.35 mm per trigger (200/400/500 counts at 800/1600/2000 DPI).
 * - Mechanical step scroll (divisor 6): ~0.17 in ≈ 4.2 mm per notch (133/266/333 counts at 800/1600/2000 DPI).
 * Idle reset clears leftover partial motion after brief pauses so stray movement won't skew the next flick.
 */
#define GESTURE_STEP_DPI_DIVISOR 4
#define GESTURE_SCROLL_STEP_DPI_DIVISOR 6
#define GESTURE_IDLE_RESET_MS 200
