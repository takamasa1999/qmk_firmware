#include QMK_KEYBOARD_H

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
            }
            return false;
        case EISU_CAPS:
            if (record->event.pressed) {
                tap_code(KC_LNG2);
                tap_code(KC_CAPS);
            }
            return false;
        case TO_KANA:
            if (record->event.pressed) {
                caps_lock_off();
                tap_code(KC_LNG1);
            }
            return false;
        case TO_EISU:
            if (record->event.pressed) {
                caps_lock_off();
                tap_code(KC_LNG2);
            }
            return false;
    }
    return true;
}

// ============================================================
// LED: RGB on only while Caps Lock is active
// ============================================================
bool led_update_user(led_t led_state) {
#ifdef RGB_MATRIX_ENABLE
    if (led_state.caps_lock) {
        rgb_matrix_enable_noeeprom();
    } else {
        rgb_matrix_disable_noeeprom();
    }
#endif
    return true;
}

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
