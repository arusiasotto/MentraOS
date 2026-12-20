#include "ble_kf.h"

#include <stddef.h>
#include <string.h>

#include "battery.h"
#include "ble.h"
#include "ble_gap.h"
#include "ble_gatt.h"
#include "ble_gatts.h"
#include "ble_hci.h"
#include "log.h"
#include "millis.h"
#include "nrf.h"
#include "nrf_error.h"
#include "nrf_nvic.h"
#include "nrf_sdm.h"
#include "nrf_soc.h"
#include "settings.h"

nrf_nvic_state_t nrf_nvic_state;

#define EVT_BUF_LEN BLE_EVT_LEN_MAX(BLE_GATT_ATT_MTU_DEFAULT)

static uint8_t s_evt_buf[EVT_BUF_LEN] __attribute__((aligned(4)));
static uint16_t s_conn = BLE_CONN_HANDLE_INVALID;
static uint8_t s_adv_handle = BLE_GAP_ADV_SET_HANDLE_NOT_SET;
static uint8_t s_adv[BLE_GAP_ADV_SET_DATA_SIZE_MAX];
static uint8_t s_sr[BLE_GAP_ADV_SET_DATA_SIZE_MAX];
static uint8_t s_tx_seq = 1;
static uint8_t s_svc_type;
static uint8_t s_ctrl_type;
static uint8_t s_evt_type;
static uint16_t s_svc_handle;
static uint16_t s_ctrl_value_handle;
static uint16_t s_evt_value_handle;
static uint16_t s_evt_cccd_handle;
static int s_notify;
static int s_pending_hello;
static int s_advertising;
static uint32_t s_connected_since;
static uint32_t s_last_adv_ok_ms;
static char s_name[20];
static volatile uint32_t s_heart[4];

#define GATT_SETUP_MS 12000u
#define ADV_STALE_MS 8000u

#define TXQ_N 6
static uint8_t s_txq[TXQ_N][20];
static uint8_t s_txq_len[TXQ_N];
static uint8_t s_txq_head;
static uint8_t s_txq_count;
static int s_tx_busy;

static uint8_t next_seq(void) {
  uint8_t const s = s_tx_seq;
  s_tx_seq = (s_tx_seq == 255) ? 1 : (uint8_t)(s_tx_seq + 1);
  return s;
}

static void txq_clear(void) {
  s_txq_head = 0;
  s_txq_count = 0;
  s_tx_busy = 0;
}

static void txq_flush(void) {
  if (s_conn == BLE_CONN_HANDLE_INVALID || !s_notify || s_tx_busy || s_txq_count == 0) {
    return;
  }
  uint16_t hvx_len = s_txq_len[s_txq_head];
  ble_gatts_hvx_params_t hvx;
  memset(&hvx, 0, sizeof(hvx));
  hvx.handle = s_evt_value_handle;
  hvx.type = BLE_GATT_HVX_NOTIFICATION;
  hvx.p_data = s_txq[s_txq_head];
  hvx.p_len = &hvx_len;
  uint32_t const err = sd_ble_gatts_hvx(s_conn, &hvx);
  if (err == NRF_SUCCESS) {
    s_tx_busy = 1;
    s_txq_head = (uint8_t)((s_txq_head + 1u) % TXQ_N);
    s_txq_count = (uint8_t)(s_txq_count - 1u);
  }
}

static void stage(uint32_t s) {
  s_heart[0] = s;
}

static void softdevice_fault(uint32_t id, uint32_t pc, uint32_t info) {
  /* Leave s_heart[0] as the last stage. */
  s_heart[1] = 0x464C5431u; /* FLT1 */
  s_heart[2] = (id << 24) | (pc & 0x00FFFFFFu);
  s_heart[3] = info;
  rtt_printf("SD FAULT id=%u pc=%08x stage=%08x\n", (unsigned)id, (unsigned)pc,
             (unsigned)s_heart[0]);
  for (;;) {
  }
}

static void ensure_hfxo(void) {
  if ((NRF_CLOCK->HFCLKSTAT & (1u << 16)) != 0) {
    return;
  }
  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0;
  NRF_CLOCK->TASKS_HFCLKSTART = 1;
  for (uint32_t i = 0; i < 4000000u && NRF_CLOCK->EVENTS_HFCLKSTARTED == 0; i++) {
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
}

static void build_name(void) {
  ble_gap_addr_t addr;
  memset(&addr, 0, sizeof(addr));
  (void)sd_ble_gap_addr_get(&addr);
  static char const hex[] = "0123456789ABCDEF";
  memcpy(s_name, ADV_NAME_PREFIX "-", 7);
  s_name[7] = hex[(addr.addr[2] >> 4) & 0xF];
  s_name[8] = hex[addr.addr[2] & 0xF];
  s_name[9] = hex[(addr.addr[1] >> 4) & 0xF];
  s_name[10] = hex[addr.addr[1] & 0xF];
  s_name[11] = hex[(addr.addr[0] >> 4) & 0xF];
  s_name[12] = hex[addr.addr[0] & 0xF];
  s_name[13] = 0;
}

static uint16_t encode_flags_name(uint8_t *buf, uint16_t max, char const *name) {
  uint8_t const nlen = (uint8_t)strlen(name);
  uint16_t i = 0;
  if (max < 3u + 2u + nlen) {
    return 0;
  }
  buf[i++] = 2;
  buf[i++] = 0x01;
  buf[i++] = 0x06;
  buf[i++] = (uint8_t)(nlen + 1);
  buf[i++] = 0x09;
  memcpy(&buf[i], name, nlen);
  i = (uint16_t)(i + nlen);
  return i;
}

static uint16_t encode_scan_rsp(uint8_t *buf, uint16_t max) {
  static uint8_t const svc[] = KF_SERVICE_UUID_BYTES;
  if (max < 21) {
    return 0;
  }
  uint16_t i = 0;
  buf[i++] = 17;
  buf[i++] = 0x07;
  memcpy(&buf[i], svc, 16);
  i = (uint16_t)(i + 16);
  buf[i++] = 2;
  buf[i++] = 0x0A;
  buf[i++] = (uint8_t)TX_POWER_DBM;
  return i;
}

static void add_vs_uuid(uint8_t const bytes[16], uint8_t *type) {
  ble_uuid128_t u;
  memcpy(u.uuid128, bytes, 16);
  ERR_CHK(sd_ble_uuid_vs_add(&u, type));
}

static void add_characteristics(void) {
  ble_uuid_t uuid;
  ble_gatts_char_md_t char_md;
  ble_gatts_attr_md_t attr_md;
  ble_gatts_attr_md_t cccd_md;
  ble_gatts_attr_t attr;
  ble_gatts_char_handles_t handles;

  uuid.type = s_svc_type;
  uuid.uuid = KF_UUID16;
  stage(0x53564331u); /* SVC1 */
  ERR_CHK(sd_ble_gatts_service_add(BLE_GATTS_SRVC_TYPE_PRIMARY, &uuid, &s_svc_handle));
  stage(0x53564332u); /* SVC2 */

  memset(&char_md, 0, sizeof(char_md));
  memset(&attr_md, 0, sizeof(attr_md));
  memset(&attr, 0, sizeof(attr));
  char_md.char_props.write = 1;
  char_md.char_props.write_wo_resp = 1;
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&attr_md.read_perm);
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&attr_md.write_perm);
  attr_md.vloc = BLE_GATTS_VLOC_STACK;
  attr_md.vlen = 1;
  uuid.type = s_ctrl_type;
  uuid.uuid = KF_UUID16;
  attr.p_uuid = &uuid;
  attr.p_attr_md = &attr_md;
  attr.init_len = 0;
  attr.max_len = 20;
  stage(0x43545231u); /* CTR1 */
  ERR_CHK(sd_ble_gatts_characteristic_add(s_svc_handle, &char_md, &attr, &handles));
  s_ctrl_value_handle = handles.value_handle;
  stage(0x43545232u); /* CTR2 */

  memset(&char_md, 0, sizeof(char_md));
  memset(&attr_md, 0, sizeof(attr_md));
  memset(&cccd_md, 0, sizeof(cccd_md));
  memset(&attr, 0, sizeof(attr));
  memset(&handles, 0, sizeof(handles));
  char_md.char_props.notify = 1;
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&cccd_md.read_perm);
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&cccd_md.write_perm);
  cccd_md.vloc = BLE_GATTS_VLOC_STACK;
  char_md.p_cccd_md = &cccd_md;
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&attr_md.read_perm);
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&attr_md.write_perm);
  attr_md.vloc = BLE_GATTS_VLOC_STACK;
  attr_md.vlen = 1;
  uuid.type = s_evt_type;
  uuid.uuid = KF_UUID16;
  attr.p_uuid = &uuid;
  attr.p_attr_md = &attr_md;
  attr.init_len = 0;
  attr.max_len = 20;
  stage(0x45565431u); /* EVT1 */
  ERR_CHK(sd_ble_gatts_characteristic_add(s_svc_handle, &char_md, &attr, &handles));
  s_evt_value_handle = handles.value_handle;
  s_evt_cccd_handle = handles.cccd_handle;
  stage(0x45565432u); /* EVT2 */
}

static void handle_control(uint8_t const *data, uint16_t len) {
  if (len < HDR_LEN) {
    return;
  }
  uint8_t const opcode = data[0];
  uint8_t const seq = data[1];
  uint16_t const plen = (uint16_t)(data[2] | ((uint16_t)data[3] << 8));
  if ((uint16_t)(HDR_LEN + plen) > len) {
    return;
  }
  if (opcode == CMD_LED) {
    ble_kf_send_ack(opcode, seq, 0);
    return;
  }
  if (opcode == CMD_PING) {
    ble_kf_send_battery(battery_percent());
    ble_kf_send_ack(opcode, seq, 0);
  }
}

static void on_write(ble_gatts_evt_write_t const *write) {
  if (write->handle == s_evt_cccd_handle) {
    s_notify = (write->len >= 2 && write->data[0] == 0x01);
    s_pending_hello = s_notify;
    return;
  }
  if (write->handle == s_ctrl_value_handle) {
    handle_control(write->data, write->len);
  }
}

static void on_ble_evt(ble_evt_t const *evt) {
  uint16_t const conn = evt->evt.gap_evt.conn_handle;

  switch (evt->header.evt_id) {
    case BLE_GAP_EVT_CONNECTED:
      s_conn = evt->evt.gap_evt.conn_handle;
      s_notify = 0;
      s_pending_hello = 0;
      s_advertising = 0;
      s_connected_since = millis();
      txq_clear();
      LOG("connected");
      break;

    case BLE_GAP_EVT_DISCONNECTED:
      LOG("disconnected reason=%u", evt->evt.gap_evt.params.disconnected.reason);
      s_conn = BLE_CONN_HANDLE_INVALID;
      s_notify = 0;
      s_pending_hello = 0;
      txq_clear();
#if BRINGUP
      ble_kf_advertise(true);
#else
      ble_kf_advertise(false);
#endif
      break;

    case BLE_GAP_EVT_ADV_SET_TERMINATED:
      s_advertising = 0;
      s_heart[3] = evt->evt.gap_evt.params.adv_set_terminated.reason;
      if (s_conn == BLE_CONN_HANDLE_INVALID) {
#if BRINGUP
        ble_kf_advertise(true);
#else
        ble_kf_advertise(false);
#endif
      }
      break;

    case BLE_GAP_EVT_TIMEOUT:
      LOG("gap timeout src=%u", (unsigned)evt->evt.gap_evt.params.timeout.src);
      if (s_conn != BLE_CONN_HANDLE_INVALID) {
        (void)sd_ble_gap_disconnect(s_conn, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
      } else {
        s_advertising = 0;
        ble_kf_advertise(true);
      }
      break;

    case BLE_GAP_EVT_SEC_PARAMS_REQUEST:
      (void)sd_ble_gap_sec_params_reply(
          conn, BLE_GAP_SEC_STATUS_PAIRING_NOT_SUPP, NULL, NULL);
      break;

    case BLE_GAP_EVT_SEC_INFO_REQUEST:
      (void)sd_ble_gap_sec_info_reply(conn, NULL, NULL, NULL);
      break;

    case BLE_GAP_EVT_PHY_UPDATE_REQUEST: {
      ble_gap_phys_t phys = {.tx_phys = BLE_GAP_PHY_1MBPS, .rx_phys = BLE_GAP_PHY_1MBPS};
      (void)sd_ble_gap_phy_update(conn, &phys);
      break;
    }

    case BLE_GATTS_EVT_SYS_ATTR_MISSING:
      (void)sd_ble_gatts_sys_attr_set(conn, NULL, 0, 0);
      break;

    case BLE_GATTS_EVT_EXCHANGE_MTU_REQUEST:
      (void)sd_ble_gatts_exchange_mtu_reply(conn, BLE_GATT_ATT_MTU_DEFAULT);
      break;

    case BLE_GATTS_EVT_WRITE:
      on_write(&evt->evt.gatts_evt.params.write);
      break;

    case BLE_GATTS_EVT_HVN_TX_COMPLETE:
      s_tx_busy = 0;
      txq_flush();
      break;

    case BLE_EVT_USER_MEM_REQUEST:
      (void)sd_ble_user_mem_reply(conn, NULL);
      break;

    default:
      break;
  }
}

static void stack_init(void) {
  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0;
  NRF_CLOCK->TASKS_HFCLKSTART = 1;
  for (uint32_t i = 0; i < 4000000u && NRF_CLOCK->EVENTS_HFCLKSTARTED == 0; i++) {
  }

  nrf_clock_lf_cfg_t const clock = {
      .source = NRF_CLOCK_LF_SRC_RC,
      .rc_ctiv = 16,
      .rc_temp_ctiv = 2,
      .accuracy = NRF_CLOCK_LF_ACCURACY_500_PPM,
  };
  ERR_CHK(sd_softdevice_enable(&clock, softdevice_fault));
  stage(0x53444F4Eu); /* SDON */
  ERR_CHK(sd_power_dcdc_mode_set(NRF_POWER_DCDC_DISABLE));
  (void)sd_power_mode_set(NRF_POWER_MODE_LOWPWR);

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
  cfg.common_cfg.vs_uuid_cfg.vs_uuid_count = 3;
  ERR_CHK(sd_ble_cfg_set(BLE_COMMON_CFG_VS_UUID, &cfg, ram_start));

  stage(0x454E4231u); /* ENB1 */
  uint32_t err = sd_ble_enable(&ram_start);
  if (err != NRF_SUCCESS) {
    s_heart[2] = err;
    s_heart[3] = ram_start;
    LOG("sd_ble_enable %u need RAM 0x%08x", (unsigned)err, (unsigned)ram_start);
    for (;;) {
    }
  }
  stage(0x454E4232u); /* ENB2 */

  ERR_CHK(sd_nvic_SetPriority(SD_EVT_IRQn, 6));
  ERR_CHK(sd_nvic_EnableIRQ(SD_EVT_IRQn));
}

void ble_kf_init(void) {
  stack_init();
  set_addr();
  build_name();

  ble_gap_conn_sec_mode_t sec;
  BLE_GAP_CONN_SEC_MODE_SET_OPEN(&sec);
  ERR_CHK(sd_ble_gap_device_name_set(&sec, (uint8_t const *)s_name, (uint16_t)strlen(s_name)));

  ble_gap_conn_params_t ppcp = {
      .min_conn_interval = 16,
      .max_conn_interval = 60,
      .slave_latency = 0,
      .conn_sup_timeout = 400,
  };
  ERR_CHK(sd_ble_gap_ppcp_set(&ppcp));

  static uint8_t const svc_bytes[] = KF_SERVICE_UUID_BYTES;
  static uint8_t const ctrl_bytes[] = KF_CTRL_UUID_BYTES;
  static uint8_t const evt_bytes[] = KF_EVT_UUID_BYTES;
  add_vs_uuid(svc_bytes, &s_svc_type);
  stage(0x56533100u | s_svc_type); /* VS1 */
  add_vs_uuid(ctrl_bytes, &s_ctrl_type);
  stage(0x56533200u | s_ctrl_type); /* VS2 */
  add_vs_uuid(evt_bytes, &s_evt_type);
  stage(0x56533300u | s_evt_type); /* VS3 */
  add_characteristics();
  stage(0x47415454u); /* GATT */

  LOG("name %s", s_name);
}

void ble_kf_advertise(bool fast) {
  if (s_conn != BLE_CONN_HANDLE_INVALID) {
    return;
  }
  ensure_hfxo();
  if (s_advertising) {
    (void)sd_ble_gap_adv_stop(s_adv_handle);
    s_advertising = 0;
  }

  uint16_t const adv_len = encode_flags_name(s_adv, sizeof(s_adv), s_name);
  uint16_t const sr_len = encode_scan_rsp(s_sr, sizeof(s_sr));

  ble_gap_adv_data_t data;
  memset(&data, 0, sizeof(data));
  data.adv_data.p_data = s_adv;
  data.adv_data.len = adv_len;
  data.scan_rsp_data.p_data = s_sr;
  data.scan_rsp_data.len = sr_len;

  ble_gap_adv_params_t params;
  memset(&params, 0, sizeof(params));
  params.properties.type = BLE_GAP_ADV_TYPE_CONNECTABLE_SCANNABLE_UNDIRECTED;
  params.p_peer_addr = NULL;
  params.filter_policy = BLE_GAP_ADV_FP_ANY;
  params.interval = fast ? ADV_INTERVAL_FAST : ADV_INTERVAL_SLOW;
  params.duration = 0;

  /* Reuse the existing set. Resetting the handle to NOT_SET tries to
   * allocate a second set (S112 allows one) and ERR_CHK deadlocks. */
  stage(0x41445631u); /* ADV1 */
  uint32_t err = sd_ble_gap_adv_set_configure(&s_adv_handle, &data, &params);
  if (err != NRF_SUCCESS) {
    s_adv_handle = BLE_GAP_ADV_SET_HANDLE_NOT_SET;
    err = sd_ble_gap_adv_set_configure(&s_adv_handle, &data, &params);
  }
  if (err != NRF_SUCCESS) {
    stage(0x41444641u); /* ADFA */
    s_heart[2] = err;
    LOG("adv cfg %u", (unsigned)err);
    return;
  }
  stage(0x41445632u); /* ADV2 */
  (void)sd_ble_gap_tx_power_set(BLE_GAP_TX_POWER_ROLE_ADV, s_adv_handle, TX_POWER_DBM);
  err = sd_ble_gap_adv_start(s_adv_handle, CONN_CFG_TAG);
  if (err != NRF_SUCCESS) {
    stage(0x41535441u); /* ASTA */
    s_heart[2] = err;
    LOG("adv start %u", (unsigned)err);
    return;
  }
  s_advertising = 1;
  s_last_adv_ok_ms = millis();
  stage(0x4C495645u); /* LIVE */
  LOG("adv %s", fast ? "pairing" : "slow");
}

void ble_kf_maintain(uint32_t now_ms) {
  if (s_conn != BLE_CONN_HANDLE_INVALID) {
    if (!s_notify && millis_elapsed(s_connected_since, now_ms) >= GATT_SETUP_MS) {
      LOG("gatt stall disc");
      (void)sd_ble_gap_disconnect(s_conn, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
    }
    return;
  }

  if (!s_advertising) {
#if BRINGUP
    ble_kf_advertise(true);
#else
    ble_kf_advertise(false);
#endif
    return;
  }

  if (millis_elapsed(s_last_adv_ok_ms, now_ms) >= ADV_STALE_MS) {
    s_advertising = 0;
#if BRINGUP
    ble_kf_advertise(true);
#else
    ble_kf_advertise(false);
#endif
  }
}

void ble_kf_send_event(uint8_t opcode, uint8_t const *payload, uint16_t len) {
  if (s_conn == BLE_CONN_HANDLE_INVALID || !s_notify) {
    return;
  }
  if (s_txq_count >= TXQ_N) {
    return;
  }
  if (len > 16) {
    len = 16;
  }
  uint8_t const i = (uint8_t)((s_txq_head + s_txq_count) % TXQ_N);
  s_txq[i][0] = opcode;
  s_txq[i][1] = next_seq();
  s_txq[i][2] = (uint8_t)(len & 0xFF);
  s_txq[i][3] = (uint8_t)((len >> 8) & 0xFF);
  if (payload && len) {
    memcpy(&s_txq[i][4], payload, len);
  }
  s_txq_len[i] = (uint8_t)(4 + len);
  s_txq_count = (uint8_t)(s_txq_count + 1u);
  txq_flush();
}

void ble_kf_send_ack(uint8_t cmd, uint8_t seq, uint8_t status) {
  uint8_t const payload[3] = {cmd, seq, status};
  ble_kf_send_event(EVT_ACK, payload, 3);
}

void ble_kf_send_battery(uint8_t pct) {
  ble_kf_send_event(EVT_BATTERY, &pct, 1);
}

void ble_kf_send_gesture(uint8_t gesture, uint8_t button_id) {
  uint8_t const payload[2] = {gesture, button_id};
  ble_kf_send_event(EVT_GESTURE, payload, 2);
}

bool ble_kf_is_connected(void) {
  return s_conn != BLE_CONN_HANDLE_INVALID;
}

bool ble_kf_is_advertising(void) {
  return s_advertising != 0;
}

void ble_kf_refresh_advertising(bool fast) {
  if (s_conn != BLE_CONN_HANDLE_INVALID) {
    return;
  }
  s_advertising = 0;
  ble_kf_advertise(fast);
}

void ble_kf_shutdown(void) {
  if (s_advertising) {
    (void)sd_ble_gap_adv_stop(s_adv_handle);
    s_advertising = 0;
  }
  if (s_conn != BLE_CONN_HANDLE_INVALID) {
    (void)sd_ble_gap_disconnect(s_conn, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
  }
  for (uint32_t i = 0; i < 80u; i++) {
    ble_kf_process();
    if (s_conn == BLE_CONN_HANDLE_INVALID) {
      break;
    }
  }
}

void ble_kf_process(void) {
  s_heart[1] += 1u;
  uint32_t soc_evt;
  while (sd_evt_get(&soc_evt) == NRF_SUCCESS) {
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
    on_ble_evt((ble_evt_t const *)s_evt_buf);
  }
  if (s_pending_hello && s_notify) {
    s_pending_hello = 0;
    ble_kf_send_event(EVT_READY, NULL, 0);
    ble_kf_send_battery(battery_percent());
  }
  txq_flush();
}

void SD_EVT_IRQHandler(void) {
}
