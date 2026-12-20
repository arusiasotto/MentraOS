#include "rtt.h"

#include <stdarg.h>
#include <string.h>

#define UP_SIZE 512
#define DOWN_SIZE 16

typedef struct {
  const char *sName;
  char *pBuffer;
  unsigned SizeOfBuffer;
  unsigned WrOff;
  unsigned RdOff;
  unsigned Flags;
} rtt_buf_t;

typedef struct {
  char acID[16];
  int MaxNumUpBuffers;
  int MaxNumDownBuffers;
  rtt_buf_t aUp[1];
  rtt_buf_t aDown[1];
} rtt_cb_t;

static char s_up[UP_SIZE];
static char s_down[DOWN_SIZE];
rtt_cb_t _SEGGER_RTT __attribute__((used)) = {
    .acID = "SEGGER RTT",
    .MaxNumUpBuffers = 1,
    .MaxNumDownBuffers = 1,
};

static void rtt_write(char const *data, unsigned len) {
  rtt_buf_t *b = &_SEGGER_RTT.aUp[0];
  unsigned wr = b->WrOff;
  unsigned const rd = b->RdOff;
  unsigned const size = b->SizeOfBuffer;
  while (len--) {
    unsigned next = wr + 1;
    if (next >= size) {
      next = 0;
    }
    if (next == rd) {
      break;
    }
    b->pBuffer[wr] = *data++;
    wr = next;
  }
  b->WrOff = wr;
}

void rtt_init(void) {
  memset(&_SEGGER_RTT, 0, sizeof(_SEGGER_RTT));
  memcpy(_SEGGER_RTT.acID, "SEGGER RTT", 11);
  _SEGGER_RTT.MaxNumUpBuffers = 1;
  _SEGGER_RTT.MaxNumDownBuffers = 1;
  _SEGGER_RTT.aUp[0].sName = "Terminal";
  _SEGGER_RTT.aUp[0].pBuffer = s_up;
  _SEGGER_RTT.aUp[0].SizeOfBuffer = UP_SIZE;
  _SEGGER_RTT.aDown[0].sName = "Terminal";
  _SEGGER_RTT.aDown[0].pBuffer = s_down;
  _SEGGER_RTT.aDown[0].SizeOfBuffer = DOWN_SIZE;
}

static void put_str(char const *s) {
  rtt_write(s, (unsigned)strlen(s));
}

static void put_uint(unsigned v, unsigned base, int width) {
  char tmp[16];
  char const *digits = "0123456789abcdef";
  int n = 0;
  if (v == 0) {
    tmp[n++] = '0';
  }
  while (v && n < (int)sizeof(tmp)) {
    tmp[n++] = digits[v % base];
    v /= base;
  }
  while (width > n) {
    char z = '0';
    rtt_write(&z, 1);
    width--;
  }
  while (n--) {
    rtt_write(&tmp[n], 1);
  }
}

void rtt_printf(char const *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  for (char const *p = fmt; *p; p++) {
    if (*p != '%') {
      rtt_write(p, 1);
      continue;
    }
    p++;
    int width = 0;
    if (*p == '0') {
      p++;
    }
    while (*p >= '0' && *p <= '9') {
      width = width * 10 + (*p - '0');
      p++;
    }
    switch (*p) {
      case 's': {
        char const *s = va_arg(ap, char *);
        put_str(s ? s : "(null)");
        break;
      }
      case 'u':
      case 'd':
        put_uint(va_arg(ap, unsigned), 10, width);
        break;
      case 'x':
      case 'X':
        put_uint(va_arg(ap, unsigned), 16, width);
        break;
      case 'c': {
        char c = (char)va_arg(ap, int);
        rtt_write(&c, 1);
        break;
      }
      case '%':
        rtt_write(p, 1);
        break;
      default:
        rtt_write(p, 1);
        break;
    }
  }
  va_end(ap);
}
