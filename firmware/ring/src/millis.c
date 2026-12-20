#include "millis.h"

#include "nrf.h"
#include "nrf_nvic.h"

// RTC1 @ LFCLK/(32+1) ≈ 993 Hz. Treat one tick as 1 ms for button timings.
#define RTC_PRESCALER 32u
#define TICKS_10MS 10u

void millis_init(void) {
  /* SoftDevice owns LFCLK. Do not write NRF_CLOCK here. */
  NRF_RTC1->TASKS_STOP = 1;
  NRF_RTC1->TASKS_CLEAR = 1;
  NRF_RTC1->PRESCALER = RTC_PRESCALER;
  NRF_RTC1->EVTENCLR = 0xFFFFFFFFu;
  NRF_RTC1->INTENCLR = 0xFFFFFFFFu;
  NRF_RTC1->EVENTS_COMPARE[0] = 0;
  NRF_RTC1->CC[0] = TICKS_10MS;
  NRF_RTC1->EVTENSET = RTC_EVTENSET_COMPARE0_Msk;
  NRF_RTC1->INTENSET = RTC_INTENSET_COMPARE0_Msk;
  NRF_RTC1->TASKS_START = 1;
}

void millis_enable_irq(void) {
  sd_nvic_SetPriority(RTC1_IRQn, 6);
  sd_nvic_ClearPendingIRQ(RTC1_IRQn);
  sd_nvic_EnableIRQ(RTC1_IRQn);
}

uint32_t millis(void) {
  return NRF_RTC1->COUNTER & 0xFFFFFFu;
}

uint32_t millis_elapsed(uint32_t then, uint32_t now) {
  return (now - then) & 0xFFFFFFu;
}

void RTC1_IRQHandler(void) {
  if (NRF_RTC1->EVENTS_COMPARE[0]) {
    NRF_RTC1->EVENTS_COMPARE[0] = 0;
    (void)NRF_RTC1->EVENTS_COMPARE[0];
    NRF_RTC1->CC[0] = (NRF_RTC1->COUNTER + TICKS_10MS) & 0xFFFFFFu;
  }
}
