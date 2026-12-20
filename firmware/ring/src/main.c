#include "battery.h"
#include "ble_kf.h"
#include "buttons.h"
#include "log.h"
#include "millis.h"
#include "nrf.h"
#include "nrf_soc.h"
#include "power.h"
#include "settings.h"

static uint32_t s_last_activity;
static uint32_t s_last_battery;
static uint32_t s_pairing_start;
static int s_pairing;

static void on_activity(void) {
  s_last_activity = millis();
}

static void on_gesture(uint8_t gesture, uint8_t button_id) {
  ble_kf_send_gesture(gesture, button_id);
}

static void on_pairing(void) {
  s_pairing = 1;
  s_pairing_start = millis();
  s_last_activity = s_pairing_start;
  LOG("pairing mode");
  ble_kf_advertise(true);
}

static void on_power_off(void) {
  ble_kf_shutdown();
  power_system_off();
}

int main(void) {
  __enable_irq();
  log_init();
  power_gpio_buttons();

  uint32_t const resetreas = NRF_POWER->RESETREAS;
  NRF_POWER->RESETREAS = resetreas;
  LOG("mentra ring nRF52805 rr=0x%x", (unsigned)resetreas);

  battery_init();
  buttons_cb_t const cb = {
      .gesture = on_gesture,
      .pairing = on_pairing,
      .power_off = on_power_off,
      .activity = on_activity,
  };
  buttons_init(&cb);

  ble_kf_init();
  power_mark_softdevice(true);
  /* SoftDevice enable can clobber PIN_CNF; re-apply before polling buttons. */
  power_gpio_buttons();
  millis_init();
  millis_enable_irq();

  s_last_activity = millis();
  s_last_battery = s_last_activity;
  on_pairing();

  for (;;) {
    ble_kf_process();
    uint32_t const now = millis();
    int const connected = ble_kf_is_connected() ? 1 : 0;
    buttons_poll(now, connected);

    if (connected) {
      s_pairing = 0;
      s_last_activity = now;
      if (millis_elapsed(s_last_battery, now) >= BATTERY_PERIOD_MS) {
        s_last_battery = now;
        ble_kf_send_battery(battery_percent());
      }
    }

    ble_kf_maintain(now);

    if (s_pairing) {
      if (millis_elapsed(s_pairing_start, now) >= PAIRING_DURATION_MS) {
        s_pairing = 0;
        s_last_activity = now;
        LOG("pairing timeout");
      }
    }

    if (IDLE_SLEEP_MS > 0u && !connected &&
        millis_elapsed(s_last_activity, now) >= IDLE_SLEEP_MS) {
      power_system_off();
    }

    /* S112 sd_app_evt_wait() ignores RTC1. WFI returns on the 10 ms tick
     * and on SoftDevice radio IRQs (trampolined in ram_on.S). */
    __WFI();
  }
}
