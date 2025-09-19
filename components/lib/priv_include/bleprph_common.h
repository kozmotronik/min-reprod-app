#pragma once

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_check.h"
#include "nvs_flash.h"
#include "relay_chn.h"

#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "esp_peripheral.h"
#include "nimble/ble.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

#ifdef __cplusplus
extern "C" {
#endif

extern const char *TAG;

/* --- GAP API --- */

/**
 * @brief Initialize BLE GAP.
 * 
 * @return ESP_OK on success or an underlying error code otherwise.
 */
esp_err_t bleprph_gap_init(void);

/**
 * @brief Initialize BLE advertisement.
 */
void bleprph_adv_init(void);

/* --- GAP API --- */

/**
 * @brief Initialize BLE GATT.
 * 
 * @return ESP_OK on success or ESP_FAIL otherwise.
 */
esp_err_t bleprph_gatt_init(void);

/**
 * TODO
 */
void bleprph_on_gatt_srv_subscribe(struct ble_gap_event *event);

#ifdef __cplusplus
}
#endif