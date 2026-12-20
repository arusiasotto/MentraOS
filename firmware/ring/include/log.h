#pragma once

#include <stdint.h>

#include "rtt.h"

void log_init(void);

#define LOG(fmt, ...) rtt_printf(fmt "\n", ##__VA_ARGS__)

#define ERR_CHK(expr)                                                         \
  do {                                                                        \
    uint32_t const _err = (expr);                                             \
    if (_err != 0) {                                                          \
      rtt_printf("ERR %s:%d %u\n", __FILE__, __LINE__, (unsigned)_err);       \
      for (;;) {                                                              \
      }                                                                       \
    }                                                                         \
  } while (0)
