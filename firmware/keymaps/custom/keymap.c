/* Copyright 2023 Colin Lam (Ploopy Corporation)
 * Copyright 2020 Christopher Courtney, aka Drashna Jael're  (@drashna) <drashna@live.com>
 * Copyright 2019 Sunjun Kim
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include QMK_KEYBOARD_H

#include <math.h>
#include "rgblight.h"
#include "printf.h"

#include "../../../common/tmag5273wheel.h"
#include "pointing_device_accel.h"
#include "pointing_device_gestures.h"
#include "nvm_eeconfig.h"
#ifdef DYNAMIC_KEYMAP_ENABLE
#    include "dynamic_keymap.h"
#endif
#ifdef VIA_ENABLE
#    include "via.h"
#endif

/* State variables for wheels. */
uint16_t leftwheel_deadzone_center = 0;
uint16_t rightwheel_deadzone_center = 0;

uint16_t leftwheel_current_position = 0;
uint16_t rightwheel_current_position = 0;
uint32_t last_scroll_time = 0;

/* Layer lighting, used to blink when making gestures. */
const rgblight_segment_t PROGMEM righty_nav_layer_colour[] =        RGBLIGHT_LAYER_SEGMENTS( {0, 2, HSV_NAVBLUE} );
const rgblight_segment_t PROGMEM lefty_nav_layer_colour[] =         RGBLIGHT_LAYER_SEGMENTS( {0, 2, HSV_NAVGREEN} );
const rgblight_segment_t PROGMEM control_layer_colour[] =           RGBLIGHT_LAYER_SEGMENTS( {0, 2, HSV_RED} );
const rgblight_segment_t PROGMEM gesture_layer_colour[] =           RGBLIGHT_LAYER_SEGMENTS( {0, 2, HSV_GESTUREYELLOW} );
const rgblight_segment_t PROGMEM custom_layer_colour[] =            RGBLIGHT_LAYER_SEGMENTS( {0, 2, HSV_CYAN} );
const rgblight_segment_t PROGMEM option_changed_layer_colour[] =    RGBLIGHT_LAYER_SEGMENTS( {0, 2, HSV_OPTIONCHANGED} );

/* Lighting layer definitions. Later layers take precedence, so these
   are defined in the order that they will be displayed in. */
const rgblight_segment_t* const PROGMEM my_rgb_layers[] = RGBLIGHT_LAYERS_LIST(
    righty_nav_layer_colour,
    lefty_nav_layer_colour,
    control_layer_colour,
    gesture_layer_colour,
    custom_layer_colour,
    option_changed_layer_colour
);

/* Colour layer names. */
enum {
    RIGHTY_NAV_LAYER_COLOUR = 0,
    LEFTY_NAV_LAYER_COLOUR,
    CONTROL_LAYER_COLOUR,
    GESTURE_LAYER_COLOUR,
    CUSTOM_LAYER_COLOUR,
    OPTION_CHANGED_LAYER_COLOUR
};

 /* EEPROM memory for the various persistent states that the A+ can have. 
    See eeconfig_init_user() for default values and meanings. */
#define USER_CONFIG_VERSION 3

typedef union {
  uint32_t raw;
  struct {
    bool    left_handed :1;
    bool    horizontal_scroll_arrows :1;
    bool    vertical_scroll_arrows :1;
    bool    drag_scroll_mode :1;
    bool    wheel_key_blink :1;
    uint8_t _reserved :3;
    uint8_t led_brightness :8;
    uint8_t config_version :8;
    uint8_t wheel_key_step_deg :8; // Legacy v2 global step angle (migrated to per-layer storage in v3).
  };
} user_config_t;
_Static_assert(sizeof(user_config_t) == sizeof(uint32_t), "user_config_t must fit in 32-bit eeconfig_user");

user_config_t user_config;

/* Per-layer custom rotary wheel step angle (degrees, 15..120), stored in VIA custom EEPROM
 * right after pointing_device_accel_config_t (offset APLUS_VIA_CUSTOM_CONFIG_OFFSET). */
static uint8_t wheel_layer_step_deg[DYNAMIC_KEYMAP_LAYER_COUNT];
#ifdef VIA_ENABLE
_Static_assert(sizeof(g_pointing_device_accel_config) <= APLUS_VIA_CUSTOM_CONFIG_OFFSET,
               "pointing_device_accel_config_t overlaps A+ per-layer wheel config");
_Static_assert(APLUS_VIA_CUSTOM_CONFIG_OFFSET + sizeof(wheel_layer_step_deg) <= VIA_EEPROM_CUSTOM_CONFIG_SIZE,
               "A+ per-layer wheel config exceeds VIA_EEPROM_CUSTOM_CONFIG_SIZE");
#endif

/* Add custom keycodes in QK_KB range (CUSTOM(2)..CUSTOM(24)) so VIA displays
 * clean human-readable names instead of CUSTOM(64)..CUSTOM(71). */
enum my_keycodes {
  PKC_TGL_MIRROR = QK_KB_2,
  PKC_TGL_VERT_SCRL,
  PKC_TGL_HORIZ_SCRL,
  PKC_TGL_DRAG_SCRL,
  PKC_GESTURE,
  PKC_DRAG_SCROLL,
  PKC_ADJUST_LED_BRIGHTNESS,
  PKC_BLINKY_DPI_CONFIG,
  PKC_TOGGLE_ACCEL,
  PKC_STEP_SCROLL_UP,
  PKC_STEP_SCROLL_DOWN,
  PKC_STEP_SCROLL_LEFT,
  PKC_STEP_SCROLL_RIGHT,
  PKC_DESKTOP_PREV,
  PKC_DESKTOP_NEXT,
  PKC_TAB_PREV,
  PKC_TAB_NEXT,
  PKC_CLOSE_TAB,
  PKC_UNDO,
  PKC_REDO,
  PKC_ZOOM_OUT,
  PKC_ZOOM_IN,
  PKC_ZOOM_RESET
};

/* Provided by drashna/pointing_device_accel module */
extern void eeconfig_init_pointing_device(void);
#ifdef POINTING_DEVICE_ACCEL_VIA_ENABLE
extern void via_custom_value_command_accel(uint8_t *data, uint8_t length);
#endif

/* Layer names. */
enum {
    LAYER_NAV_RIGHT_HANDED = 0,
    LAYER_NAV_LEFT_HANDED,
    LAYER_CONTROL,
    LAYER_GESTURE,
    LAYER_DRAG_SCROLL
};

/* State variables for continuous fixed-distance gestures on Gesture Layers. */
static int32_t  gesture_accum_x        = 0;
static int32_t  gesture_accum_y        = 0;
static uint32_t gesture_last_move_time = 0;

/* Accumulators for custom rotary wheel key bindings (virtual Row 2). */
static int16_t leftwheel_custom_key_tick  = 0;
static int16_t rightwheel_custom_key_tick = 0;

/* Pending discrete 1-notch mechanical scroll ticks flushed into mouse_report. */
static int16_t pending_step_scroll_v = 0;
static int16_t pending_step_scroll_h = 0;

/* OS-aware Drag Scroll state (replaces upstream ploopyco.c drag scroll so macOS
 * scales down from 1/120 hi-res divisors and avoids int8_t wraparound overflow). */
static bool  custom_drag_scroll  = false;
static float drag_scroll_accum_h = 0.0f;
static float drag_scroll_accum_v = 0.0f;

static bool is_hires_scroll_os(void) {
    os_variant_t os = detected_host_os();
    return os == OS_WINDOWS || os == OS_LINUX;
}

static bool is_macos_host(void) {
    os_variant_t os = detected_host_os();
    return os == OS_MACOS || os == OS_IOS;
}

static mouse_hv_report_t clamp_hv(int32_t value) {
    if (value < MOUSE_REPORT_HV_MIN) {
        return MOUSE_REPORT_HV_MIN;
    }
    if (value > MOUSE_REPORT_HV_MAX) {
        return MOUSE_REPORT_HV_MAX;
    }
    return (mouse_hv_report_t)value;
}

static void set_custom_drag_scroll(bool active) {
    if (custom_drag_scroll != active) {
        custom_drag_scroll  = active;
        drag_scroll_accum_h = 0.0f;
        drag_scroll_accum_v = 0.0f;
    }
    is_drag_scroll = false;
}

static int16_t get_step_scroll_delta(void) {
    if (is_hires_scroll_os()) {
#ifdef POINTING_DEVICE_HIRES_SCROLL_MULTIPLIER
        return POINTING_DEVICE_HIRES_SCROLL_MULTIPLIER;
#else
        return 120;
#endif
    }
    return 1;
}

static void tap_desktop_switch(bool next) {
    uint16_t dir_key = next ? KC_RIGHT : KC_LEFT;
    if (detected_host_os() == OS_WINDOWS) {
        tap_code16(LCG(dir_key));
    } else if (detected_host_os() == OS_LINUX) {
        tap_code16(LCA(dir_key));
    } else {
        tap_code16(LCTL(dir_key));
    }
}

static bool is_step_scroll_keycode(uint16_t kc) {
    return kc == PKC_STEP_SCROLL_UP || kc == PKC_STEP_SCROLL_DOWN ||
           kc == PKC_STEP_SCROLL_LEFT || kc == PKC_STEP_SCROLL_RIGHT;
}

static bool keycode_has_own_led_feedback(uint16_t kc) {
    return kc == PKC_TOGGLE_ACCEL || kc == PKC_BLINKY_DPI_CONFIG ||
           kc == PKC_TGL_MIRROR || kc == PKC_TGL_VERT_SCRL ||
           kc == PKC_TGL_HORIZ_SCRL || kc == PKC_TGL_DRAG_SCRL;
}

/* Virtual Row 1 stores the 3x3 gesture compass for each layer (col == direction 0..7):
 *   0: E (->), 1: SE, 2: S (v), 3: SW, 4: W (<-), 5: NW, 6: N (^), 7: NE */
static uint16_t gesture_get_keycode(uint8_t layer, uint8_t direction) {
    if (direction >= 8 || layer >= DYNAMIC_KEYMAP_LAYER_COUNT) {
        return KC_NO;
    }
#ifdef DYNAMIC_KEYMAP_ENABLE
    return dynamic_keymap_get_keycode(layer, 1, direction);
#else
    return KC_NO;
#endif
}

/* Layer 3 (LAYER_GESTURE) is always a gesture layer; Layer 4 (LAYER_DRAG_SCROLL)
 * is dedicated to Drag Scroll; Layers 5..7 act as independent gesture layers
 * whenever at least one direction is assigned in their 3x3 compass. */
static bool is_gesture_layer_active(uint8_t layer) {
    if (layer == LAYER_GESTURE) {
        return true;
    }
    if (layer > LAYER_DRAG_SCROLL) {
        for (uint8_t dir = 0; dir < 8; dir++) {
            uint16_t kc = gesture_get_keycode(layer, dir);
            if (kc != KC_NO && kc != KC_TRNS) {
                return true;
            }
        }
    }
    return false;
}

/* Synchronize LAYER_DRAG_SCROLL (Layer 4) and Drag Scroll state together.
 * Also supports activating Layer 4 directly via VIA MO(4) / TG(4) / LT(4, ...). */
static void set_drag_scroll_active(bool active) {
    if (active) {
        if (is_gesture_layer_active(get_highest_layer(layer_state))) {
            /* Exit active gesture layer and enter Drag Scroll layer atomically. */
            layer_state_set((layer_state & ~((layer_state_t)0xF8)) | ((layer_state_t)1 << LAYER_DRAG_SCROLL));
        } else {
            layer_on(LAYER_DRAG_SCROLL);
        }
    } else {
        layer_off(LAYER_DRAG_SCROLL);
    }
    set_custom_drag_scroll(active);
}

/* Virtual Row 2 stores per-layer rotary wheel turn actions (col 0..3):
 *   0: Left Wheel CCW, 1: Left Wheel CW,
 *   2: Right Wheel CCW, 3: Right Wheel CW.
 * KC_TRNS inherits both keycode and step angle from its source layer via QMK's
 * layer stack; KC_NO falls back to native smooth scrolling. */
static uint16_t wheel_resolve_binding(uint8_t col, uint8_t* out_layer) {
    if (col >= 4) {
        if (out_layer) {
            *out_layer = 0;
        }
        return KC_NO;
    }
#ifdef DYNAMIC_KEYMAP_ENABLE
    uint8_t layer = layer_switch_get_layer((keypos_t){.row = 2, .col = col});
    if (out_layer) {
        *out_layer = layer;
    }
    return dynamic_keymap_get_keycode(layer, 2, col);
#else
    if (out_layer) {
        *out_layer = 0;
    }
    return KC_NO;
#endif
}

static uint8_t clamp_wheel_step_deg(uint8_t deg) {
    if (deg < WHEEL_CUSTOM_KEY_STEP_DEG_MIN) {
        return WHEEL_CUSTOM_KEY_STEP_DEG_MIN;
    }
    if (deg > WHEEL_CUSTOM_KEY_STEP_DEG_MAX) {
        return WHEEL_CUSTOM_KEY_STEP_DEG_MAX;
    }
    return deg;
}

static void wheel_layer_steps_save(void) {
#ifdef VIA_ENABLE
    via_update_custom_config(wheel_layer_step_deg, APLUS_VIA_CUSTOM_CONFIG_OFFSET, sizeof(wheel_layer_step_deg));
#endif
}

static void wheel_layer_steps_fill_and_save(uint8_t deg) {
    deg = clamp_wheel_step_deg(deg);
    for (uint8_t layer = 0; layer < DYNAMIC_KEYMAP_LAYER_COUNT; layer++) {
        wheel_layer_step_deg[layer] = deg;
    }
    wheel_layer_steps_save();
}

static void wheel_layer_steps_load(void) {
#ifdef VIA_ENABLE
    via_read_custom_config(wheel_layer_step_deg, APLUS_VIA_CUSTOM_CONFIG_OFFSET, sizeof(wheel_layer_step_deg));
#endif
    bool dirty = false;
    for (uint8_t layer = 0; layer < DYNAMIC_KEYMAP_LAYER_COUNT; layer++) {
        if (wheel_layer_step_deg[layer] < WHEEL_CUSTOM_KEY_STEP_DEG_MIN ||
            wheel_layer_step_deg[layer] > WHEEL_CUSTOM_KEY_STEP_DEG_MAX) {
            wheel_layer_step_deg[layer] = WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT;
            dirty                       = true;
        }
    }
    if (dirty) {
        wheel_layer_steps_save();
    }
}

static int16_t get_wheel_custom_key_tick_size(uint8_t layer) {
    uint8_t deg = WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT;
    if (layer < DYNAMIC_KEYMAP_LAYER_COUNT) {
        deg = wheel_layer_step_deg[layer];
    }
    if (deg < WHEEL_CUSTOM_KEY_STEP_DEG_MIN || deg > WHEEL_CUSTOM_KEY_STEP_DEG_MAX) {
        deg = WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT;
    }
    /* TMAG5273_MAX_SENSOR_VALUE (5760) / 360 == 16 counts per degree. */
    return (int16_t)deg * (TMAG5273_MAX_SENSOR_VALUE / 360);
}

static void wheel_trigger_keycode(uint8_t col, uint16_t kc) {
    if (kc == KC_NO || kc == KC_TRNS) {
        return;
    }

    if (IS_MOUSEKEY_BUTTON(kc)) {
        report_mouse_t clean = pointing_device_get_report();
        clean.x              = 0;
        clean.y              = 0;
        pointing_device_set_report(clean);
    }

    action_exec(MAKE_KEYEVENT(2, col, true));
    if (kc == KC_CAPS_LOCK) {
        wait_ms(TAP_HOLD_CAPS_DELAY);
    }
    action_exec(MAKE_KEYEVENT(2, col, false));

    if (user_config.wheel_key_blink && !keycode_has_own_led_feedback(kc)) {
        rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT / 2);
    }
}

#ifdef VIA_ENABLE
enum via_aplus_custom_channel {
    id_aplus_custom_channel = 25,
};

enum via_aplus_custom_ids {
    id_aplus_wheel_blink           = 2,
    id_aplus_wheel_step_layer_base = 10, // 10..17 => Layer 0..7
};

/* Override weak via_custom_value_command_kb() from pointing_device_accel_via.c so
 * VIA channel 25 controls per-layer custom wheel sensitivity while channel 24 keeps Maccel. */
void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    uint8_t *command_id     = &(data[0]);
    uint8_t *channel_id     = &(data[1]);
    uint8_t *value_and_data = &(data[2]);

    if (*channel_id == id_aplus_custom_channel) {
        uint8_t *value_id   = &(value_and_data[0]);
        uint8_t *value_data = &(value_and_data[1]);

        switch (*command_id) {
            case id_custom_set_value:
                if (*value_id == id_aplus_wheel_blink) {
                    user_config.wheel_key_blink = (value_data[0] != 0);
                } else if (*value_id >= id_aplus_wheel_step_layer_base &&
                           *value_id < id_aplus_wheel_step_layer_base + DYNAMIC_KEYMAP_LAYER_COUNT) {
                    uint8_t layer                = *value_id - id_aplus_wheel_step_layer_base;
                    wheel_layer_step_deg[layer]  = clamp_wheel_step_deg(value_data[0]);
                    leftwheel_custom_key_tick    = 0;
                    rightwheel_custom_key_tick   = 0;
                } else {
                    *command_id = id_unhandled;
                }
                break;
            case id_custom_get_value:
                if (*value_id == id_aplus_wheel_blink) {
                    value_data[0] = user_config.wheel_key_blink ? 1 : 0;
                } else if (*value_id >= id_aplus_wheel_step_layer_base &&
                           *value_id < id_aplus_wheel_step_layer_base + DYNAMIC_KEYMAP_LAYER_COUNT) {
                    uint8_t layer = *value_id - id_aplus_wheel_step_layer_base;
                    value_data[0] = wheel_layer_step_deg[layer];
                } else {
                    *command_id = id_unhandled;
                }
                break;
            case id_custom_save:
                eeconfig_update_user(user_config.raw);
                wheel_layer_steps_save();
                break;
            default:
                *command_id = id_unhandled;
                break;
        }
        return;
    }

#    ifdef POINTING_DEVICE_ACCEL_VIA_ENABLE
    via_custom_value_command_accel(data, length);
#    else
    *command_id = id_unhandled;
#    endif
}
#endif

/* Disable pointer acceleration while Drag Scroll or Gesture Layer is active
 * so scrolling and gesture step distances stay linear and predictable. */
bool pointing_device_accel_should_process(void) {
    return !custom_drag_scroll && !is_drag_scroll && !is_gesture_layer_active(get_highest_layer(layer_state));
}

/* Auto-switch between 4-way (90 deg sectors) and 8-way (45 deg sectors) per active layer:
 * if all 4 diagonal compass slots are KC_NO / KC_TRNS, widen N/S/E/W to 90 deg. */
static bool gesture_has_diagonals(uint8_t layer) {
    static const uint8_t diag_dirs[4] = {1, 3, 5, 7};
    for (uint8_t i = 0; i < 4; i++) {
        uint16_t kc = gesture_get_keycode(layer, diag_dirs[i]);
        if (kc != KC_NO && kc != KC_TRNS) {
            return true;
        }
    }
    return false;
}

static uint8_t get_safe_dpi_index(void) {
    return (keyboard_config.dpi_config < PLOOPY_DPI_OPTION_COUNT) ? keyboard_config.dpi_config : PLOOPY_DPI_DEFAULT;
}

/* Override default function in submodule code: dispatch the virtual Row 1 compass key
   through QMK's full action pipeline so basic keys, mod combos, macros, layer keys,
   and all custom keycodes work natively without truncating quantum keycodes. */
void pointing_device_gestures_trigger(uint8_t direction) {
    uint8_t  active_layer = get_highest_layer(layer_state);
    uint16_t kc           = gesture_get_keycode(active_layer, direction);
    if (kc == KC_NO || kc == KC_TRNS) {
        return;
    }

    if (IS_MOUSEKEY_BUTTON(kc)) {
        /* Zero raw sensor x/y in QMK's local_mouse_report before pointing_device_keycode_handler()
         * calls pointing_device_send(), preventing a spurious cursor jump on compass clicks. */
        report_mouse_t clean = pointing_device_get_report();
        clean.x              = 0;
        clean.y              = 0;
        pointing_device_set_report(clean);
    }

    action_exec(MAKE_KEYEVENT(1, direction, true));
    if (kc == KC_CAPS_LOCK) {
        wait_ms(TAP_HOLD_CAPS_DELAY);
    }
    action_exec(MAKE_KEYEVENT(1, direction, false));

    /* Skip generic blink if the triggered keycode already drives its own LED feedback. */
    if (!keycode_has_own_led_feedback(kc)) {
        uint16_t blink_ms = is_step_scroll_keycode(kc) ? (OPTION_CHANGE_BLINK_TIMEOUT / 2) : (OPTION_CHANGE_BLINK_TIMEOUT * 2);
        rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, blink_ms);
    }
}

/* Mouse gestures keymap. Since we cannot use custom keycodes in this array and
   we've overridden the function that uses it, we define this here with
   KC_NO (no action) to prevent a compiler error. See pointing_device_gestures_trigger()
   for what the gestures actually do. */
const uint16_t PROGMEM pointing_device_gestures[NUM_GESTURE_DIRECTIONS] =
    GESTURES_CARDINAL_AND_ORDINAL_DIRECTIONS( KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO );

/* Keymap:
 *   Row 0 = 8 physical buttons
 *   Row 1 = virtual 3x3 gesture compass in VIA:
 *           [NW] [N] [NE]
 *           [W]      [E]
 *           [SW] [S] [SE]
 *   Row 2 = virtual rotary wheel turns in VIA:
 *           [Left CCW] [Left CW]   [Right CCW] [Right CW]
 *           (KC_NO falls back to native smooth scroll; _______ inherits active base layer) */
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    // Base layer with all of the mouse-related stuff for everyday use.
    [LAYER_NAV_RIGHT_HANDED] = LAYOUT_compass(
        MS_BTN4, MS_BTN5, PKC_DRAG_SCROLL, MS_BTN3,
        MS_BTN1, MS_BTN2,
        PKC_GESTURE, TG(LAYER_CONTROL),
        KC_NO, KC_NO, KC_NO,
        KC_NO,        KC_NO,
        KC_NO, KC_NO, KC_NO,
        KC_NO, KC_NO, KC_NO, KC_NO
    ),
    // Mirror-image of right-handed layout for lefties.
    [LAYER_NAV_LEFT_HANDED] = LAYOUT_compass(
        MS_BTN3, PKC_DRAG_SCROLL, MS_BTN4, MS_BTN5,
        MS_BTN2, MS_BTN1,
        TG(LAYER_CONTROL), PKC_GESTURE,
        KC_NO, KC_NO, KC_NO,
        KC_NO,        KC_NO,
        KC_NO, KC_NO, KC_NO,
        KC_NO, KC_NO, KC_NO, KC_NO
    ),
    // Layer for all of the customization options.
    [LAYER_CONTROL] = LAYOUT_compass(
        PKC_BLINKY_DPI_CONFIG, PKC_ADJUST_LED_BRIGHTNESS, PKC_TGL_VERT_SCRL, PKC_TGL_HORIZ_SCRL,
        PKC_TGL_MIRROR, PKC_TGL_DRAG_SCRL,
        TG(LAYER_CONTROL), TG(LAYER_CONTROL),
        KC_NO, KC_NO, KC_NO,
        KC_NO,        KC_NO,
        KC_NO, KC_NO, KC_NO,
        KC_NO, KC_NO, KC_NO, KC_NO
    ),
    // Gesture layer (Layer 3): customizable physical buttons (left) + 3x3 gesture compass (right).
    // Leave all 4 diagonal compass keys as KC_NO or _______ for automatic 4-way mode (90 deg sectors).
    [LAYER_GESTURE] = LAYOUT_compass(
        _______, _______, _______, _______,
        _______, _______,
        _______, _______,
        KC_NO,            PKC_STEP_SCROLL_UP,   KC_NO,
        PKC_DESKTOP_PREV,                       PKC_DESKTOP_NEXT,
        KC_NO,            PKC_STEP_SCROLL_DOWN, KC_NO,
        _______, _______, _______, _______
    ),
    // Drag Scroll layer (Layer 4): activated automatically with DragScl (or directly via MO(4)/TG(4)/LT(4,...)).
    // Customize any physical button or wheel turn here while Drag Scroll is active; _______ passes through base layer.
    [LAYER_DRAG_SCROLL] = LAYOUT_compass(
        _______, _______, _______, _______,
        _______, _______,
        _______, _______,
        KC_NO, KC_NO, KC_NO,
        KC_NO,        KC_NO,
        KC_NO, KC_NO, KC_NO,
        _______, _______, _______, _______
    ),
    [5] = LAYOUT_compass(
        _______, _______, _______, _______, _______, _______, _______, _______,
        KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO,
        _______, _______, _______, _______
    ),
    [6] = LAYOUT_compass(
        _______, _______, _______, _______, _______, _______, _______, _______,
        KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO,
        _______, _______, _______, _______
    ),
    [7] = LAYOUT_compass(
        _______, _______, _______, _______, _______, _______, _______, _______,
        KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO, KC_NO,
        _______, _______, _______, _______
    )
};

/* Called whenever layers are modified. */
layer_state_t layer_state_set_user(layer_state_t state) {
    /* Reset continuous gesture & custom wheel accumulators on layer changes. */
    gesture_accum_x            = 0;
    gesture_accum_y            = 0;
    leftwheel_custom_key_tick  = 0;
    rightwheel_custom_key_tick = 0;

    uint8_t top_layer     = get_highest_layer(state);
    bool    drag_layer_on = layer_state_cmp(state, LAYER_DRAG_SCROLL) && !is_gesture_layer_active(top_layer);
    set_custom_drag_scroll(drag_layer_on);

    /* Keep the underlying base layer's LED color while Layer 4 (Drag Scroll) is active. */
    uint8_t led_layer = top_layer;
    if (led_layer == LAYER_DRAG_SCROLL) {
        led_layer = get_highest_layer(state & ~((layer_state_t)1 << LAYER_DRAG_SCROLL));
    }

    /* Set layer colours. */
    switch (led_layer) {
        case LAYER_NAV_RIGHT_HANDED:
            rgblight_set_layer_state(RIGHTY_NAV_LAYER_COLOUR, true);

            rgblight_set_layer_state(LEFTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(CONTROL_LAYER_COLOUR, false);
            rgblight_set_layer_state(GESTURE_LAYER_COLOUR, false);
            rgblight_set_layer_state(CUSTOM_LAYER_COLOUR, false);

            dprintf("change layer: right-handed nav\n");
            break;
        case LAYER_NAV_LEFT_HANDED:
            rgblight_set_layer_state(LEFTY_NAV_LAYER_COLOUR, true);

            rgblight_set_layer_state(RIGHTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(CONTROL_LAYER_COLOUR, false);
            rgblight_set_layer_state(GESTURE_LAYER_COLOUR, false);
            rgblight_set_layer_state(CUSTOM_LAYER_COLOUR, false);

            dprintf("change layer: left-handed nav\n");
            break;
        case LAYER_CONTROL:
            rgblight_set_layer_state(CONTROL_LAYER_COLOUR, true);

            rgblight_set_layer_state(RIGHTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(LEFTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(GESTURE_LAYER_COLOUR, false);
            rgblight_set_layer_state(CUSTOM_LAYER_COLOUR, false);

            dprintf("change layer: control\n");
            break;
        case LAYER_GESTURE:
            rgblight_set_layer_state(GESTURE_LAYER_COLOUR, true);

            rgblight_set_layer_state(RIGHTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(LEFTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(CONTROL_LAYER_COLOUR, false);
            rgblight_set_layer_state(CUSTOM_LAYER_COLOUR, false);

            dprintf("change layer: gesture\n");
            break;
        default:
            rgblight_set_layer_state(CUSTOM_LAYER_COLOUR, true);

            rgblight_set_layer_state(RIGHTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(LEFTY_NAV_LAYER_COLOUR, false);
            rgblight_set_layer_state(CONTROL_LAYER_COLOUR, false);
            rgblight_set_layer_state(GESTURE_LAYER_COLOUR, false);

            dprintf("change layer: custom layer %d\n", led_layer);
            break;
    }
    return state;
}

/* Set sane defaults when EEPROM is reset. */
void eeconfig_init_user(void) {

    user_config.raw = 0;

    user_config.left_handed = false;                // Right-handed.
    user_config.horizontal_scroll_arrows = false;   // False = Scroll events, True = left/right arrows.
    user_config.vertical_scroll_arrows = false;     // False = Scroll events, True = up/down arrows.
    user_config.drag_scroll_mode = false;           // Hold to activate.
    user_config.wheel_key_blink = true;             // Subtle LED blink on custom wheel key triggers.
    user_config.led_brightness = 4;                 // Brightest mode by default.
    user_config.config_version = USER_CONFIG_VERSION;
    user_config.wheel_key_step_deg = WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT;

    eeconfig_update_user(user_config.raw);
    eeconfig_init_pointing_device();
    wheel_layer_steps_fill_and_save(WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT);
}

void keyboard_pre_init_user(void) {

    /* Sanitize saved DPI index before pointing_device_init_kb() runs:
     * upstream ploopyco.c uses `>` instead of `>=`, which would read dpi_array[3]
     * out-of-bounds or trigger eeconfig_init_kb() (wiping Maccel & user_config)
     * when upgrading from 5-tier DPI (indices 3 or 4) to 3-tier DPI.
     * Use nvm_eeconfig_is_enabled() because eeconfig_is_enabled() also checks
     * VIA's build-date magic (not yet updated by via_init() at pre-init time). */
    if (nvm_eeconfig_is_enabled()) {
        keyboard_config.raw = eeconfig_read_kb();
        if (keyboard_config.dpi_config >= PLOOPY_DPI_OPTION_COUNT) {
            keyboard_config.dpi_config = PLOOPY_DPI_DEFAULT;
            eeconfig_update_kb(keyboard_config.raw);
        }
    }

    /* Set up GPIO for both TMAG sensors. */
    gpio_set_pin_output_push_pull(TMAG5273_D0_PWR_PIN);
    gpio_set_pin_output_push_pull(TMAG5273_D1_PWR_PIN);
    gpio_write_pin_low(TMAG5273_D0_PWR_PIN);
    gpio_write_pin_low(TMAG5273_D1_PWR_PIN);

}

void keyboard_post_init_user(void) {
    /* ============================ Debug Setup ============================ */

    /* If you turn these on, also uncomment CONSOLE_ENABLE = yes in
       post_rules.mk! */
    //debug_enable = true;
    //debug_matrix=true;
    //debug_keyboard=true;
    //debug_mouse=true;

    /* ========================== Scroll Wheel Setup ======================= */

    /* Start up the two wheels. */
    tmag5273_init();

    /* Init TMAG5273 D0 (left wheel) */
    gpio_write_pin_high(TMAG5273_D0_PWR_PIN);
    wait_us(370);  // TMAG tstart_power_up, plus 100us margin
    tmag5273_init_device(TMAG5273_D0_I2C_ADDRESS);
    wait_ms(20);
    leftwheel_current_position = tmag5273_get_angle(TMAG5273_D0_I2C_ADDRESS);
    leftwheel_deadzone_center = leftwheel_current_position;


    /* Init TMAG5273 D1 (right wheel) */
    gpio_write_pin_high(TMAG5273_D1_PWR_PIN);
    wait_us(370);  // TMAG tstart_power_up, plus 100us margin
    tmag5273_init_device(TMAG5273_D1_I2C_ADDRESS);
    wait_ms(20);
    rightwheel_current_position = tmag5273_get_angle(TMAG5273_D1_I2C_ADDRESS);
    rightwheel_deadzone_center = rightwheel_current_position;


    /* =================== Persistent Configuration Setup ================== */

    /* Load up configuration details from the EEPROM. */
    user_config.raw = eeconfig_read_user();

    /* One-time auto-migration to v3 (3x8 matrix + 8-byte per-layer wheel step storage):
     * preserves Maccel settings and prior preferences while rebuilding VIA dynamic keymap
     * storage for the shifted dynamic keymap offset and seeding per-layer step angles. */
    if (user_config.config_version != USER_CONFIG_VERSION) {
        if (user_config.config_version == 0 || user_config.config_version > USER_CONFIG_VERSION) {
            keyboard_config.dpi_config = PLOOPY_DPI_DEFAULT;
            eeconfig_update_kb(keyboard_config.raw);
            pointing_device_set_cpi(dpi_array[keyboard_config.dpi_config]);
        }

        uint8_t seed_deg = WHEEL_CUSTOM_KEY_STEP_DEG_DEFAULT;
        if (user_config.config_version == 2 &&
            user_config.wheel_key_step_deg >= WHEEL_CUSTOM_KEY_STEP_DEG_MIN &&
            user_config.wheel_key_step_deg <= WHEEL_CUSTOM_KEY_STEP_DEG_MAX) {
            seed_deg = user_config.wheel_key_step_deg;
        }
        if (user_config.config_version < 2 || user_config.config_version > USER_CONFIG_VERSION) {
            user_config.wheel_key_blink    = true;
            user_config.wheel_key_step_deg = seed_deg;
        }
        wheel_layer_steps_fill_and_save(seed_deg);

#ifdef DYNAMIC_KEYMAP_ENABLE
        dynamic_keymap_reset();
        dynamic_keymap_macro_reset();
#endif

        user_config.config_version = USER_CONFIG_VERSION;
        eeconfig_update_user(user_config.raw);
    } else {
        wheel_layer_steps_load();
    }

    /* Guard against uninitialized/NaN/Inf/subnormal EEPROM bytes when upgrading from stock firmware. */
    if (!isfinite(g_pointing_device_accel_config.takeoff) ||
        !isfinite(g_pointing_device_accel_config.growth_rate) ||
        !isfinite(g_pointing_device_accel_config.offset) ||
        !isfinite(g_pointing_device_accel_config.limit) ||
        g_pointing_device_accel_config.takeoff < 0.5f ||
        g_pointing_device_accel_config.takeoff > 5.0f ||
        g_pointing_device_accel_config.growth_rate <= 0.0f ||
        g_pointing_device_accel_config.growth_rate > 5.0f ||
        g_pointing_device_accel_config.offset < 0.0f ||
        g_pointing_device_accel_config.offset > 15.0f ||
        g_pointing_device_accel_config.limit < 0.0f ||
        g_pointing_device_accel_config.limit > 1.0f) {
        eeconfig_init_pointing_device();
    }

    /* Set the startup layer based on handed-ness. */
    if( user_config.left_handed ) {
        layer_on(LAYER_NAV_LEFT_HANDED);
    }


    /* ============================ Lighting Setup ========================= */

    /* Enable the LED layers. */
    rgblight_layers = my_rgb_layers;

    /* Enable RGB lighting for layer indicators. */
    rgblight_enable_noeeprom();
    rgblight_mode_noeeprom(RGBLIGHT_MODE_STATIC_LIGHT);

    /* Set an initial colour to establish a baseline brightness for the RGB layers. */
    rgblight_sethsv(0, 0, RGBLIGHT_VAL_STEP * user_config.led_brightness);
}  

bool process_record_user(uint16_t keycode, keyrecord_t* record) {
    switch (keycode) {
        case PKC_TGL_MIRROR:
        case SAFE_RANGE + 0:
            if (record->event.pressed) {
                /* Toggle handed-ness, record new state to EEPROM. */
                user_config.left_handed ^= 1;
                eeconfig_update_user(user_config.raw);

                /* Activate the correct navigation layer and blink the LEDs. */
                if( user_config.left_handed ) {
                    dprintf( "Lefty nav mode.\n");
                    layer_on(LAYER_NAV_LEFT_HANDED);
                    rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT*2);
                }
                else {
                    dprintf( "Righty nav mode.\n");
                    layer_off(LAYER_NAV_LEFT_HANDED);
                    rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 2);
                }
            }
            return true;
        case PKC_TGL_VERT_SCRL:
        case SAFE_RANGE + 1:
            if (record->event.pressed) {
                user_config.vertical_scroll_arrows ^= 1;
                eeconfig_update_user(user_config.raw);

                if( user_config.vertical_scroll_arrows ) {
                    rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT*2);
                    dprintf("Vert. scroll = arrows.\n");
                }
                else {
                    rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 2);
                    dprintf("Vert. scroll = scroll events.\n");
                }
            }
            return true;
        case PKC_TGL_HORIZ_SCRL:
        case SAFE_RANGE + 2:
            if (record->event.pressed) {
                user_config.horizontal_scroll_arrows ^= 1;
                eeconfig_update_user(user_config.raw);

                if( user_config.horizontal_scroll_arrows ) {
                    rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT*2);
                    dprintf("Horiz. scroll = arrows.\n");
                }
                else {
                    rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 2);
                    dprintf("Horiz. scroll = scroll events.\n");
                }
            }
            return true;
        case PKC_TGL_DRAG_SCRL:
        case SAFE_RANGE + 3:
            if (record->event.pressed) {
                user_config.drag_scroll_mode ^= 1;
                eeconfig_update_user(user_config.raw);
                set_drag_scroll_active(false);

                if( user_config.drag_scroll_mode ) {
                    rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT*2);
                    dprintf("Drag scroll: toggle to activate.\n");
                }
                else {
                    rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 2);
                    dprintf("Drag scroll: hold to activate.\n");
                }
            }
            return true;
        case PKC_GESTURE:
        case SAFE_RANGE + 4:
            if (record->event.pressed) {
                if (get_highest_layer(layer_state) == LAYER_GESTURE) {
                    layer_off(LAYER_GESTURE);
                } else {
                    /* Clear Control and higher custom layers 4..7 so Layer 3 becomes active on top. */
                    layer_state_set((layer_state & ~((layer_state_t)0xF0 | ((layer_state_t)1 << LAYER_CONTROL))) | ((layer_state_t)1 << LAYER_GESTURE));
                }
            }
            return true;
        case TG(LAYER_CONTROL):
            if (record->event.pressed && get_highest_layer(layer_state) >= LAYER_GESTURE) {
                /* Exit Gesture / Drag Scroll / higher custom layers and activate Control Layer directly. */
                layer_state_set((layer_state & ~((layer_state_t)0xF8)) | ((layer_state_t)1 << LAYER_CONTROL));
                return false;
            }
            return true;
        case PKC_DRAG_SCROLL:
        case SAFE_RANGE + 5:
            if (user_config.drag_scroll_mode) {
                if (record->event.pressed) {
                    set_drag_scroll_active(!custom_drag_scroll);
                }
            } else {
                /* Press and hold mode. */
                set_drag_scroll_active(record->event.pressed);
            }
            return false;
        case DRAG_SCROLL:
            set_drag_scroll_active(is_drag_scroll);
            return false;
        case PKC_ADJUST_LED_BRIGHTNESS:
        case SAFE_RANGE + 6:
            /* Increase brightness in RGBLIGHT_VAL_STEP steps. 
               Go to minimum brightness if the max brightness is hit. */
            if (record->event.pressed) {
                if( rgblight_get_val() >= RGBLIGHT_VAL_STEP * 4 ) {
                    rgblight_decrease_val_noeeprom();
                    rgblight_decrease_val_noeeprom();
                    rgblight_decrease_val_noeeprom();
                    user_config.led_brightness = 1;
                    eeconfig_update_user(user_config.raw);
                }
                else {
                    rgblight_increase_val_noeeprom();
                    user_config.led_brightness += 1;
                    eeconfig_update_user(user_config.raw);
                }

                dprintf("Adjusted LED brightness. Current brightness = %d/255\n", rgblight_get_val());
            }
            return true;
        case PKC_BLINKY_DPI_CONFIG:
        case SAFE_RANGE + 7:
            if (record->event.pressed) {
                cycle_dpi();

                uint8_t dpi_idx = get_safe_dpi_index();
                dprintf("DPI changed. Current DPI = %d\n", dpi_array[dpi_idx]);
                rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, dpi_idx + 1);
            }
            return true;
        case PKC_TOGGLE_ACCEL:
            if (record->event.pressed) {
                pointing_device_accel_toggle_enabled();
                if (pointing_device_accel_get_enabled()) {
                    rgblight_blink_layer(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT * 2);
                    dprintf("Mouse accel: ON\n");
                } else {
                    rgblight_blink_layer_repeat(OPTION_CHANGED_LAYER_COLOUR, OPTION_CHANGE_BLINK_TIMEOUT, 2);
                    dprintf("Mouse accel: OFF\n");
                }
            }
            return true;
        case PKC_STEP_SCROLL_UP:
            if (record->event.pressed) {
                pending_step_scroll_v += get_step_scroll_delta();
            }
            return true;
        case PKC_STEP_SCROLL_DOWN:
            if (record->event.pressed) {
                pending_step_scroll_v -= get_step_scroll_delta();
            }
            return true;
        case PKC_STEP_SCROLL_LEFT:
            if (record->event.pressed) {
                pending_step_scroll_h -= get_step_scroll_delta();
            }
            return true;
        case PKC_STEP_SCROLL_RIGHT:
            if (record->event.pressed) {
                pending_step_scroll_h += get_step_scroll_delta();
            }
            return true;
        case PKC_DESKTOP_PREV:
            if (record->event.pressed) {
                tap_desktop_switch(false);
            }
            return true;
        case PKC_DESKTOP_NEXT:
            if (record->event.pressed) {
                tap_desktop_switch(true);
            }
            return true;
        case PKC_TAB_PREV:
            if (record->event.pressed) {
                tap_code16(LCTL(LSFT(KC_TAB)));
            }
            return false;
        case PKC_TAB_NEXT:
            if (record->event.pressed) {
                tap_code16(LCTL(KC_TAB));
            }
            return false;
        case PKC_CLOSE_TAB:
            if (record->event.pressed) {
                tap_code16(is_macos_host() ? LGUI(KC_W) : LCTL(KC_W));
            }
            return false;
        case PKC_UNDO:
            if (record->event.pressed) {
                tap_code16(is_macos_host() ? LGUI(KC_Z) : LCTL(KC_Z));
            }
            return false;
        case PKC_REDO:
            if (record->event.pressed) {
                tap_code16(is_macos_host() ? LGUI(LSFT(KC_Z)) : LCTL(KC_Y));
            }
            return false;
        case PKC_ZOOM_OUT:
            if (record->event.pressed) {
                tap_code16(is_macos_host() ? LGUI(KC_MINS) : LCTL(KC_MINS));
            }
            return false;
        case PKC_ZOOM_IN:
            if (record->event.pressed) {
                tap_code16(is_macos_host() ? LGUI(KC_EQL) : LCTL(KC_EQL));
            }
            return false;
        case PKC_ZOOM_RESET:
            if (record->event.pressed) {
                tap_code16(is_macos_host() ? LGUI(KC_0) : LCTL(KC_0));
            }
            return false;
        default:
            return true;
    }
}

/* State variables for the scroll wheels. */
int16_t leftwheel_lowres_scroll_tick = 0;
int16_t rightwheel_lowres_scroll_tick = 0;

int16_t leftwheel_arrow_scroll_tick = 0;
int16_t rightwheel_arrow_scroll_tick = 0;

int16_t leftwheel_volume_scroll_tick = 0;
int16_t rightwheel_volume_scroll_tick = 0;

uint32_t leftwheel_timeout = 0;
uint32_t rightwheel_timeout = 0;

#ifndef GESTURE_STEP_DPI_DIVISOR
#    define GESTURE_STEP_DPI_DIVISOR 4
#endif
#ifndef GESTURE_SCROLL_STEP_DPI_DIVISOR
#    define GESTURE_SCROLL_STEP_DPI_DIVISOR 6
#endif
#ifndef GESTURE_IDLE_RESET_MS
#    define GESTURE_IDLE_RESET_MS 200
#endif
#ifndef WHEEL_LOWRES_VERT_TICK_SIZE
#    define WHEEL_LOWRES_VERT_TICK_SIZE 480
#endif
#ifndef WHEEL_LOWRES_HORIZ_TICK_SIZE
#    define WHEEL_LOWRES_HORIZ_TICK_SIZE 240
#endif
#ifndef DRAGSCROLL_LOWRES_DIVISOR_V
#    define DRAGSCROLL_LOWRES_DIVISOR_V 36.0f
#endif
#ifndef DRAGSCROLL_LOWRES_DIVISOR_H
#    define DRAGSCROLL_LOWRES_DIVISOR_H 120.0f
#endif

static int16_t consume_lowres_wheel_ticks(int16_t* accum, int16_t delta, uint32_t timeout, int16_t tick_size) {
    if (timeout >= TMAG5273_DEADZONE_PROTECTOR_TIMEOUT) {
        *accum = 0;
        return 0;
    }
    /* Clear partial progress on deliberate reversal so opposite turns respond within one tick. */
    if ((*accum > 0 && delta < -4) || (*accum < 0 && delta > 4)) {
        *accum = 0;
    }
    *accum += delta;
    int16_t ticks = *accum / tick_size;
    if (ticks != 0) {
        *accum -= ticks * tick_size;
    }
    return ticks;
}

/* Dispatch virtual Row 2 custom wheel bindings if configured on the active layer stack.
 * Uses the step angle configured for the resolved source layer of the active binding
 * (so transparent _______ slots inherit both keycode and sensitivity cleanly).
 * Returns true when this wheel is handled in custom key mode (suppressing native scrolling). */
static bool process_custom_wheel(
    uint8_t ccw_col,
    uint8_t cw_col,
    bool knob_held,
    int16_t delta,
    uint32_t timeout,
    int16_t* custom_tick,
    report_mouse_t* mouse_report
) {
    uint8_t        ccw_layer  = 0;
    uint8_t        cw_layer   = 0;
    const uint16_t ccw_kc     = wheel_resolve_binding(ccw_col, &ccw_layer);
    const uint16_t cw_kc      = wheel_resolve_binding(cw_col, &cw_layer);
    const bool     ccw_active = (ccw_kc != KC_NO && ccw_kc != KC_TRNS);
    const bool     cw_active  = (cw_kc != KC_NO && cw_kc != KC_TRNS);
    if (!ccw_active && !cw_active) {
        *custom_tick = 0;
        return false;
    }

    const int16_t filtered_delta = (knob_held || abs(delta) <= 2) ? 0 : delta;
    uint8_t       step_layer;
    if (filtered_delta < 0 || (filtered_delta == 0 && *custom_tick < 0)) {
        step_layer = ccw_active ? ccw_layer : cw_layer;
    } else if (filtered_delta > 0 || (filtered_delta == 0 && *custom_tick > 0)) {
        step_layer = cw_active ? cw_layer : ccw_layer;
    } else {
        step_layer = ccw_active ? ccw_layer : cw_layer;
    }

    const int16_t ticks = consume_lowres_wheel_ticks(
        custom_tick,
        filtered_delta,
        timeout,
        get_wheel_custom_key_tick_size(step_layer)
    );
    if (ticks != 0) {
        const uint8_t       col         = (ticks < 0) ? ccw_col : cw_col;
        const uint16_t      kc          = (ticks < 0) ? ccw_kc : cw_kc;
        int16_t             count       = abs(ticks);
        if (count > 2) {
            count = 2;
        }
        const layer_state_t prev_layers = layer_state;
        for (int16_t i = 0; i < count; i++) {
            wheel_trigger_keycode(col, kc);
            if (layer_state != prev_layers) {
                break;
            }
        }
        mouse_report->buttons = pointing_device_get_report().buttons;
    }
    return true;
}

static void flush_pending_step_scroll(report_mouse_t* mouse_report) {
    if (pending_step_scroll_v != 0) {
        mouse_report->v = clamp_hv((int32_t)mouse_report->v + pending_step_scroll_v);
        pending_step_scroll_v = 0;
    }
    if (pending_step_scroll_h != 0) {
        mouse_report->h = clamp_hv((int32_t)mouse_report->h + pending_step_scroll_h);
        pending_step_scroll_h = 0;
    }
}

report_mouse_t pointing_device_task_user(report_mouse_t mouse_report) {
    /* On Gesture Layer (Layer 3, or any Layer 5..7 with compass keys assigned), roll
     * continuously to trigger that layer's 3x3 compass (virtual Row 1) at fixed distance steps. */
    uint8_t active_layer = get_highest_layer(layer_state);
    if (is_gesture_layer_active(active_layer)) {
        if (mouse_report.x != 0 || mouse_report.y != 0) {
            if (timer_elapsed32(gesture_last_move_time) > GESTURE_IDLE_RESET_MS) {
                gesture_accum_x = 0;
                gesture_accum_y = 0;
            }
            gesture_last_move_time = timer_read32();

            gesture_accum_x += mouse_report.x;
            gesture_accum_y += mouse_report.y;

            uint16_t current_dpi      = dpi_array[get_safe_dpi_index()];
            int32_t  step_threshold   = (int32_t)current_dpi / GESTURE_STEP_DPI_DIVISOR;
            int32_t  scroll_threshold = (int32_t)current_dpi / GESTURE_SCROLL_STEP_DPI_DIVISOR;
            if (step_threshold < 40) {
                step_threshold = 40;
            }
            if (scroll_threshold < 40) {
                scroll_threshold = 40;
            }

            int64_t min_threshold = (scroll_threshold < step_threshold) ? scroll_threshold : step_threshold;
            int64_t dist_sq = (int64_t)gesture_accum_x * gesture_accum_x + (int64_t)gesture_accum_y * gesture_accum_y;
            if (dist_sq >= min_threshold * min_threshold) {
                float angle_deg = 180.0f * atan2f((float)gesture_accum_y, (float)gesture_accum_x) / (float)M_PI;
                if (angle_deg < 0.0f) {
                    angle_deg += 360.0f;
                }

                uint8_t direction_idx;
                if (gesture_has_diagonals(active_layer)) {
                    direction_idx = ((uint8_t)floorf((angle_deg + 22.5f) / 45.0f)) % 8;
                } else {
                    /* All 4 diagonal compass keys are empty: widen N/S/E/W to 90 deg sectors. */
                    uint8_t quad  = ((uint8_t)floorf((angle_deg + 45.0f) / 90.0f)) % 4;
                    direction_idx = quad * 2;
                }

                uint16_t kc            = gesture_get_keycode(active_layer, direction_idx);
                int64_t  req_threshold = is_step_scroll_keycode(kc) ? scroll_threshold : step_threshold;
                if (dist_sq >= req_threshold * req_threshold) {
                    gesture_accum_x = 0;
                    gesture_accum_y = 0;

                    pointing_device_gestures_trigger(direction_idx);
                    mouse_report.buttons = pointing_device_get_report().buttons;
                }
            }
        }

        mouse_report.x = 0;
        mouse_report.y = 0;
    } else if (custom_drag_scroll) {
        const bool  hires = is_hires_scroll_os();
        const float div_h = hires ? (float)PLOOPY_DRAGSCROLL_DIVISOR_H : (float)DRAGSCROLL_LOWRES_DIVISOR_H;
        const float div_v = hires ? (float)PLOOPY_DRAGSCROLL_DIVISOR_V : (float)DRAGSCROLL_LOWRES_DIVISOR_V;

        drag_scroll_accum_h += (float)mouse_report.x / div_h;
        drag_scroll_accum_v += (float)mouse_report.y / div_v;

        int32_t step_h = (int32_t)drag_scroll_accum_h;
        int32_t step_v = (int32_t)drag_scroll_accum_v;

        drag_scroll_accum_h -= (float)step_h;
        drag_scroll_accum_v -= (float)step_v;

        if (!hires) {
            if (step_h > 127) step_h = 127;
            if (step_h < -127) step_h = -127;
            if (step_v > 127) step_v = 127;
            if (step_v < -127) step_v = -127;
        }

        mouse_report.h = clamp_hv((int32_t)mouse_report.h + step_h);
#ifdef PLOOPY_DRAGSCROLL_INVERT
        mouse_report.v = clamp_hv((int32_t)mouse_report.v - step_v);
#else
        mouse_report.v = clamp_hv((int32_t)mouse_report.v + step_v);
#endif

        mouse_report.x = 0;
        mouse_report.y = 0;
    }

    // throttle reads
    if (timer_elapsed32(last_scroll_time) > 10) {
        uint16_t leftwheel_rawangle = tmag5273_get_angle(TMAG5273_D0_I2C_ADDRESS);
        uint16_t rightwheel_rawangle = tmag5273_get_angle(TMAG5273_D1_I2C_ADDRESS);

        int16_t leftwheel_deadzone_distance = calculate_deadzone_distance( leftwheel_rawangle, &leftwheel_deadzone_center );
        int16_t rightwheel_deadzone_distance = calculate_deadzone_distance( rightwheel_rawangle, &rightwheel_deadzone_center );

        int16_t leftwheel_delta = calculate_wheel_delta( leftwheel_rawangle, leftwheel_current_position );
        leftwheel_current_position = leftwheel_rawangle;

        int16_t rightwheel_delta = calculate_wheel_delta( rightwheel_rawangle, rightwheel_current_position );
        rightwheel_current_position = rightwheel_rawangle;

        /* If either wheel moved, we reset the timeout counter. Else, we start 
           counting inactivity. */
        if( abs(leftwheel_delta) > 2 ) { 
            leftwheel_timeout = 0;
        }
        else {
            /* Don't increment forever, you'll get rollover. */
            if( leftwheel_timeout < TMAG5273_DEADZONE_PROTECTOR_TIMEOUT ) {
                leftwheel_timeout += timer_elapsed32(last_scroll_time);
            }
        }
        if( abs(rightwheel_delta) > 2 ) { 
            rightwheel_timeout = 0; 
        }
        else {
            /* Don't increment forever, you'll get rollover. */
            if( rightwheel_timeout < TMAG5273_DEADZONE_PROTECTOR_TIMEOUT ) {
                rightwheel_timeout += timer_elapsed32(last_scroll_time);
            }
        }

        /* Reset the counter so we know when to next perform all this scroll processing. */
        last_scroll_time = timer_read32();

        /* If either of the wheels times out, we move the deadzone window to
           where the position is. This prevents spurious scroll events. */
        if( leftwheel_timeout >= TMAG5273_DEADZONE_PROTECTOR_TIMEOUT && 
            leftwheel_timeout < TMAG5273_DEADZONE_PROTECTOR_TIMEOUT * 2 ) {

            leftwheel_deadzone_center = leftwheel_current_position;
            leftwheel_lowres_scroll_tick = 0;
            leftwheel_custom_key_tick = 0;
            dprintf("Left wheel timeout, deadzone moved to: %d\n", leftwheel_deadzone_center);
            
            /* Set the timeout to a large number so that we only shift the window once. */
            leftwheel_timeout = TMAG5273_DEADZONE_PROTECTOR_TIMEOUT * 4;
        }
        if( rightwheel_timeout >= TMAG5273_DEADZONE_PROTECTOR_TIMEOUT && 
            rightwheel_timeout < TMAG5273_DEADZONE_PROTECTOR_TIMEOUT * 2 ) {

            rightwheel_deadzone_center = rightwheel_current_position;
            rightwheel_lowres_scroll_tick = 0;
            rightwheel_custom_key_tick = 0;
            dprintf("Right wheel timeout, deadzone moved to: %d\n", rightwheel_deadzone_center);
            
            /* Set the timeout to a large number so that we only shift the window once. */
            rightwheel_timeout = TMAG5273_DEADZONE_PROTECTOR_TIMEOUT * 4;
        }

        const bool left_knob_held  = matrix_is_on(0, 6);
        const bool right_knob_held = matrix_is_on(0, 7);

        if (left_knob_held) {
            leftwheel_lowres_scroll_tick = 0;
            leftwheel_custom_key_tick    = 0;
        }
        if (right_knob_held) {
            rightwheel_lowres_scroll_tick = 0;
            rightwheel_custom_key_tick    = 0;
        }

        /* Handle per-layer VIA custom wheel bindings (Row 2) first; if assigned on the
         * active layer stack, suppress native scroll/arrow/volume for that wheel. */
        if (process_custom_wheel(0, 1, left_knob_held, leftwheel_delta, leftwheel_timeout, &leftwheel_custom_key_tick, &mouse_report)) {
            leftwheel_delta              = 0;
            leftwheel_lowres_scroll_tick = 0;
            leftwheel_arrow_scroll_tick  = 0;
            leftwheel_volume_scroll_tick = 0;
        }
        if (process_custom_wheel(2, 3, right_knob_held, rightwheel_delta, rightwheel_timeout, &rightwheel_custom_key_tick, &mouse_report)) {
            rightwheel_delta              = 0;
            rightwheel_lowres_scroll_tick = 0;
            rightwheel_arrow_scroll_tick  = 0;
            rightwheel_volume_scroll_tick = 0;
        }

        /* If we're on the control layers, both wheels adjust the volume. */
        if( layer_state_is(LAYER_CONTROL) ) {

            leftwheel_volume_scroll_tick += leftwheel_delta;
            rightwheel_volume_scroll_tick += rightwheel_delta;

            if( leftwheel_volume_scroll_tick > TMAG5273_VOLUME_SCROLL_TICK_SIZE ) {
                tap_code(KC_VOLU);
                leftwheel_volume_scroll_tick = 0;
            }
            else if( leftwheel_volume_scroll_tick < -TMAG5273_VOLUME_SCROLL_TICK_SIZE ) {
                tap_code(KC_VOLD);
                leftwheel_volume_scroll_tick = 0;
            }
            if( rightwheel_volume_scroll_tick > TMAG5273_VOLUME_SCROLL_TICK_SIZE ) {
                tap_code(KC_VOLU);
                rightwheel_volume_scroll_tick = 0;
            }
            else if( rightwheel_volume_scroll_tick < -TMAG5273_VOLUME_SCROLL_TICK_SIZE ) {
                tap_code(KC_VOLD);
                rightwheel_volume_scroll_tick = 0;
            }

            /* Return early -- no other scrolling activity happens in the
               control layer. */
            flush_pending_step_scroll(&mouse_report);
            return mouse_report;
        }

        /* If scroll arrow mode is activated for horizontal scrolling, then we do that. 
           This behaviour is the same across OSes. */
        if( user_config.horizontal_scroll_arrows ) {

            leftwheel_arrow_scroll_tick += leftwheel_delta;
            rightwheel_arrow_scroll_tick += rightwheel_delta;

            if( user_config.left_handed ) {
                if( leftwheel_arrow_scroll_tick > TMAG5273_HORIZ_SCROLL_TICK_SIZE ) {
                    tap_code(KC_RIGHT);
                    leftwheel_arrow_scroll_tick = 0;
                }
                else if( leftwheel_arrow_scroll_tick < -TMAG5273_HORIZ_SCROLL_TICK_SIZE ) {
                    tap_code(KC_LEFT);
                    leftwheel_arrow_scroll_tick = 0;
                }

                /* Set the delta to zero so we don't scroll *and* arrow at the same time. */
                leftwheel_delta = 0;
            }
            else {
                if( rightwheel_arrow_scroll_tick > TMAG5273_HORIZ_SCROLL_TICK_SIZE ) {
                    tap_code(KC_RIGHT);
                    rightwheel_arrow_scroll_tick = 0;
                }
                else if( rightwheel_arrow_scroll_tick < -TMAG5273_HORIZ_SCROLL_TICK_SIZE ) {
                    tap_code(KC_LEFT);
                    rightwheel_arrow_scroll_tick = 0;
                }
                /* Set the delta to zero so we don't scroll *and* arrow at the same time. */
                rightwheel_delta = 0;
            }
        }

        /* If scroll arrow mode is activated for vertical scrolling, then we do that. 
           This behaviour is the same across OSes. */
        if( user_config.vertical_scroll_arrows ) {

            leftwheel_arrow_scroll_tick += leftwheel_delta;
            rightwheel_arrow_scroll_tick += rightwheel_delta;

            if( user_config.left_handed ) {
                if( rightwheel_arrow_scroll_tick > TMAG5273_VERT_SCROLL_TICK_SIZE ) {
                    tap_code(KC_DOWN);
                    rightwheel_arrow_scroll_tick = 0;
                }
                else if( rightwheel_arrow_scroll_tick < -TMAG5273_VERT_SCROLL_TICK_SIZE ) {
                    tap_code(KC_UP);
                    rightwheel_arrow_scroll_tick = 0;
                }
                /* Set the delta to zero so we don't scroll *and* arrow at the same time. */
                rightwheel_delta = 0;
            }
            else {
                if( leftwheel_arrow_scroll_tick > TMAG5273_VERT_SCROLL_TICK_SIZE ) {
                    tap_code(KC_DOWN);
                    leftwheel_arrow_scroll_tick = 0;
                }
                else if( leftwheel_arrow_scroll_tick < -TMAG5273_VERT_SCROLL_TICK_SIZE ) {
                    tap_code(KC_UP);
                    leftwheel_arrow_scroll_tick = 0;
                }
                /* Set the delta to zero so we don't scroll *and* arrow at the same time. */
                leftwheel_delta = 0;
            }
        }

        int32_t wheel_h = 0;
        int32_t wheel_v = 0;

        /* If we're on Windows or Linux, send hi-res scroll events. */
        if (is_hires_scroll_os()) {
            
            if (!left_knob_held &&
                (leftwheel_deadzone_distance > (TMAG5273_WHEEL_DEADZONE - 10) ||
                 leftwheel_deadzone_distance < (-TMAG5273_WHEEL_DEADZONE + 10))) {

                if( user_config.left_handed ) {
                    if( !user_config.horizontal_scroll_arrows ) {
                        wheel_h += leftwheel_delta / TMAG5273_HORIZONAL_WHEEL_SPEED_DIV;
                    }
                    
                }
                else {
                    if( !user_config.vertical_scroll_arrows ) {
                        wheel_v += -leftwheel_delta / TMAG5273_VERTICAL_WHEEL_SPEED_DIV;
                    }
                }
            }
            if (!right_knob_held &&
                (rightwheel_deadzone_distance > (TMAG5273_WHEEL_DEADZONE - 10) ||
                 rightwheel_deadzone_distance < (-TMAG5273_WHEEL_DEADZONE + 10))) {

                if( user_config.left_handed ) {
                    if( !user_config.vertical_scroll_arrows ) {
                        wheel_v += -rightwheel_delta / TMAG5273_VERTICAL_WHEEL_SPEED_DIV;
                    }
                }
                else {
                    if( !user_config.horizontal_scroll_arrows ) {
                        wheel_h += rightwheel_delta / TMAG5273_HORIZONAL_WHEEL_SPEED_DIV;
                    }
                }
            }

        } else {
            /* Non-hires OS (e.g. macOS): match Windows 1:1 notch density (12/rev vertical,
             * 24/rev horizontal) while preserving remainders on fast spins and resetting on idle/reversal. */
            const int16_t left_tick_size  = user_config.left_handed ? WHEEL_LOWRES_HORIZ_TICK_SIZE : WHEEL_LOWRES_VERT_TICK_SIZE;
            const int16_t right_tick_size = user_config.left_handed ? WHEEL_LOWRES_VERT_TICK_SIZE : WHEEL_LOWRES_HORIZ_TICK_SIZE;
            int16_t left_ticks  = left_knob_held ? 0 : consume_lowres_wheel_ticks(&leftwheel_lowres_scroll_tick, leftwheel_delta, leftwheel_timeout, left_tick_size);
            int16_t right_ticks = right_knob_held ? 0 : consume_lowres_wheel_ticks(&rightwheel_lowres_scroll_tick, rightwheel_delta, rightwheel_timeout, right_tick_size);

            if( user_config.left_handed ) {
                if( !user_config.horizontal_scroll_arrows ) {
                    wheel_h += left_ticks;
                }
                if( !user_config.vertical_scroll_arrows ) {
                    wheel_v += -right_ticks;
                }
            }
            else {
                if( !user_config.vertical_scroll_arrows ) {
                    wheel_v += -left_ticks;
                }
                if( !user_config.horizontal_scroll_arrows ) {
                    wheel_h += right_ticks;
                }
            }
        }

        mouse_report.h = clamp_hv((int32_t)mouse_report.h + wheel_h);
        mouse_report.v = clamp_hv((int32_t)mouse_report.v + wheel_v);

    }

    flush_pending_step_scroll(&mouse_report);
    return mouse_report;
}