#pragma once

#include <stdint.h>

void millis_init(void);
void millis_enable_irq(void);
uint32_t millis(void);
uint32_t millis_elapsed(uint32_t then, uint32_t now);
