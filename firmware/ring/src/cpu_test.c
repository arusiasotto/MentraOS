#include "nrf.h"
#include "rtt.h"

int main(void) {
  *(volatile uint32_t *)0x20000100 = 0x4D454E54u;
  NRF_POWER->RAM[0].POWERSET = 0xFFFFFFFFu;
  NRF_POWER->RAM[1].POWERSET = 0xFFFFFFFFu;
  NRF_POWER->RAM[2].POWERSET = 0xFFFFFFFFu;
  *(volatile uint32_t *)0x20002400 = 0xC0DEC0DEu;

  rtt_init();

  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0;
  NRF_CLOCK->TASKS_HFCLKSTART = 1;

  uint32_t spins = 0;
  while (NRF_CLOCK->EVENTS_HFCLKSTARTED == 0 && spins < 4000000u) {
    spins++;
  }

  uint32_t const started = NRF_CLOCK->EVENTS_HFCLKSTARTED;
  uint32_t const stat = NRF_CLOCK->HFCLKSTAT;
  uint32_t const run = NRF_CLOCK->HFCLKRUN;
  *(volatile uint32_t *)0x20000110 = started;
  *(volatile uint32_t *)0x20000114 = stat;
  *(volatile uint32_t *)0x20000118 = spins;
  *(volatile uint32_t *)0x2000011C = run;

  rtt_printf("hfxo started=%u stat=0x%x run=%u spins=%u\n",
             (unsigned)started, (unsigned)stat, (unsigned)run, (unsigned)spins);
  if (started && (stat & CLOCK_HFCLKSTAT_SRC_Msk)) {
    rtt_printf("crystal OK (HFXO running)\n");
  } else {
    rtt_printf("crystal FAIL (HFXO did not start)\n");
  }

  for (;;) {
    *(volatile uint32_t *)0x20000104 = *(volatile uint32_t *)0x20000104 + 1u;
  }
}
