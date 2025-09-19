#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "esp_event.h"
#include "esp_event_base.h"

#ifdef __cplusplus
extern "C" {
#endif

ESP_EVENT_DECLARE_BASE(APP_BLEPRPH_EVENTS);


enum bleprph_event {
    BLEPRPH_EVT_CONNECT,
    BLEPRPH_EVT_DISCONNECT,
    BLEPRPH_EVT_CONN_UPDATE,
    BLEPRPH_EVT_MAX
};

/**
 * @brief Initialize BLE module.
 * 
 * @return ESP_OK if success, underlying error code otherwise.
 */
esp_err_t bleprph_init(void);

/**
 * @brief Check if BLE is connected.
 * 
 * @return true if there is an active connection, false otherwise.
 */
bool bleprph_is_connected(void);

/**
 * @brief Set value of state characteristic.
 */
void bleprph_set_motor_ctl_chr_sta(uint8_t state);

#ifdef __cplusplus
}
#endif