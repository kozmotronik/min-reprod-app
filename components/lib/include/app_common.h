#pragma once

#include "esp_event.h"

#ifdef __cplusplus
extern "C" {
#endif

static const char *APP_TAG = "MYAPP";

// Base definition for the app events.
ESP_EVENT_DECLARE_BASE(APP_EVENTS);

/// @brief App events.
enum app_event_enum {
    APP_EVT_CMD_UP,              ///< Control up event.
    APP_EVT_CMD_DOWN,            ///< Control down event.
    APP_EVT_CMD_STOP,            ///< Control stop event.
    APP_EVT_CMD_TILT_UP,         ///< Control tilt up event.
    APP_EVT_CMD_TILT_DOWN,       ///< Control tilt down event.
    APP_EVT_CMD_TILT_STOP,       ///< Control tilt stop event.
    APP_EVT_CMD_FLIP,            ///< Control flip event.
    APP_EVT_MAX,                 ///< Maximum number of events.
};

/// @brief Alias for the app_event_enum type.
typedef enum app_event_enum app_event_t;

#ifdef __cplusplus
}
#endif