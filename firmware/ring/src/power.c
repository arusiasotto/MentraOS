#include "power.h"

#include "ble_kf.h"
#include "log.h"
#include "millis.h"
#include "nrf.h"
#include "nrf_nvic.h"
#include "nrf_soc.h"
#include "settings.h"

static bool s_softdevice;

static void pin_cfg(uint32_t pin, bool sense_low) {
  uint32_t cnf = (GPIO_PIN_CNF_DIR_Input << GPIO_PIN_CNF_DIR_Pos) |
                 (GPIO_PIN_CNF_INPUT_Connect << GPIO_PIN_CNF_INPUT_Pos) |
                 (GPIO_PIN_CNF_PULL_Pullup << GPIO_PIN_CNF_PULL_Pos) |
                 (GPIO_PIN_CNF_DRIVE_S0S1 << GPIO_PIN_CNF_DRIVE_Pos);
  if (sense_low) {
    cnf |= (GPIO_PIN_CNF_SENSE_Low << GPIO_PIN_CNF_SENSE_Pos);
  } else {
    cnf |= (GPIO_PIN_CNF_SENSE_Disabled << GPIO_PIN_CNF_SENSE_Pos);
  }
  NRF_GPIO->PIN_CNF[pin] = cnf;
}

void power_gpio_buttons(void) {
  pin_cfg(PIN_BTN_PRIMARY, false);
  pin_cfg(PIN_BTN_UP, false);
  pin_cfg(PIN_BTN_DOWN, false);
}

bool power_button_down(uint32_t pin) {
  return (NRF_GPIO->IN & (1u << pin)) == 0;
}

bool power_any_button_down(void) {
  return power_button_down(PIN_BTN_PRIMARY) || power_button_down(PIN_BTN_UP) ||
         power_button_down(PIN_BTN_DOWN);
}

void power_mark_softdevice(bool enabled) {
  s_softdevice = enabled;
}

static void stop_app_timers(void) {
  NRF_RTC1->TASKS_STOP = 1;
  NRF_RTC1->INTENCLR = RTC_INTENCLR_COMPARE0_Msk;
  (void)sd_nvic_DisableIRQ(RTC1_IRQn);
}

static void configure_button_wake(void) {
  static uint8_t const pins[BUTTON_COUNT] = {PIN_BTN_PRIMARY, PIN_BTN_UP, PIN_BTN_DOWN};

  /* Sense must be off while lines are still low, or DETECT sticks high. */
  pin_cfg(PIN_BTN_PRIMARY, false);
  pin_cfg(PIN_BTN_UP, false);
  pin_cfg(PIN_BTN_DOWN, false);

  while (power_any_button_down()) {
  }
  for (volatile uint32_t i = 0; i < 50000u; i++) {
  }

  /* Clear stale latched levels before arming SENSE. */
  NRF_GPIO->LATCH = 0xFFFFFFFFu;

  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    pin_cfg(pins[i], true);
  }
}

void power_system_off(void) {
#if BRINGUP
  LOG("systemoff blocked (BRINGUP=1)");
  return;
#endif
  LOG("systemoff");

  if (s_softdevice) {
    ble_kf_shutdown();
  }
  stop_app_timers();

  configure_button_wake();

  if (s_softdevice) {
    uint32_t const err = sd_power_system_off();
    if (err != NRF_SUCCESS) {
      LOG("sd_power_system_off %u", (unsigned)err);
    }
  }
  /* SoftDevice path should not return. Fallback when SD is off. */
  NRF_POWER->SYSTEMOFF = POWER_SYSTEMOFF_SYSTEMOFF_Enter;
  for (;;) {
  }
}

void power_confirm_wake_or_sleep(void) {
  uint32_t const rr = NRF_POWER->RESETREAS;
  NRF_POWER->RESETREAS = rr;

  if ((rr & POWER_RESETREAS_OFF_Msk) == 0) {
    return;
  }

  uint32_t const start = millis();
  uint32_t held_start = 0;
  int holding = 0;
  for (;;) {
    uint32_t const now = millis();
    if (power_any_button_down()) {
      if (!holding) {
        holding = 1;
        held_start = now;
      }
      if (millis_elapsed(held_start, now) >= POWER_ON_MS) {
        LOG("wake hold ok rr=0x%x", (unsigned)rr);
        return;
      }
    } else {
      holding = 0;
    }
    if (millis_elapsed(start, now) >= (POWER_ON_MS + 400u)) {
#if !BRINGUP
      power_system_off();
#endif
      return;
    }
  }
}
