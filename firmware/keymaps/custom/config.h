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

/* Non-hires (macOS) scroll tuning at exact 1:1 Windows notch-per-motion parity.
 * Windows and Linux continue using native 1/120 hi-res scroll.
 * - Knobs: Windows vertical is delta/4/120 = 12 notches/rev (480 counts/notch);
 *   horizontal is delta/2/120 = 24 notches/rev (240 counts/notch).
 * - Drag scroll: Windows uses 0.3 (V) and 1.0 (H) divided by 120x hi-res
 *   => exact discrete parity is 36.0 (V) and 120.0 (H).
 */
#define WHEEL_LOWRES_VERT_TICK_SIZE 480
#define WHEEL_LOWRES_HORIZ_TICK_SIZE 240
#define DRAGSCROLL_LOWRES_DIVISOR_V 36.0f
#define DRAGSCROLL_LOWRES_DIVISOR_H 120.0f

/* Reserve VIA custom EEPROM config space:
 *   offset 0..19  (20 bytes): drashna/pointing_device_accel (Maccel)
 *   offset 20..27 (8 bytes):  per-layer custom rotary wheel step angles (Layer 0..7)
 */
#define VIA_EEPROM_CUSTOM_CONFIG_ERROR_OVERRIDE
#define APLUS_VIA_CUSTOM_CONFIG_OFFSET 20
#define VIA_EEPROM_CUSTOM_CONFIG_SIZE (APLUS_VIA_CUSTOM_CONFIG_OFFSET + DYNAMIC_KEYMAP_LAYER_COUNT)

/* Custom rotary wheel key trigger step per layer (virtual Row 2 slots in VIA).
 * TMAG5273 full revolution is 5760 counts (exact 16 counts per degree).
 * Tunable live per layer in VIA under "Scroll wheels" -> "Per-layer trigger step angle (15° – 120°)".
 */
#define WHEEL_CUSTOM_KEY_STEP_DEG_MIN 15
#define WHEEL_CUSTOM_KEY_STEP_DEG_MAX 120
#define WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT 45
