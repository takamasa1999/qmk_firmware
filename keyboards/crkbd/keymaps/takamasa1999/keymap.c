#include QMK_KEYBOARD_H
#include <string.h>
#include "transactions.h"

// ============================================================
// Layers
// ============================================================
enum layers {
    _BASE, // QWERTY + home row mods
    _SYM,  // symbols            (hold left thumb TAB)
    _NUM,  // numbers / F-keys   (hold right thumb BSPC)
    _NAV,  // navigation / media (hold left thumb SPC)
    _SYS,  // RGB / system       (hold right thumb ENT)
};

// ============================================================
// Custom keycodes (macOS input source switching)
// All actions are sent on key press, so they never arrive
// after the next key when typing fast.
// ============================================================
enum custom_keycodes {
    ESC_EISU = SAFE_RANGE, // Caps Lock off, then Esc + Eisu
    EISU_CAPS,             // Eisu, then toggle Caps Lock
    TO_KANA,               // Caps Lock off, then Kana
    TO_EISU,               // Caps Lock off, then Eisu
};

// ============================================================
// Key aliases
// ============================================================
// Home row mods: Ctrl / Option / Cmd / Shift (mirrored)
#define HM_A LCTL_T(KC_A)
#define HM_S LALT_T(KC_S)
#define HM_D LGUI_T(KC_D)
#define HM_F LSFT_T(KC_F)
#define HM_J RSFT_T(KC_J)
#define HM_K RGUI_T(KC_K)
#define HM_L RALT_T(KC_L)
#define HM_SCLN RCTL_T(KC_SCLN)

// Number row mods on _NUM (same order as the home row mods)
#define HM_1 LCTL_T(KC_1)
#define HM_2 LALT_T(KC_2)
#define HM_3 LGUI_T(KC_3)
#define HM_4 LSFT_T(KC_4)
#define HM_7 RSFT_T(KC_7)
#define HM_8 RGUI_T(KC_8)
#define HM_9 RALT_T(KC_9)
#define HM_0 RCTL_T(KC_0)

// Thumb layer-taps
#define TH_TAB LT(_SYM, KC_TAB)
#define TH_SPC LT(_NAV, KC_SPC)
#define TH_ENT LT(_SYS, KC_ENT)
#define TH_BSPC LT(_NUM, KC_BSPC)

// ============================================================
// Indicator state (shared with the other half)
// The keyboard cannot read the macOS input source, so the last
// Kana / Eisu key pressed on this keyboard is taken as the state.
// ============================================================
typedef struct {
    uint8_t japanese;  // 1: Kana was pressed last, 0: Eisu
    uint8_t caps_lock; // 1: Caps Lock is on (host LED state)
} indicator_state_t;

static indicator_state_t indicator = {0, 0};

// ============================================================
// Helpers
// ============================================================
static void caps_lock_off(void) {
    if (host_keyboard_led_state().caps_lock) {
        tap_code(KC_CAPS);
    }
}

// ============================================================
// Key processing
// ============================================================
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    switch (keycode) {
        case ESC_EISU:
            if (record->event.pressed) {
                caps_lock_off();
                tap_code(KC_ESC);
                tap_code(KC_LNG2);
                indicator.japanese = 0;
            }
            return false;
        case EISU_CAPS:
            if (record->event.pressed) {
                tap_code(KC_LNG2);
                tap_code(KC_CAPS);
                indicator.japanese = 0;
            }
            return false;
        case TO_KANA:
            if (record->event.pressed) {
                caps_lock_off();
                tap_code(KC_LNG1);
                indicator.japanese = 1;
            }
            return false;
        case TO_EISU:
            if (record->event.pressed) {
                caps_lock_off();
                tap_code(KC_LNG2);
                indicator.japanese = 0;
            }
            return false;
    }
    return true;
}

// ============================================================
// LEDs: only the key that set the current state is lit
// - English:   the LED under Eisu is blue
// - Japanese:  the LED under Kana is red
// - Caps Lock: the LEDs under Eisu and Kana are yellow
//   (Caps Lock is only turned on together with English, and Kana
//   turns it off, so Caps Lock on always means English input)
// The RGB effect itself is kept dark.
// ============================================================
// Matrix positions (row, col) from crkbd/rev4_1 info.json.
#define EISU_KEY_ROW 3 // TO_EISU, left thumb outer
#define EISU_KEY_COL 3
#define KANA_KEY_ROW 7 // TO_KANA, right thumb outer
#define KANA_KEY_COL 3

// Other half: receive the indicator state from the USB side.
static void indicator_sync_handler(uint8_t in_buflen, const void *in_data, uint8_t out_buflen, void *out_data) {
    if (in_buflen == sizeof(indicator)) {
        memcpy(&indicator, in_data, sizeof(indicator));
    }
}

void keyboard_post_init_user(void) {
    transaction_register_rpc(USER_SYNC_INDICATOR, indicator_sync_handler);
#ifdef RGB_MATRIX_ENABLE
    rgb_matrix_enable_noeeprom();
#endif
}

void housekeeping_task_user(void) {
    if (!is_keyboard_master()) {
        return;
    }
    static indicator_state_t last_sent = {0, 0};
    static uint32_t          last_sync = 0;
    // Send on change, and every 500 ms in case a transfer failed.
    if (memcmp(&indicator, &last_sent, sizeof(indicator)) != 0 || timer_elapsed32(last_sync) > 500) {
        if (transaction_rpc_send(USER_SYNC_INDICATOR, sizeof(indicator), &indicator)) {
            last_sent = indicator;
            last_sync = timer_read32();
        }
    }
}

bool led_update_user(led_t led_state) {
    indicator.caps_lock = led_state.caps_lock;
    return true;
}

#ifdef RGB_MATRIX_ENABLE
// Light the LED under the key at (row, col), at the brightness set by
// the brightness keys on _SYS.
static void light_key(uint8_t row, uint8_t col, hsv_t hsv, uint8_t led_min, uint8_t led_max) {
    uint8_t led = g_led_config.matrix_co[row][col];
    if (led == NO_LED) {
        return;
    }
    hsv.v     = rgb_matrix_get_val();
    rgb_t rgb = hsv_to_rgb(hsv);
    RGB_MATRIX_INDICATOR_SET_COLOR(led, rgb.r, rgb.g, rgb.b);
}

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    for (uint8_t i = led_min; i < led_max; i++) {
        rgb_matrix_set_color(i, RGB_OFF);
    }

    if (indicator.caps_lock) {
        light_key(EISU_KEY_ROW, EISU_KEY_COL, (hsv_t){HSV_YELLOW}, led_min, led_max);
        light_key(KANA_KEY_ROW, KANA_KEY_COL, (hsv_t){HSV_YELLOW}, led_min, led_max);
    } else if (indicator.japanese) {
        light_key(KANA_KEY_ROW, KANA_KEY_COL, (hsv_t){HSV_RED}, led_min, led_max);
    } else {
        light_key(EISU_KEY_ROW, EISU_KEY_COL, (hsv_t){HSV_BLUE}, led_min, led_max);
    }
    return false;
}
#endif

// ============================================================
// Keymap (LAYOUT_split_3x6_3_ex2)
// Each row: left 6 keys + left inner key | right inner key + right 6 keys
// ============================================================
// clang-format off
const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {

    [_BASE] = LAYOUT_split_3x6_3_ex2(
        EISU_CAPS, KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_VOLU,    KC_BRIU, KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_DEL,
        ESC_EISU,  HM_A,    HM_S,    HM_D,    HM_F,    KC_G,    KC_VOLD,    KC_BRID, KC_H,    HM_J,    HM_K,    HM_L,    HM_SCLN, KC_QUOT,
        XXXXXXX,   KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,                         KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, XXXXXXX,
                                     TO_EISU, TH_TAB,  TH_SPC,                       TH_ENT,  TH_BSPC, TO_KANA
    ),

    [_SYM] = LAYOUT_split_3x6_3_ex2(
        _______,   _______, _______, _______, _______, _______, _______,    _______, _______, _______, _______, _______, _______, _______,
        _______,   KC_LCTL, KC_LALT, KC_LGUI, KC_LSFT, _______, _______,    _______, _______, KC_MINS, KC_EQL,  KC_LBRC, KC_RBRC, KC_BSLS,
        _______,   _______, _______, _______, _______, _______,                      _______, _______, _______, _______, _______, _______,
                                     _______, _______, _______,                      _______, _______, _______
    ),

    [_NUM] = LAYOUT_split_3x6_3_ex2(
        _______,   KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   _______,    _______, KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  _______,
        KC_GRV,    HM_1,    HM_2,    HM_3,    HM_4,    KC_5,    _______,    _______, KC_6,    HM_7,    HM_8,    HM_9,    HM_0,    _______,
        _______,   KC_F11,  KC_F12,  _______, _______, _______,                      _______, _______, _______, _______, _______, _______,
                                     _______, _______, _______,                      _______, XXXXXXX, XXXXXXX
    ),

    // Media keys on the left top row also work on a 42-key Corne (no inner keys)
    [_NAV] = LAYOUT_split_3x6_3_ex2(
        _______,   KC_MUTE, KC_VOLD, KC_VOLU, KC_BRID, KC_BRIU, _______,    _______, KC_HOME, KC_PGDN, KC_PGUP, KC_END,  _______, _______,
        _______,   KC_LCTL, KC_LALT, KC_LGUI, KC_LSFT, _______, _______,    _______, KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, _______, _______,
        _______,   _______, _______, _______, _______, _______,                      _______, _______, _______, _______, _______, _______,
                                     _______, _______, _______,                      _______, _______, _______
    ),

    [_SYS] = LAYOUT_split_3x6_3_ex2(
        XXXXXXX,   XXXXXXX, XXXXXXX, XXXXXXX, QK_RBT,  XXXXXXX, XXXXXXX,    XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
        XXXXXXX,   RM_NEXT, RM_HUEU, RM_SATU, RM_VALU, XXXXXXX, XXXXXXX,    XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
        XXXXXXX,   RM_PREV, RM_HUED, RM_SATD, RM_VALD, QK_BOOT,                      XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
                                     XXXXXXX, XXXXXXX, XXXXXXX,                      XXXXXXX, XXXXXXX, XXXXXXX
    ),
};

// ============================================================
// Chordal Hold: which hand each key belongs to
// Same-hand rolls settle as taps. Thumbs ('*') are exempt so that
// left-thumb SPC + left-hand mods and right-thumb BSPC + right-hand
// numbers keep working.
// ============================================================
#ifdef CHORDAL_HOLD
const char chordal_hold_layout[MATRIX_ROWS][MATRIX_COLS] PROGMEM = LAYOUT_split_3x6_3_ex2(
    'L', 'L', 'L', 'L', 'L', 'L', 'L',    'R', 'R', 'R', 'R', 'R', 'R', 'R',
    'L', 'L', 'L', 'L', 'L', 'L', 'L',    'R', 'R', 'R', 'R', 'R', 'R', 'R',
    'L', 'L', 'L', 'L', 'L', 'L',              'R', 'R', 'R', 'R', 'R', 'R',
                   '*', '*', '*',              '*', '*', '*'
);
#endif
// clang-format on
