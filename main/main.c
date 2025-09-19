#include <stdio.h>
#include "esp_event.h"
#include "esp_log.h"
#include "relay_chn.h"
#include "app_common.h"
#include "bleprph.h"


ESP_EVENT_DEFINE_BASE(APP_EVENTS);

static void app_event_handler(void* handler_arg, esp_event_base_t base, int32_t id, void* event_data);
static void bleprph_event_handler(void* handler_arg, esp_event_base_t base, int32_t id, void* event_data);

void app_main(void)
{
    // Start the default event loop
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Subscribe to the app events
    ESP_ERROR_CHECK(esp_event_handler_register(APP_EVENTS, ESP_EVENT_ANY_ID, app_event_handler, NULL));

    // Subscribe to the BLE peripheral events
    ESP_ERROR_CHECK(esp_event_handler_register(APP_BLEPRPH_EVENTS, ESP_EVENT_ANY_ID, bleprph_event_handler, NULL));

    // Define GPIO pins for relay channels
    const uint8_t gpio_map[] = { 6, 7 };  // One channel only
    const uint8_t gpio_count = sizeof(gpio_map) / sizeof(gpio_map[0]);

    // Create and initialize relay channels
    ESP_ERROR_CHECK(relay_chn_create(gpio_map, gpio_count));

    // Initialize the BLE application
    ESP_ERROR_CHECK(bleprph_init());

    ESP_LOGI(APP_TAG, "Minimal reproducible app started");
}


static void app_on_relay_state_change(uint8_t ch, relay_chn_state_t old_state, relay_chn_state_t new_state)
{
    /* The channel state has changed. Notify if there is a connected peer. */
    ESP_LOGI(APP_TAG, "State changed for #%d: %s -> %s", ch, relay_chn_state_to_str(old_state), relay_chn_state_to_str(new_state));
    
    if (bleprph_is_connected()) {
        bleprph_set_motor_ctl_chr_sta(new_state);
        ESP_LOGI(APP_TAG, "Notify the peer");
    }
}

static void app_event_handler(void* handler_arg, esp_event_base_t base, int32_t id, void* event_data)
{
    switch (id) {
        case APP_EVT_CMD_UP:
            relay_chn_ctl_run_reverse();
            break;

        case APP_EVT_CMD_DOWN:
            relay_chn_ctl_run_forward();
            break;

        case APP_EVT_CMD_STOP:
            relay_chn_ctl_stop();
            break;

        case APP_EVT_CMD_TILT_UP:
            relay_chn_tilt_reverse();
            break;

        case APP_EVT_CMD_TILT_DOWN:
            relay_chn_tilt_forward();
            break;

        case APP_EVT_CMD_TILT_STOP:
            relay_chn_tilt_stop();
            break;

        case APP_EVT_CMD_FLIP:
            relay_chn_ctl_flip_direction();
            break;

        default:
            ESP_LOGW(APP_TAG, "Unknown App event: %ld", id);
    }
}

/* BLE peripheral event handler */
static void bleprph_event_handler(void* handler_arg, esp_event_base_t base, int32_t id, void* event_data)
{
    switch (id) {
        case BLEPRPH_EVT_CONNECT:
            relay_chn_register_listener(app_on_relay_state_change);
            break;

        case BLEPRPH_EVT_DISCONNECT:
            relay_chn_unregister_listener(app_on_relay_state_change);
            break;

        case BLEPRPH_EVT_CONN_UPDATE:
            /* code */
            break;
        
        default:
            ESP_LOGW(APP_TAG, "Unknown BLE peripheral event: %ld", id);
    }
}