#pragma once

// ============================================================
// Tap-hold (home row mods and thumb layer-taps)
// https://docs.qmk.fm/tap_hold
// ZMK equivalents are noted for a future move to ZMK.
// ============================================================

// A key held longer than this settles as hold.            (ZMK: tapping-term-ms)
#define TAPPING_TERM 200

// A key pressed and released while a tap-hold key is held
// settles the tap-hold key as hold, without waiting.      (ZMK: flavor = "balanced")
#define PERMISSIVE_HOLD

// Same-hand rolls settle as taps. Handedness is defined by
// chordal_hold_layout in keymap.c.                         (ZMK: hold-trigger-key-positions)
#define CHORDAL_HOLD

// A tap-hold key pressed within this time after the previous
// key settles as tap, which avoids misfires while typing. (ZMK: require-prior-idle-ms)
#define FLOW_TAP_TERM 150

// ============================================================
// Split: send what the LEDs show from the USB side to the other
// half (see keymap.c). Changing these changes what the halves
// exchange, so both halves must be flashed.
// ============================================================
// The input source / Caps Lock indicator state
#define SPLIT_TRANSACTION_IDS_USER USER_SYNC_INDICATOR
// The active layer, to light that layer's keys on both halves
#define SPLIT_LAYER_STATE_ENABLE
