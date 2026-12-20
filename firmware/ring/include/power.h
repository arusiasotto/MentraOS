#pragma once

#include <stdbool.h>
#include <stdint.h>

void power_gpio_buttons(void);
void power_confirm_wake_or_sleep(void);
void power_mark_softdevice(bool enabled);
void power_system_off(void);
bool power_button_down(uint32_t pin);
bool power_any_button_down(void);
