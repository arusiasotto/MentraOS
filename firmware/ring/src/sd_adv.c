/* S112 advertiser. Same name as the bare-metal beacon so nRF Connect can compare. */
#include <stddef.h>
#include <string.h>

#include "ble.h"
#include "ble_gap.h"
#include "log.h"
#include "nrf.h"
#include "nrf_error.h"
#include "nrf_nvic.h"
#include "nrf_sdm.h"
#include "nrf_soc.h"
#include "settings.h"

nrf_nvic_state_t nrf_nvic_state;

#define EVT_BUF_LEN BLE_EVT_LEN_MAX(BLE_GATT_ATT_MTU_DEFAULT)
#define ADV_NAME "MentraRing"

static uint8_t s_evt_buf[EVT_BUF_LEN] __attribute__((aligned(4)));
static uint8_t s_adv_handle = BLE_GAP_ADV_SET_HANDLE_NOT_SET;
static uint8_t s_adv[BLE_GAP_ADV_SET_DATA_SIZE_MAX];
static uint16_t s_conn = BLE_CONN_HANDLE_INVALID;

static volatile uint32_t s_heart[8];

static void fault(uint32_t id, uint32_t pc, uint32_t info) {
  s_heart[0] = 0x464C5431u;
  s_heart[1] = id;
  s_heart[2] = pc;
  s_heart[3] = info;
  rtt_printf("SD FAULT id=%u pc=%08x info=%08x\n", (unsigned)id, (unsigned)pc, (unsigned)info);
  for (;;) {
  }
}

static void set_addr(void) {
  ble_gap_addr_t addr;
  memset(&addr, 0, sizeof(addr));
  uint32_t const a0 = NRF_FICR->DEVICEADDR[0];
  uint32_t const a1 = NRF_FICR->DEVICEADDR[1];
  addr.addr_type = BLE_GAP_ADDR_TYPE_RANDOM_STATIC;
  addr.addr[0] = (uint8_t)a0;
  addr.addr[1] = (uint8_t)(a0 >> 8);
  addr.addr[2] = (uint8_t)(a0 >> 16);
  addr.addr[3] = (uint8_t)(a0 >> 24);
  addr.addr[4] = (uint8_t)a1;
  addr.addr[5] = (uint8_t)((a1 >> 8) | 0xc0);
  ERR_CHK(sd_ble_gap_addr_set(&addr));
  LOG("addr %02x:%02x:%02x:%02x:%02x:%02x", addr.addr[5], addr.addr[4], addr.addr[3],
      addr.addr[2], addr.addr[1], addr.addr[0]);
}

static void advertise(void) {
  static char const name[] = ADV_NAME;
  s_adv[0] = 2;
  s_adv[1] = 0x01;
  s_adv[2] = 0x06;
  s_adv[3] = (uint8_t)(1u + sizeof(name) - 1u);
  s_adv[4] = 0x09;
  memcpy(&s_adv[5], name, sizeof(name) - 1);

  ble_gap_adv_data_t data;
  memset(&data, 0, sizeof(data));
  data.adv_data.p_data = s_adv;
  data.adv_data.len = (uint16_t)(5u + (sizeof(name) - 1u));

  ble_gap_adv_params_t params;
  memset(&params, 0, sizeof(params));
  params.properties.type = BLE_GAP_ADV_TYPE_CONNECTABLE_SCANNABLE_UNDIRECTED;
  params.p_peer_addr = NULL;
  params.filter_policy = BLE_GAP_ADV_FP_ANY;
  params.interval = 160;
  params.duration = 0;

  s_adv_handle = BLE_GAP_ADV_SET_HANDLE_NOT_SET;
  ERR_CHK(sd_ble_gap_adv_set_configure(&s_adv_handle, &data, &params));
  uint32_t const pwr = sd_ble_gap_tx_power_set(BLE_GAP_TX_POWER_ROLE_ADV, s_adv_handle, 4);
  LOG("txpower %u", (unsigned)pwr);
  ERR_CHK(sd_ble_gap_adv_start(s_adv_handle, CONN_CFG_TAG));
  LOG("advertising %s", ADV_NAME);
}

static void on_ble(ble_evt_t const *evt) {
  switch (evt->header.evt_id) {
    case BLE_GAP_EVT_CONNECTED:
      s_conn = evt->evt.gap_evt.conn_handle;
      LOG("connected");
      break;
    case BLE_GAP_EVT_DISCONNECTED:
      s_conn = BLE_CONN_HANDLE_INVALID;
      LOG("disconnected");
      advertise();
      break;
    case BLE_GAP_EVT_PHY_UPDATE_REQUEST: {
      ble_gap_phys_t phys = {.tx_phys = BLE_GAP_PHY_1MBPS, .rx_phys = BLE_GAP_PHY_1MBPS};
      (void)sd_ble_gap_phy_update(evt->evt.gap_evt.conn_handle, &phys);
      break;
    }
    case BLE_GATTS_EVT_SYS_ATTR_MISSING:
      (void)sd_ble_gatts_sys_attr_set(evt->evt.gap_evt.conn_handle, NULL, 0, 0);
      break;
    case BLE_GATTS_EVT_EXCHANGE_MTU_REQUEST:
      (void)sd_ble_gatts_exchange_mtu_reply(evt->evt.gap_evt.conn_handle, BLE_GATT_ATT_MTU_DEFAULT);
      break;
    case BLE_GAP_EVT_SEC_PARAMS_REQUEST:
      (void)sd_ble_gap_sec_params_reply(
          evt->evt.gap_evt.conn_handle, BLE_GAP_SEC_STATUS_PAIRING_NOT_SUPP, NULL, NULL);
      break;
    default:
      break;
  }
}

static void process(void) {
  uint32_t soc;
  while (sd_evt_get(&soc) == NRF_SUCCESS) {
  }
  for (;;) {
    uint16_t len = sizeof(s_evt_buf);
    uint32_t const err = sd_ble_evt_get(s_evt_buf, &len);
    if (err == NRF_ERROR_NOT_FOUND) {
      break;
    }
    if (err != NRF_SUCCESS) {
      LOG("evt_get %u", (unsigned)err);
      break;
    }
    on_ble((ble_evt_t const *)s_evt_buf);
  }
}

void SD_EVT_IRQHandler(void) {
}

int main(void) {
  __enable_irq();
  log_init();
  LOG("sd adv");

  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0;
  NRF_CLOCK->TASKS_HFCLKSTART = 1;
  for (uint32_t i = 0; i < 4000000u && NRF_CLOCK->EVENTS_HFCLKSTARTED == 0; i++) {
  }
  LOG("hfclk 0x%x vtor 0x%x", (unsigned)NRF_CLOCK->HFCLKSTAT, (unsigned)SCB->VTOR);

  nrf_clock_lf_cfg_t const clock = {
      .source = NRF_CLOCK_LF_SRC_RC,
      .rc_ctiv = 16,
      .rc_temp_ctiv = 2,
      .accuracy = NRF_CLOCK_LF_ACCURACY_500_PPM,
  };
  ERR_CHK(sd_softdevice_enable(&clock, fault));
  s_heart[4] = SCB->VTOR;
  LOG("sd on vtor 0x%x", (unsigned)s_heart[4]);
  ERR_CHK(sd_power_dcdc_mode_set(NRF_POWER_DCDC_DISABLE));

  uint32_t ram_start = APP_RAM_BASE;
  ble_cfg_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.conn_cfg.conn_cfg_tag = CONN_CFG_TAG;
  cfg.conn_cfg.params.gap_conn_cfg.conn_count = 1;
  cfg.conn_cfg.params.gap_conn_cfg.event_length = BLE_GAP_EVENT_LENGTH_DEFAULT;
  ERR_CHK(sd_ble_cfg_set(BLE_CONN_CFG_GAP, &cfg, ram_start));

  memset(&cfg, 0, sizeof(cfg));
  cfg.gap_cfg.role_count_cfg.adv_set_count = 1;
  cfg.gap_cfg.role_count_cfg.periph_role_count = 1;
  ERR_CHK(sd_ble_cfg_set(BLE_GAP_CFG_ROLE_COUNT, &cfg, ram_start));

  memset(&cfg, 0, sizeof(cfg));
  cfg.common_cfg.vs_uuid_cfg.vs_uuid_count = 1;
  ERR_CHK(sd_ble_cfg_set(BLE_COMMON_CFG_VS_UUID, &cfg, ram_start));

  uint32_t err = sd_ble_enable(&ram_start);
  if (err != NRF_SUCCESS) {
    LOG("sd_ble_enable %u need 0x%08x", (unsigned)err, (unsigned)ram_start);
    for (;;) {
    }
  }

  ERR_CHK(sd_nvic_SetPriority(SD_EVT_IRQn, 6));
  ERR_CHK(sd_nvic_EnableIRQ(SD_EVT_IRQn));

  ble_gap_conn_sec_mode_t sec;
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&sec);
  ERR_CHK(sd_ble_gap_device_name_set(&sec, (uint8_t const *)ADV_NAME, sizeof(ADV_NAME) - 1));

  set_addr();
  advertise();
  s_heart[0] = 0x4C495645u; /* LIVE */

  for (;;) {
    s_heart[1] += 1u;
    process();
    (void)sd_app_evt_wait();
  }
}
