// ble_app.c (Uygulama dosyası)
#include "esp_event.h"
#include "bleprph.h"
#include "bleprph_common.h"

ESP_EVENT_DEFINE_BASE(APP_BLEPRPH_EVENTS);


const char *TAG = "BLEPRPH";

/* Need to have template for store */
void ble_store_config_init(void);

/* Called when host resets BLE stack due to errors */
static void bleprph_on_reset(int reason)
{
    MODLOG_DFLT(ERROR, "Resetting state; reason=%d\n", reason);
}

/* Called called when host has synced with controller */
static void bleprph_on_sync(void)
{
    /* Init advertising on stack sync */
    bleprph_adv_init();
}

/* NimBLE host task (created by nimble_port_freertos_init) */
static void bleprph_host_task(void *param)
{
    ESP_LOGI(TAG, "NimBLE host task running");
    nimble_port_run(); /* blocks until nimble_port_stop() */
    nimble_port_freertos_deinit();
    vTaskDelete(NULL);
}

static void bleprph_nimble_host_config_init(void)
{
    /* Register callbacks */
    ble_hs_cfg.reset_cb = bleprph_on_reset; /* optional: on reset */
    ble_hs_cfg.sync_cb  = bleprph_on_sync; /* called when host is ready */
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    
    /* Store host configuration */
    ble_store_config_init();
}


esp_err_t bleprph_init(void) {
    esp_err_t ret;

    // NVS başlatma (Bluetooth için gerekli)
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to initialize NVS flash due to %s error", esp_err_to_name(ret));

    ret = nimble_port_init();
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to initialize NimBLE due to %s error", esp_err_to_name(ret));

    ret = bleprph_gap_init();
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to initialize BLE GAP");

    ret = bleprph_gatt_init();
    ESP_RETURN_ON_ERROR(ret, TAG, "Failed to initialize BLE GATT");
    
    bleprph_nimble_host_config_init();

    /* Start host task */
    nimble_port_freertos_init(bleprph_host_task);

    ESP_LOGI(TAG, "BLE Application Initialized Successfully.");
    return ESP_OK;
}
