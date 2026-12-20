#pragma once

#include <stdint.h>

typedef struct {
  void (*gesture)(uint8_t gesture, uint8_t button_id);
  void (*pairing)(void);
  void (*power_off)(void);
  void (*activity)(void);
} buttons_cb_t;

void buttons_init(buttons_cb_t const *cb);
void buttons_poll(uint32_t now_ms, int connected);
