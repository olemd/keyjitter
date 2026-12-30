// Defaults. Override any of these with -DNAME=value to cmake (see README).
#pragma once

// --- Timing, microseconds -------------------------------------------------
// Fixed look-ahead before a press may be emitted. Should exceed your normal
// dwell time, so the real release is already known when the press goes out.
#ifndef KJ_BASE_DELAY_US
#define KJ_BASE_DELAY_US 120000
#endif
// Presses only leave on ticks of a free-running random clock.
#ifndef KJ_SLOT_MIN_US
#define KJ_SLOT_MIN_US 40000
#endif
#ifndef KJ_SLOT_MAX_US
#define KJ_SLOT_MAX_US 100000
#endif
// Synthetic dwell. Keep max well below the OS auto-repeat delay (~250 ms+).
#ifndef KJ_DWELL_MIN_US
#define KJ_DWELL_MIN_US 50000
#endif
#ifndef KJ_DWELL_MAX_US
#define KJ_DWELL_MAX_US 110000
#endif
// Gap between modifier and key inside one slot, e.g. Shift then A.
#ifndef KJ_GAP_MIN_US
#define KJ_GAP_MIN_US 3000
#endif
#ifndef KJ_GAP_MAX_US
#define KJ_GAP_MAX_US 15000
#endif
// Extra random delay on release when a key was genuinely held down.
#ifndef KJ_HOLD_TAIL_MAX_US
#define KJ_HOLD_TAIL_MAX_US 60000
#endif
// When the oldest queued press is older than this, tick at SLOT_MIN.
#ifndef KJ_CATCHUP_US
#define KJ_CATCHUP_US 400000
#endif

// Batch mode: hold everything until you pause this long, then replay the lot
// with fresh timing. This is what hides the rhythm between keys. 0 = off
// (much lower latency, but the rhythm leaks; see README).
#ifndef KJ_BATCH_IDLE_US
#define KJ_BATCH_IDLE_US 250000
#endif
// Never hold a batch longer than this, even if you keep typing.
#ifndef KJ_BATCH_MAX_US
#define KJ_BATCH_MAX_US 1500000
#endif

// --- Toggle hotkey: hold all TOGGLE_MODS, tap TOGGLE_KEY -------------------
#ifndef KJ_TOGGLE_MODS
#define KJ_TOGGLE_MODS 0x11   // HID modifier bits: LeftCtrl | RightCtrl
#endif
#ifndef KJ_TOGGLE_KEY
#define KJ_TOGGLE_KEY 0x29    // HID usage: Escape
#endif
#ifndef KJ_START_ENABLED
#define KJ_START_ENABLED 1
#endif

// --- Hardware: Adafruit Feather RP2040 USB Host ----------------------------
#ifndef KJ_HOST_DP_PIN
#define KJ_HOST_DP_PIN 16     // D- must be the next GPIO (17)
#endif
#ifndef KJ_HOST_5V_PIN
#define KJ_HOST_5V_PIN 18     // -1 if VBUS is always on
#endif
#ifndef KJ_LED_PIN
#define KJ_LED_PIN 13         // lit = protection on; -1 for none
#endif

// --- USB identity. 0xCAFE is a test VID: fine privately, not for sale ------
#ifndef KJ_USB_VID
#define KJ_USB_VID 0xCAFE
#endif
#ifndef KJ_USB_PID
#define KJ_USB_PID 0x4B4A
#endif
