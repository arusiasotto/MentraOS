/* SoftDevice-free BLE advertiser. Enough to show MentraRing in nRF Connect. */
#include <stdint.h>
#include <string.h>

#include "nrf.h"
#include "rtt.h"

#define ADV_NAME "MentraRing"
#define MARKER_ADDR ((volatile uint32_t *)0x20002400u)
#define MARKER_ADV 0x41445621u /* ADV! */

static uint8_t s_pdu[40] __attribute__((aligned(4)));

static void hfclk_start(void) {
  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0;
  NRF_CLOCK->TASKS_HFCLKSTART = 1;
  uint32_t spins = 0;
  while (NRF_CLOCK->EVENTS_HFCLKSTARTED == 0 && spins < 4000000u) {
    spins++;
  }
}

static void delay_ms(uint32_t ms) {
  while (ms--) {
    for (uint32_t i = 0; i < 4000u; i++) {
      __NOP();
    }
  }
}

static void radio_init(void) {
  NRF_RADIO->MODE = RADIO_MODE_MODE_Ble_1Mbit << RADIO_MODE_MODE_Pos;
  NRF_RADIO->TXPOWER = RADIO_TXPOWER_TXPOWER_Pos4dBm << RADIO_TXPOWER_TXPOWER_Pos;
  NRF_RADIO->PCNF0 = (1u << RADIO_PCNF0_S0LEN_Pos) | (8u << RADIO_PCNF0_LFLEN_Pos);
  NRF_RADIO->PCNF1 = (37u << RADIO_PCNF1_MAXLEN_Pos) | (3u << RADIO_PCNF1_BALEN_Pos) |
                     (RADIO_PCNF1_ENDIAN_Little << RADIO_PCNF1_ENDIAN_Pos) |
                     (RADIO_PCNF1_WHITEEN_Enabled << RADIO_PCNF1_WHITEEN_Pos);
  NRF_RADIO->PREFIX0 = 0x8e;
  NRF_RADIO->BASE0 = 0x89bed600u;
  NRF_RADIO->TXADDRESS = 0;
  NRF_RADIO->CRCCNF = (3u << RADIO_CRCCNF_LEN_Pos) | (RADIO_CRCCNF_SKIPADDR_Skip << RADIO_CRCCNF_SKIPADDR_Pos);
  NRF_RADIO->CRCPOLY = 0x00065b;
  NRF_RADIO->CRCINIT = 0x555555;
  NRF_RADIO->TIFS = 150;
  NRF_RADIO->PACKETPTR = (uint32_t)s_pdu;
}

static void build_pdu(void) {
  static char const name[] = ADV_NAME;
  uint32_t const a0 = NRF_FICR->DEVICEADDR[0];
  uint32_t const a1 = NRF_FICR->DEVICEADDR[1];

  memset(s_pdu, 0, sizeof(s_pdu));
  s_pdu[0] = 0x42; /* ADV_NONCONN_IND, random address */
  s_pdu[2] = (uint8_t)a0;
  s_pdu[3] = (uint8_t)(a0 >> 8);
  s_pdu[4] = (uint8_t)(a0 >> 16);
  s_pdu[5] = (uint8_t)(a0 >> 24);
  s_pdu[6] = (uint8_t)a1;
  s_pdu[7] = (uint8_t)((a1 >> 8) | 0xc0);
  s_pdu[8] = 2;
  s_pdu[9] = 0x01;
  s_pdu[10] = 0x06;
  s_pdu[11] = (uint8_t)(1u + sizeof(name) - 1u);
  s_pdu[12] = 0x09;
  memcpy(&s_pdu[13], name, sizeof(name) - 1u);
  s_pdu[1] = (uint8_t)(6u + 3u + 2u + (sizeof(name) - 1u));
}

static void tx_on(uint8_t freq_mhz_off, uint8_t channel) {
  NRF_RADIO->FREQUENCY = freq_mhz_off;
  NRF_RADIO->DATAWHITEIV = channel;

  NRF_RADIO->EVENTS_DISABLED = 0;
  NRF_RADIO->EVENTS_READY = 0;
  NRF_RADIO->EVENTS_END = 0;
  NRF_RADIO->TASKS_TXEN = 1;
  while (NRF_RADIO->EVENTS_READY == 0) {
  }
  NRF_RADIO->TASKS_START = 1;
  while (NRF_RADIO->EVENTS_END == 0) {
  }
  NRF_RADIO->TASKS_DISABLE = 1;
  while (NRF_RADIO->EVENTS_DISABLED == 0) {
  }
}

int main(void) {
  *MARKER_ADDR = MARKER_ADV;
  rtt_init();
  hfclk_start();
  radio_init();
  build_pdu();
  rtt_printf("adv test %s hfclk=0x%x\n", ADV_NAME, (unsigned)NRF_CLOCK->HFCLKSTAT);

  for (;;) {
    tx_on(2, 37);
    tx_on(26, 38);
    tx_on(80, 39);
    delay_ms(100);
  }
}
