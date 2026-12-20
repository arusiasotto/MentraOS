#include "battery.h"

#include "nrf.h"
#include "settings.h"

void battery_init(void) {
  NRF_GPIO->PIN_CNF[PIN_SNS] = (GPIO_PIN_CNF_DIR_Input << GPIO_PIN_CNF_DIR_Pos) |
                               (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos) |
                               (GPIO_PIN_CNF_PULL_Disabled << GPIO_PIN_CNF_PULL_Pos);
}

uint8_t battery_percent(void) {
  NRF_SAADC->RESOLUTION = (SAADC_RESOLUTION_VAL_12bit << SAADC_RESOLUTION_VAL_Pos);
  NRF_SAADC->ENABLE = (SAADC_ENABLE_ENABLE_Enabled << SAADC_ENABLE_ENABLE_Pos);
  NRF_SAADC->CH[0].PSELP = (SAADC_CH_PSELP_PSELP_AnalogInput2 << SAADC_CH_PSELP_PSELP_Pos);
  NRF_SAADC->CH[0].PSELN = (SAADC_CH_PSELN_PSELN_NC << SAADC_CH_PSELN_PSELN_Pos);
  NRF_SAADC->CH[0].CONFIG =
      (SAADC_CH_CONFIG_RESP_Bypass << SAADC_CH_CONFIG_RESP_Pos) |
      (SAADC_CH_CONFIG_RESN_Bypass << SAADC_CH_CONFIG_RESN_Pos) |
      (SAADC_CH_CONFIG_GAIN_Gain1_6 << SAADC_CH_CONFIG_GAIN_Pos) |
      (SAADC_CH_CONFIG_REFSEL_Internal << SAADC_CH_CONFIG_REFSEL_Pos) |
      (SAADC_CH_CONFIG_TACQ_10us << SAADC_CH_CONFIG_TACQ_Pos) |
      (SAADC_CH_CONFIG_MODE_SE << SAADC_CH_CONFIG_MODE_Pos);

  int16_t sample = 0;
  NRF_SAADC->RESULT.PTR = (uint32_t)&sample;
  NRF_SAADC->RESULT.MAXCNT = 1;

  NRF_SAADC->EVENTS_CALIBRATEDONE = 0;
  NRF_SAADC->TASKS_CALIBRATEOFFSET = 1;
  while (NRF_SAADC->EVENTS_CALIBRATEDONE == 0) {
  }
  NRF_SAADC->EVENTS_CALIBRATEDONE = 0;

  NRF_SAADC->EVENTS_STARTED = 0;
  NRF_SAADC->TASKS_START = 1;
  while (NRF_SAADC->EVENTS_STARTED == 0) {
  }

  NRF_SAADC->EVENTS_END = 0;
  NRF_SAADC->TASKS_SAMPLE = 1;
  while (NRF_SAADC->EVENTS_END == 0) {
  }

  NRF_SAADC->TASKS_STOP = 1;
  NRF_SAADC->ENABLE = 0;
  NRF_SAADC->CH[0].PSELP = 0;

  if (sample < 0) {
    sample = 0;
  }

  // 12-bit, gain 1/6, 0.6 V ref → 3.6 V full scale. 1 MΩ/1 MΩ: Vbat = 2 × Vadc.
  uint32_t const mv = ((uint32_t)sample * 7200u) / 4095u;
  if (mv >= 4150u) {
    return 100;
  }
  if (mv <= 3300u) {
    return 0;
  }
  return (uint8_t)(((mv - 3300u) * 100u) / 850u);
}
