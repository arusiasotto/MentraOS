#include "buttons.h"

#include <string.h>

#include "log.h"
#include "power.h"
#include "settings.h"

typedef struct {
  uint8_t pin;
  uint8_t id;
  int last_level;
  int pressed;
  uint32_t last_change_ms;
  uint32_t press_start_ms;
  uint32_t last_release_ms;
  uint8_t tap_count;
  int long_sent;
} button_state_t;

static button_state_t s_buttons[BUTTON_COUNT];
static buttons_cb_t s_cb;
static int s_pairing_sent;

static uint8_t gesture_for(uint8_t button_id) {
  if (button_id == BUTTON_UP) {
    return GESTURE_SWIPE_UP;
  }
  if (button_id == BUTTON_DOWN) {
    return GESTURE_SWIPE_DOWN;
  }
  return GESTURE_SINGLE_TAP;
}

static void emit_gesture(uint8_t gesture, uint8_t button_id) {
  if (s_cb.gesture) {
    s_cb.gesture(gesture, button_id);
  }
}

static void emit_activity(void) {
  if (s_cb.activity) {
    s_cb.activity();
  }
}

void buttons_init(buttons_cb_t const *cb) {
  if (cb) {
    s_cb = *cb;
  } else {
    memset(&s_cb, 0, sizeof(s_cb));
  }

  uint8_t const pins[BUTTON_COUNT] = {PIN_BTN_PRIMARY, PIN_BTN_UP, PIN_BTN_DOWN};
  memset(s_buttons, 0, sizeof(s_buttons));
  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    s_buttons[i].pin = pins[i];
    s_buttons[i].id = i;
    s_buttons[i].last_level = power_button_down(pins[i]) ? 1 : 0;
  }
}

void buttons_poll(uint32_t now_ms, int connected) {
  int both_sides = 1;

  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    button_state_t *b = &s_buttons[i];
    int const level = power_button_down(b->pin) ? 1 : 0;
    if (level != b->last_level) {
      b->last_change_ms = now_ms;
      b->last_level = level;
    }
    if ((now_ms - b->last_change_ms) < DEBOUNCE_MS) {
      if (b->id != BUTTON_PRIMARY && !b->pressed) {
        both_sides = 0;
      }
      continue;
    }

    if (level && !b->pressed) {
      b->pressed = 1;
      b->press_start_ms = now_ms;
      b->long_sent = 0;
      emit_activity();
      if (!connected) {
        LOG("btn %u down (not linked)", (unsigned)b->id);
      }
    } else if (!level && b->pressed) {
      b->pressed = 0;
      emit_activity();
      if (!b->long_sent && connected) {
        if (b->id == BUTTON_PRIMARY) {
          b->tap_count = (uint8_t)(b->tap_count + 1);
          b->last_release_ms = now_ms;
          if (b->tap_count >= 2) {
            emit_gesture(GESTURE_DOUBLE_TAP, b->id);
            b->tap_count = 0;
          }
        } else {
          emit_gesture(gesture_for(b->id), b->id);
        }
      }
    }

    if (b->pressed && !b->long_sent && (now_ms - b->press_start_ms) >= LONG_PRESS_MS) {
      b->long_sent = 1;
      b->tap_count = 0;
      if (connected) {
        uint8_t const g =
            (b->id == BUTTON_PRIMARY) ? GESTURE_HOLD : gesture_for(b->id);
        emit_gesture(g, b->id);
      }
    }

    if (!b->pressed && b->tap_count == 1 &&
        (now_ms - b->last_release_ms) >= DOUBLE_TAP_MS) {
      if (connected) {
        emit_gesture(GESTURE_SINGLE_TAP, b->id);
      }
      b->tap_count = 0;
    }

    if (b->id != BUTTON_PRIMARY && !b->pressed) {
      both_sides = 0;
    }
  }

  button_state_t const *primary = &s_buttons[BUTTON_PRIMARY];
  if (POWER_OFF_MS > 0u && primary->pressed &&
      (now_ms - primary->press_start_ms) >= POWER_OFF_MS) {
    if (s_cb.power_off) {
      s_cb.power_off();
    }
  }

  if (!connected && both_sides && s_buttons[BUTTON_UP].pressed &&
      s_buttons[BUTTON_DOWN].pressed) {
    uint32_t const held_up = now_ms - s_buttons[BUTTON_UP].press_start_ms;
    uint32_t const held_down = now_ms - s_buttons[BUTTON_DOWN].press_start_ms;
    uint32_t const held = held_up < held_down ? held_up : held_down;
    if (held >= PAIRING_HOLD_MS && !s_pairing_sent && s_cb.pairing) {
      s_pairing_sent = 1;
      s_cb.pairing();
    }
  } else {
    s_pairing_sent = 0;
  }
}
