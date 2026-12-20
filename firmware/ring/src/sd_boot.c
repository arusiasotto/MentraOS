#include "nrf.h"
#include "rtt.h"

#define MARKER_ADDR ((volatile uint32_t *)0x20002400u)
#define MARKER_BOOT 0x424F4F54u /* BOOT */

int main(void) {
  *MARKER_ADDR = MARKER_BOOT;
  NRF_POWER->RESETREAS = 0xFFFFFFFFu;
  rtt_init();
  rtt_printf("sd boot ok\n");
  for (;;) {
  }
}
