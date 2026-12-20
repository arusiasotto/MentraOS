#pragma once

#include <stdint.h>

// =============================================================================
// Mentra ring firmware — nRF52805-CAAA
// Speaks the same GATT as firmware/keyfob and KeyfobProtocol.kt so the Mentra
// App pairs it as "XIAO Keyfob" with no phone changes.
// =============================================================================
// Phone driver:
//   mobile/modules/bluetooth-sdk/android/.../controllers/keyfob/KeyfobProtocol.kt
// Keep UUIDs, opcodes, and framing in lockstep with that file.
// =============================================================================

#define ADV_NAME_PREFIX "Keyfob"

#define KF_SERVICE_UUID_BYTES \
  {0x20, 0xE0, 0x80, 0x4E, 0x5D, 0x6A, 0x03, 0x9B, 0x7A, 0x4C, 0x1E, 0x8F, 0x20, 0xC5, 0xB2, 0xD4}
#define KF_CTRL_UUID_BYTES \
  {0x21, 0xE0, 0x80, 0x4E, 0x5D, 0x6A, 0x03, 0x9B, 0x7A, 0x4C, 0x1E, 0x8F, 0x20, 0xC5, 0xB2, 0xD4}
#define KF_EVT_UUID_BYTES \
  {0x22, 0xE0, 0x80, 0x4E, 0x5D, 0x6A, 0x03, 0x9B, 0x7A, 0x4C, 0x1E, 0x8F, 0x20, 0xC5, 0xB2, 0xD4}

// Nordic vs-UUID 16-bit slot is bytes 12–13 of the LE 128-bit value (time_low).
#define KF_UUID16 0xC520

#define HDR_LEN 4u

#define CMD_LED 0x01u
#define CMD_PING 0x02u

#define EVT_ACK 0x80u
#define EVT_BATTERY 0x81u
#define EVT_READY 0x82u
#define EVT_GESTURE 0x83u

#define GESTURE_HOLD 0x01u
#define GESTURE_SINGLE_TAP 0x02u
#define GESTURE_DOUBLE_TAP 0x03u
#define GESTURE_SWIPE_UP 0x04u
#define GESTURE_SWIPE_DOWN 0x05u

// Fabricated ring: KEY_C G4, KEY_U G3, KEY_D G5, SNS F5. Up/down are arbitrary;
// swap these two pins if the worn orientation feels inverted.
#define PIN_BTN_PRIMARY 16u  // P0.16 / G4
#define PIN_BTN_UP 18u       // P0.18 / G3
#define PIN_BTN_DOWN 12u     // P0.12 / G5
#define PIN_SNS 4u           // P0.04 / AIN2 / F5

#define BUTTON_PRIMARY 0u
#define BUTTON_UP 1u
#define BUTTON_DOWN 2u
#define BUTTON_COUNT 3u

#define DEBOUNCE_MS 30u
#define LONG_PRESS_MS 400u
#define DOUBLE_TAP_MS 300u
#define BATTERY_PERIOD_MS 30000u

/* 1 = never SYSTEMOFF (keeps SWD alive, always advertises). Turn off for shipping. */
#define BRINGUP 1

#if BRINGUP
#define POWER_OFF_MS 0u
#else
#define POWER_OFF_MS 10000u
#endif
#define POWER_ON_MS 1000u
#define PAIRING_HOLD_MS 2000u
#define PAIRING_DURATION_MS 90000u
/* 0 = stay awake for bring-up (3 min auto sleep hid the ring from scans). */
#define IDLE_SLEEP_MS 0u

#define TX_POWER_DBM 4

// Must match ld/nrf52805_s112.ld RAM ORIGIN. S112 + 3 vs UUIDs + attr table.
#define APP_RAM_BASE 0x20002400UL

#define CONN_CFG_TAG 1u

#define ADV_INTERVAL_FAST 32u   // 20 ms
#define ADV_INTERVAL_SLOW 244u  // 152.5 ms
