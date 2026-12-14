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
    _NAV,  // arrows / paging    (hold left thumb SPC)
};

// ============================================================
// Custom keycodes (input source switching, host OS)
// All actions are sent on key press, so they never arrive
// after the next key when typing fast.
// ============================================================
enum custom_keycodes {
    ESC_EISU = SAFE_RANGE, // Caps Lock off, then Esc + Eisu
    EISU_CAPS,             // Eisu, then toggle Caps Lock
    TO_KANA,               // Caps Lock off, then Kana
    TO_EISU,               // Caps Lock off, then Eisu
    OS_NEXT,               // next host OS (combo: both bottom corners)
};

// ============================================================
// Host OS
// Detected once, when plugged in (OS_DETECTION_ENABLE in rules.mk),
// and then kept until the keyboard loses power: QMK guesses again each
// time anything on the computer reads the keyboard's USB strings
// (Chrome does when it starts), and the new guess can be wrong.
// Pressing both bottom corners (RM_VALD + RM_VALU) moves to the
// next one, for when the detection is wrong. Each change lights the
// key of the OS's initial (M / I / W / L / A) for a moment.
// - macOS, iOS / iPadOS:       home row mods Ctrl / Option / Cmd / Shift
// - Windows, Linux, Android:   Ctrl and GUI swapped (Win / Alt / Ctrl /
//                              Shift), so copy stays middle finger + C
// The detection tells iOS from macOS, but not Android from Linux (both
// run the Linux kernel), so Android is chosen with the corners only.
// Eisu / Kana keys send LNG2 / LNG1 on every OS: Windows takes them as
// IME off / on (VK_IME_OFF / VK_IME_ON).
// ============================================================
enum host_os {
    HOST_MAC,
    HOST_IOS,
    HOST_WINDOWS,
    HOST_LINUX,
    HOST_ANDROID,
    HOST_COUNT,
};

// Windows, Linux and Android use Ctrl for shortcuts (Ctrl + C ...).
static bool uses_ctrl_shortcuts(uint8_t os) {
    return os == HOST_WINDOWS || os == HOST_LINUX || os == HOST_ANDROID;
}

const uint16_t PROGMEM os_combo[] = {RM_VALD, RM_VALU, COMBO_END};
combo_t key_combos[] = {
    COMBO(os_combo, OS_NEXT),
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

// The same home row mods on the _NUM and _SYM home rows
#define HM_F1 LCTL_T(KC_F1)
#define HM_F2 LALT_T(KC_F2)
#define HM_F3 LGUI_T(KC_F3)
#define HM_F4 LSFT_T(KC_F4)
#define HM_F7 RSFT_T(KC_F7)
#define HM_F8 RGUI_T(KC_F8)
#define HM_F9 RALT_T(KC_F9)
#define HM_F10 RCTL_T(KC_F10)
#define HM_MINS RSFT_T(KC_MINS)
#define HM_EQL RGUI_T(KC_EQL)
#define HM_LBRC RALT_T(KC_LBRC)
#define HM_RBRC RCTL_T(KC_RBRC)

// Thumb layer-taps
#define TH_TAB LT(_SYM, KC_TAB)
#define TH_SPC LT(_NAV, KC_SPC)
#define TH_BSPC LT(_NUM, KC_BSPC)

// ============================================================
// Indicator state (shared with the other half)
// The keyboard cannot read the macOS input source, so the last
// Kana / Eisu key pressed on this keyboard is taken as the state.
// ============================================================
typedef struct {
    uint8_t japanese;               // 1: Kana was pressed last, 0: Eisu
    uint8_t caps_lock;              // 1: Caps Lock is on (host LED state)
    uint8_t mod_keys[MATRIX_ROWS];  // keys held as a modifier, one bit per column
    uint8_t os;                     // enum host_os
    uint8_t show_os;                // 1: lighting the OS's initial key
} indicator_state_t;

static indicator_state_t indicator = {0};

#define OS_ART_MS 1000 // how long the OS's initial key is lit
static uint32_t os_art_timer = 0;

// ============================================================
// Helpers
// ============================================================
static void caps_lock_off(void) {
    if (host_keyboard_led_state().caps_lock) {
        tap_code(KC_CAPS);
    }
}

// Switch the mods to `os` and light its initial key. The Ctrl / GUI swap is
// QMK's own (keymap_config), which home row mods go through too. It
// is not saved: the OS is detected again at each plug-in.
static bool host_os_set = false; // detected or chosen since power-up

static void set_host_os(uint8_t os) {
    host_os_set = true;
    clear_keyboard(); // nothing held may be released as the other mod
    memset(indicator.mod_keys, 0, sizeof(indicator.mod_keys));
    keymap_config.swap_lctl_lgui = uses_ctrl_shortcuts(os);
    keymap_config.swap_rctl_rgui = uses_ctrl_shortcuts(os);
    indicator.os      = os;
    indicator.show_os = 1;
    os_art_timer      = timer_read32();
}

// USB side only (the other half gets the OS through `indicator`).
// Only the first sure answer counts; later guesses are ignored.
bool process_detected_host_os_user(os_variant_t detected_os) {
    if (host_os_set) {
        return true;
    }
    switch (detected_os) {
        case OS_MACOS:
            set_host_os(HOST_MAC);
            break;
        case OS_IOS:
            set_host_os(HOST_IOS);
            break;
        case OS_WINDOWS:
            set_host_os(HOST_WINDOWS);
            break;
        case OS_LINUX:
            set_host_os(HOST_LINUX);
            break;
        default: // unsure: keep the current OS
            break;
    }
    return true;
}

// Remember which keys are held as a modifier, for the LEDs: a plain
// modifier, or a mod-tap that settled as hold (tap.count == 0).
static bool mod_held_alone = false; // a modifier is held, nothing pressed since

static bool is_tracked_key(keyrecord_t *record) {
    keypos_t key = record->event.key;
    return record->event.type == KEY_EVENT && key.row < MATRIX_ROWS && key.col < 8;
}

static void track_mod_key(uint16_t keycode, keyrecord_t *record) {
    if (!is_tracked_key(record)) {
        return;
    }
    keypos_t key = record->event.key;
    if (!record->event.pressed) {
        indicator.mod_keys[key.row] &= ~(1 << key.col);
    } else if (IS_MODIFIER_KEYCODE(keycode) || (IS_QK_MOD_TAP(keycode) && record->tap.count == 0)) {
        indicator.mod_keys[key.row] |= 1 << key.col;
        mod_held_alone = true;
    }
}

// Windows, Linux and Android act on GUI (Start menu, Activities, app
// list) or Alt (menu bar) pressed and released alone, which a home row
// mod held a little too long does. So when a key held as GUI or Alt is
// let go with nothing pressed in between, a dummy Right Ctrl is tapped
// first. Not on macOS / iOS, where modifier-only shortcuts must stay
// clean.
static void neutralize_lone_mod(keyrecord_t *record) {
    if (record->event.pressed) {
        mod_held_alone = false; // set again by track_mod_key if this is a mod
        return;
    }
    if (!is_tracked_key(record) || !mod_held_alone || !uses_ctrl_shortcuts(indicator.os)) {
        return;
    }
    keypos_t key = record->event.key;
    if ((indicator.mod_keys[key.row] & (1 << key.col)) && (get_mods() & (MOD_MASK_GUI | MOD_MASK_ALT))) {
        tap_code(KC_RIGHT_CTRL);
        mod_held_alone = false;
    }
}

// ============================================================
// Key processing
// ============================================================
bool process_record_user(uint16_t keycode, keyrecord_t *record) {
    neutralize_lone_mod(record); // before track_mod_key clears the key's bit
    track_mod_key(keycode, record);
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
        case OS_NEXT:
            if (record->event.pressed) {
                set_host_os((indicator.os + 1) % HOST_COUNT);
            }
            return false;
    }
    return true;
}

// ============================================================
// LEDs: only the keys that tell the current state are lit
// - English:   the LED under Eisu is blue
// - Japanese:  the LED under Kana is red
// - Caps Lock: the LEDs under Eisu and Kana are yellow
//   (Caps Lock is only turned on together with English, and Kana
//   turns it off, so Caps Lock on always means English input)
// - While _SYM / _NUM / _NAV is on: every key that does something on
//   that layer but a plain modifier, in the layer's color (needs SPLIT_LAYER_STATE_ENABLE
//   in config.h, so the other half knows the layer too)
// - A key held as a modifier (home row mod settled as hold, or a
//   plain modifier) is orange while it is held
// - For a moment after the host OS changes: only the key of its initial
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
    if (indicator.show_os && timer_elapsed32(os_art_timer) > OS_ART_MS) {
        indicator.show_os = 0;
    }
    static indicator_state_t last_sent = {0};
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
// Brightness: set with RM_VALD / RM_VALU (the base layer's bottom
// corners), up to the keyboard's limit (50 of 255 on the Corne v4.1, set
// so that all 46 LEDs lit stay within USB power). Bootmagic resets it to
// the limit.
//
// Keys held as a modifier are lit at the same level scaled up to the
// LED's full range (at the limit: 255), so they stand out among the
// layer's keys. Only a few are held at once, so the power stays low.
static uint8_t mod_key_val(void) {
    return (uint16_t)rgb_matrix_get_val() * UINT8_MAX / RGB_MATRIX_MAXIMUM_BRIGHTNESS;
}

// Light the LED under the key at (row, col) at brightness `val`.
static void light_key_val(uint8_t row, uint8_t col, hsv_t hsv, uint8_t val, uint8_t led_min, uint8_t led_max) {
    uint8_t led = g_led_config.matrix_co[row][col];
    if (led == NO_LED) {
        return;
    }
    hsv.v     = val;
    rgb_t rgb = hsv_to_rgb(hsv);
    RGB_MATRIX_INDICATOR_SET_COLOR(led, rgb.r, rgb.g, rgb.b);
}

// The other lights use the set brightness.
static void light_key(uint8_t row, uint8_t col, hsv_t hsv, uint8_t led_min, uint8_t led_max) {
    light_key_val(row, col, hsv, rgb_matrix_get_val(), led_min, led_max);
}

// After a host OS change, only the key of the OS's initial is lit, in
// the OS's color, for OS_ART_MS. Bright like a held modifier, since it
// is a single key. Matrix positions from crkbd/rev4_1 info.json.
static const struct {
    uint8_t row, col;
    hsv_t   color;
} os_keys[HOST_COUNT] = {
    [HOST_MAC]     = {6, 4, {HSV_WHITE}},   // M, right bottom row
    [HOST_IOS]     = {4, 3, {HSV_MAGENTA}}, // I, right top row
    [HOST_WINDOWS] = {0, 2, {HSV_BLUE}},    // W, left top row
    [HOST_LINUX]   = {5, 2, {HSV_YELLOW}},  // L, right home row
    [HOST_ANDROID] = {1, 1, {HSV_GREEN}},   // A, left home row
};

// Even with the brightness at 0, the OS key is lit at least at the
// keyboard's limit, so the detected OS can always be seen.
static void draw_os_key(uint8_t led_min, uint8_t led_max) {
    uint8_t os  = indicator.os < HOST_COUNT ? indicator.os : HOST_MAC;
    uint8_t val = MAX(mod_key_val(), RGB_MATRIX_MAXIMUM_BRIGHTNESS);
    light_key_val(os_keys[os].row, os_keys[os].col, os_keys[os].color, val, led_min, led_max);
}

// Color of the working keys while each layer is on (_BASE: none)
static const hsv_t layer_colors[] = {
    [_SYM] = {HSV_PURPLE},
    [_NUM] = {HSV_GREEN},
    [_NAV] = {HSV_WHITE},
};

// Light every key that does something on `layer`, except plain
// modifiers: the home row mods work on every layer, so they are not
// part of what the layer adds.
static void light_layer_keys(uint8_t layer, uint8_t led_min, uint8_t led_max) {
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            uint16_t keycode = keymap_key_to_keycode(layer, (keypos_t){.row = row, .col = col});
            if (keycode != KC_NO && keycode != KC_TRNS && !IS_MODIFIER_KEYCODE(keycode)) {
                light_key(row, col, layer_colors[layer], led_min, led_max);
            }
        }
    }
}

bool rgb_matrix_indicators_advanced_user(uint8_t led_min, uint8_t led_max) {
    for (uint8_t i = led_min; i < led_max; i++) {
        rgb_matrix_set_color(i, RGB_OFF);
    }

    if (indicator.show_os) {
        draw_os_key(led_min, led_max);
        return false;
    }

    uint8_t layer = get_highest_layer(layer_state);
    if (layer != _BASE && layer < ARRAY_SIZE(layer_colors)) {
        light_layer_keys(layer, led_min, led_max);
    }

    // Keys held as a modifier, over the layer color.
    for (uint8_t row = 0; row < MATRIX_ROWS; row++) {
        for (uint8_t col = 0; col < MATRIX_COLS; col++) {
            if (indicator.mod_keys[row] & (1 << col)) {
                light_key_val(row, col, (hsv_t){HSV_ORANGE}, mod_key_val(), led_min, led_max);
            }
        }
    }

    // Input source last, so it stays visible on every layer.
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
        RM_VALD,   KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,                         KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, RM_VALU,
                                     TO_EISU, TH_TAB,  TH_SPC,                       KC_ENT,  TH_BSPC, TO_KANA
    ),

    // Like the Corne default symbols:
    // - top row:    the _NUM top row with Shift (~ ! @ # $ % ^ & * ( ))
    // - middle row: - = [ ] \ on the right, with the home row mods
    //               (the left hand has the mods alone)
    // - bottom row: the same keys with Shift, under them (_ + { } |)
    [_SYM] = LAYOUT_split_3x6_3_ex2(
        KC_TILD,   KC_EXLM, KC_AT,   KC_HASH, KC_DLR,  KC_PERC, XXXXXXX,    XXXXXXX, KC_CIRC, KC_AMPR, KC_ASTR, KC_LPRN, KC_RPRN, XXXXXXX,
        XXXXXXX,   KC_LCTL, KC_LALT, KC_LGUI, KC_LSFT, XXXXXXX, XXXXXXX,    XXXXXXX, XXXXXXX, HM_MINS, HM_EQL,  HM_LBRC, HM_RBRC, KC_BSLS,
        XXXXXXX,   XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,                      XXXXXXX, KC_UNDS, KC_PLUS, KC_LCBR, KC_RCBR, KC_PIPE,
                                     XXXXXXX, XXXXXXX, XXXXXXX,                      XXXXXXX, XXXXXXX, XXXXXXX
    ),

    // Numbers in the US number row, F-keys under them (home row mods on
    // the F-keys)
    [_NUM] = LAYOUT_split_3x6_3_ex2(
        KC_GRV,    KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    XXXXXXX,    XXXXXXX, KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    XXXXXXX,
        XXXXXXX,   HM_F1,   HM_F2,   HM_F3,   HM_F4,   KC_F5,   XXXXXXX,    XXXXXXX, KC_F6,   HM_F7,   HM_F8,   HM_F9,   HM_F10,  XXXXXXX,
        XXXXXXX,   KC_F11,  KC_F12,  XXXXXXX, XXXXXXX, XXXXXXX,                      XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
                                     XXXXXXX, XXXXXXX, XXXXXXX,                      XXXXXXX, XXXXXXX, XXXXXXX
    ),

    // Arrows in the inverted T of a US keyboard (I = up, J K L = left down
    // right), Home / End beside up, PgUp over PgDn under the index finger.
    // No mods on the arrows, so holding one repeats it.
    [_NAV] = LAYOUT_split_3x6_3_ex2(
        XXXXXXX,   XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,    XXXXXXX, KC_PGUP, KC_HOME, KC_UP,   KC_END,  XXXXXXX, XXXXXXX,
        XXXXXXX,   KC_LCTL, KC_LALT, KC_LGUI, KC_LSFT, XXXXXXX, XXXXXXX,    XXXXXXX, KC_PGDN, KC_LEFT, KC_DOWN, KC_RGHT, XXXXXXX, XXXXXXX,
        XXXXXXX,   XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,                      XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX, XXXXXXX,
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
