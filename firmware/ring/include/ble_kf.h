#pragma once

#include <stdbool.h>
#include <stdint.h>

void ble_kf_init(void);
void ble_kf_process(void);
void ble_kf_maintain(uint32_t now_ms);
void ble_kf_advertise(bool fast);
void ble_kf_send_event(uint8_t opcode, uint8_t const *payload, uint16_t len);
void ble_kf_send_ack(uint8_t cmd, uint8_t seq, uint8_t status);
void ble_kf_send_battery(uint8_t pct);
void ble_kf_send_gesture(uint8_t gesture, uint8_t button_id);
bool ble_kf_is_connected(void);
bool ble_kf_is_advertising(void);
void ble_kf_refresh_advertising(bool fast);
void ble_kf_shutdown(void);
