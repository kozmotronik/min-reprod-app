#include "services/gap/ble_svc_gap.h"

#include "bleprph_common.h"
#include "bleprph.h"

static uint8_t g_own_addr_type;
static bool is_connected = false;
static uint8_t addr_val[6] = {0};

static void bleprph_advertise(void);

/* --- Public API --- */

bool bleprph_is_connected(void)
{
    return is_connected;
}


/* --- Protected API --- */

inline static void format_addr(char *addr_str, uint8_t addr[]) {
    sprintf(addr_str, "%02X:%02X:%02X:%02X:%02X:%02X", addr[0], addr[1],
            addr[2], addr[3], addr[4], addr[5]);
}

/**
 * Logs information about a connection to the console.
 */
static void bleprph_print_conn_desc(struct ble_gap_conn_desc *desc)
{
    MODLOG_DFLT(INFO, "handle=%d our_ota_addr_type=%d our_ota_addr=",
                desc->conn_handle, desc->our_ota_addr.type);
    print_addr(desc->our_ota_addr.val);
    MODLOG_DFLT(INFO, " our_id_addr_type=%d our_id_addr=",
                desc->our_id_addr.type);
    print_addr(desc->our_id_addr.val);
    MODLOG_DFLT(INFO, " peer_ota_addr_type=%d peer_ota_addr=",
                desc->peer_ota_addr.type);
    print_addr(desc->peer_ota_addr.val);
    MODLOG_DFLT(INFO, " peer_id_addr_type=%d peer_id_addr=",
                desc->peer_id_addr.type);
    print_addr(desc->peer_id_addr.val);
    MODLOG_DFLT(INFO, " conn_itvl=%d conn_latency=%d supervision_timeout=%d "
                "encrypted=%d authenticated=%d bonded=%d\n",
                desc->conn_itvl, desc->conn_latency,
                desc->supervision_timeout,
                desc->sec_state.encrypted,
                desc->sec_state.authenticated,
                desc->sec_state.bonded);
}

/* 
 * GAP event callback: connection, disconnection, adv-complete
 * Advertising başlatırken kullanılır.
 */
static int bleprph_gap_event_cb(struct ble_gap_event *event, void *arg)
{
    struct ble_gap_conn_desc desc;
    int rc;

    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT:
            /* Yeni bir bağlantı kuruldu veya bağlantı girişimi başarısız oldu */
            MODLOG_DFLT(INFO, "connection %s; status=%d ",
                    event->connect.status == 0 ? "established" : "failed",
                    event->connect.status);
            if (event->connect.status == 0) {
                is_connected = true;
                rc = ble_gap_conn_find(event->connect.conn_handle, &desc);
                assert(rc == 0);
                bleprph_print_conn_desc(&desc);
                // Post the connection event to the application
                esp_event_post(APP_BLEPRPH_EVENTS, BLEPRPH_EVT_CONNECT, NULL, 0, 0);
            }
            MODLOG_DFLT(INFO, "\n");

            if (event->connect.status != 0) {
                /* Bağlantı başarısız; reklamı sürdür */
                bleprph_advertise();
                is_connected = false;
            }

#if MYNEWT_VAL(BLE_POWER_CONTROL)
            bleprph_power_control(event->connect.conn_handle);
#endif
            return 0;

        case BLE_GAP_EVENT_DISCONNECT:
            /* Bağlantı sonlandı, reklamı sürdür */
            is_connected = false;
            MODLOG_DFLT(INFO, "disconnect; reason=%d ", event->disconnect.reason);
            bleprph_print_conn_desc(&event->disconnect.conn);
            MODLOG_DFLT(INFO, "\n");
            bleprph_advertise();
            // Post the disconnection event to the application
            esp_event_post(APP_BLEPRPH_EVENTS, BLEPRPH_EVT_DISCONNECT, NULL, 0, 0);
            return 0;

        case BLE_GAP_EVENT_CONN_UPDATE:
            /* Merkezi cihaz bağlantı parametrelerini güncelledi */
            MODLOG_DFLT(INFO, "connection updated; status=%d ", event->conn_update.status);
            rc = ble_gap_conn_find(event->conn_update.conn_handle, &desc);
            assert(rc == 0);
            bleprph_print_conn_desc(&desc);
            MODLOG_DFLT(INFO, "\n");
            // Post the connection update event to the application
            esp_event_post(APP_BLEPRPH_EVENTS, BLEPRPH_EVT_CONN_UPDATE, NULL, 0, 0);
            return 0;

        case BLE_GAP_EVENT_ADV_COMPLETE:
            MODLOG_DFLT(INFO, "advertise complete; reason=%d",
                        event->adv_complete.reason);
            bleprph_advertise();
            return 0;

        case BLE_GAP_EVENT_SUBSCRIBE:
            MODLOG_DFLT(INFO, "subscribe event; conn_handle=%d attr_handle=%d "
                        "reason=%d prevn=%d curn=%d previ=%d curi=%d\n",
                        event->subscribe.conn_handle,
                        event->subscribe.attr_handle,
                        event->subscribe.reason,
                        event->subscribe.prev_notify,
                        event->subscribe.cur_notify,
                        event->subscribe.prev_indicate,
                        event->subscribe.cur_indicate);
            
            /* GATT subscribe event callback */
            bleprph_on_gatt_srv_subscribe(event);
            return 0;
    }
    return 0;
}

/* Build advertisement fields and start advertising */
static void bleprph_advertise(void)
{
    int rc;

    struct ble_hs_adv_fields adv_fields = {0};
    struct ble_hs_adv_fields resp_fields = {0};
    struct ble_gap_adv_params adv_params = {0};

    /* CONFIG_BT_NIMBLE_GAP_SERVICE */
    const char *name = ble_svc_gap_device_name();
    adv_fields.name = (const uint8_t *)name;
    adv_fields.name_len = (uint8_t)strlen(name);
    adv_fields.name_is_complete = 1;

    /* Indicate that the TX power level field should be included; have the
     * stack fill this value automatically.  This is done by assigning the
     * special value BLE_HS_ADV_TX_PWR_LVL_AUTO.
     */
    adv_fields.tx_pwr_lvl_is_present = 1;
    adv_fields.tx_pwr_lvl = BLE_HS_ADV_TX_PWR_LVL_AUTO;

    /* Manufacturer data */
    uint8_t mnf_data[3] = { 'A', 'B', 'C' };
    adv_fields.mfg_data = mnf_data;
    adv_fields.mfg_data_len = sizeof(mnf_data);

    /* Flags: general discoverable + BR/EDR unsupported (typical for BLE only devices) */
    adv_fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;

    /* Set advertisement fields */
    rc = ble_gap_adv_set_fields(&adv_fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to set advertising data; rc=%d", rc);
        return;
    }

    /* Set Bluetooth MAC address */
    resp_fields.device_addr = addr_val;
    resp_fields.device_addr_type = g_own_addr_type;
    resp_fields.device_addr_is_present = 1;

    /* Set scan response fields */
    rc = ble_gap_adv_rsp_set_fields(&resp_fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to set scan response data; rc=%d", rc);
        return;
    }

    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND; /* connectable undirected */
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN; /* discoverable (general) */
    
    /* Advertising intervals */
    adv_params.itvl_min = BLE_GAP_PERIODIC_ITVL_MS(120);
    adv_params.itvl_max = BLE_GAP_PERIODIC_ITVL_MS(240);

    /* Start advertising: own_addr_type, direct_addr=NULL, duration_ms=BLE_HS_FOREVER, params, cb */
    rc = ble_gap_adv_start(g_own_addr_type, NULL, BLE_HS_FOREVER,
                          &adv_params, bleprph_gap_event_cb, NULL);
    if (rc == 0) {
        ESP_LOGI(TAG, "Advertising started");
    } else {
        ESP_LOGE(TAG, "ble_gap_adv_start rc=%d", rc);
    }
}

void bleprph_adv_init(void)
{
    /* Local variables */
    int rc = 0;
    char addr_str[18] = {0};

    /* Make sure we have proper BT identity address set */
    rc = ble_hs_util_ensure_addr(0);
    if (rc != 0) {
        ESP_LOGE(TAG, "device does not have any available bt address!");
        return;
    }

    /* Figure out BT address to use while advertising */
    rc = ble_hs_id_infer_auto(0, &g_own_addr_type);
    if (rc != 0) {
        ESP_LOGE(TAG, "failed to infer address type, error code: %d", rc);
        return;
    }

    /* Copy device address to addr_val */
    rc = ble_hs_id_copy_addr(g_own_addr_type, addr_val, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "failed to copy device address, error code: %d", rc);
        return;
    }
    format_addr(addr_str, addr_val);
    ESP_LOGI(TAG, "device address: %s", addr_str);

    /* Start advertising. */
    bleprph_advertise();
}

esp_err_t bleprph_gap_init(void)
{
    int rc = 0;

    /* Default device name is set in project config */

    /* Initialize GAP service */
    ble_svc_gap_init();

    /* TODO Set GAP device appearance */
    return ESP_OK;
}