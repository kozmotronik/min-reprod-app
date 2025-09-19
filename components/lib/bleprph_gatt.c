#include "bleprph_common.h"
/* NimBLE GATT APIs */
#include "host/ble_gatt.h"
#include "services/gatt/ble_svc_gatt.h"
#include "esp_event.h"
#include "app_common.h"

/* Motor control commands */
enum motor_ctl_cmd {
    MOTOR_CTL_CMD_UP = 0,
    MOTOR_CTL_CMD_DOWN,
    MOTOR_CTL_CMD_STOP,
    MOTOR_CTL_CMD_TILT_UP,
    MOTOR_CTL_CMD_TILT_DOWN,
    MOTOR_CTL_CMD_TILT_STOP,
    MOTOR_CTL_CMD_FLIP,
    MOTOR_CTL_CMD_MAX
};


/* --- Motor control service --- */
static const ble_uuid128_t motor_ctl_svc_uuid =
    BLE_UUID128_INIT(
        0x8E,0x3C,0xE2,0xF7,0x33,0xF7,0x5A,0x94,0x70,0x4D,0x39,0x43,0xC0,0x84,0x59,0x21
    );

/* --- Motor control char --- */
static uint16_t motor_ctl_chr_cmd_val_handle;
static const ble_uuid128_t motor_ctl_cmd_chr_uuid =
    BLE_UUID128_INIT(
        0x59,0xE7,0xBF,0xEF,0x0F,0x34,0x93,0x84,0xE3,0x4C,0x6E,0xC7,0x86,0x49,0xFA,0x77
    );
/* Motor control state char */
static uint8_t motor_ctl_chr_sta_value[2] = {0};
static uint16_t motor_ctl_chr_sta_val_handle;
static const ble_uuid128_t motor_ctl_sta_chr_uuid =
    BLE_UUID128_INIT(
        0xA4,0x06,0x7C,0x1E,0x5B,0x79,0x24,0xB8,0xFB,0x4F,0x35,0x97,0x19,0x12,0x22,0x22
    );

static uint16_t motor_ctl_chr_sta_conn_handle = 0;
static bool motor_ctl_chr_sta_conn_handle_inited = false;
static bool motor_ctl_chr_sta_ind_status= false;

/* Forward declaration for handlers */
static int motor_ctl_cmd_accs(uint16_t conn_handle, uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg);
static int motor_ctl_sta_accs(uint16_t conn_handle, uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg);

static const struct ble_gatt_svc_def bleprph_gatt_srv_svcs[] = {
    {
        /* Motor control service */
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &motor_ctl_svc_uuid.u,
        .characteristics = (struct ble_gatt_chr_def[])
        {
            {
                /* Motor control char */
                .uuid = &motor_ctl_cmd_chr_uuid.u,
                .access_cb = motor_ctl_cmd_accs,
                .flags = BLE_GATT_CHR_F_WRITE,
                .val_handle = &motor_ctl_chr_cmd_val_handle
            },
            {
                /* Motor control state char */
                .uuid = &motor_ctl_sta_chr_uuid.u,
                .access_cb = motor_ctl_sta_accs,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &motor_ctl_chr_sta_val_handle
            },
            { 0 /* No more characteristics */ }
        }
    },
    { 0 /* No more services */ }
};

static int motor_ctl_cmd_accs(uint16_t conn_handle, uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    int rc = 0;

    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_WRITE_CHR:
            // Verify connection handle
            if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
                ESP_LOGI(TAG, "motor_ctl_cmd_accs: conn_handle=%d, attr_handle=%d",
                         conn_handle, attr_handle);
            } else {
                ESP_LOGI(TAG, "motor_ctl_cmd_accs: write by nimble stack; attr_handle=%d",
                         attr_handle);
            }

            // Verify attribute handle
            if (attr_handle == motor_ctl_chr_cmd_val_handle) {
                ESP_LOGI(TAG, "motor_ctl_cmd_accs: conn_handle=%d, attr_handle=%d \
                               buf_len=%d, data=%d",
                         conn_handle, attr_handle, ctxt->om->om_len, ctxt->om->om_data[0]);
                // Verify access buffer length
                if (ctxt->om->om_len == 1) {
                    uint8_t cmd = ctxt->om->om_data[0];
                    app_event_t event = APP_EVT_MAX;

                    /* Map command to app command event */
                    switch (cmd) {
                        case MOTOR_CTL_CMD_UP:        event = APP_EVT_CMD_UP; break;
                        case MOTOR_CTL_CMD_DOWN:      event = APP_EVT_CMD_DOWN; break;
                        case MOTOR_CTL_CMD_STOP:      event = APP_EVT_CMD_STOP; break;
                        case MOTOR_CTL_CMD_TILT_UP:   event = APP_EVT_CMD_TILT_UP; break;
                        case MOTOR_CTL_CMD_TILT_DOWN: event = APP_EVT_CMD_TILT_DOWN; break;
                        case MOTOR_CTL_CMD_TILT_STOP: event = APP_EVT_CMD_TILT_STOP; break;
                        case MOTOR_CTL_CMD_FLIP:      event = APP_EVT_CMD_FLIP; break;
                        
                        default:
                            ESP_LOGD(TAG, "motor_ctl_cmd_accs: Unknown command: %d", cmd);
                            goto error;
                    }

                    if (event < APP_EVT_MAX) {
                        // Command is valid
                        esp_event_post(APP_EVENTS, event, NULL, 0, 0);
                        return rc;
                    }
                    ESP_LOGE(TAG, "motor_ctl_cmd_accs: Invalid command: %d", cmd);
                    goto error;
                }
            }
            goto error;
        
        default:
            goto error;
    }

error:
    ESP_LOGE(TAG, "motor_ctl_cmd_accs: unexpected operation opcode: %d", ctxt->op);
    return BLE_ATT_ERR_UNLIKELY;
}

static int motor_ctl_sta_accs(uint16_t conn_handle, uint16_t attr_handle,
                                struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    int rc = 0;

    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_READ_CHR:
            // Verify connection handle
            if (conn_handle != BLE_HS_CONN_HANDLE_NONE) {
                ESP_LOGI(TAG, "motor_ctl_sta_accs: conn_handle=%d, attr_handle=%d",
                         conn_handle, attr_handle);
            } else {
                ESP_LOGI(TAG, "motor_ctl_sta_accs: write by nimble stack; attr_handle=%d",
                         attr_handle);
            }

            // Verify attribute handle
            if (attr_handle == motor_ctl_chr_sta_val_handle) {
                ESP_LOGI(TAG, "motor_ctl_sta_accs: conn_handle=%d, attr_handle=%d \
                               buf_len=%d, data=%d",
                         conn_handle, attr_handle, ctxt->om->om_len, ctxt->om->om_data[0]);
                /* Update access buffer value */
                motor_ctl_chr_sta_value[1] = relay_chn_get_state();
                rc = os_mbuf_append(ctxt->om, &motor_ctl_chr_sta_value, sizeof(motor_ctl_chr_sta_value));
                return rc == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
            }
            goto error;
        
        default:
            goto error;
    }
    
error:
    ESP_LOGE(TAG, "motor_ctl_sta_accs: unexpected operation opcode: %d", ctxt->op);
    return BLE_ATT_ERR_UNLIKELY;
}

/* --- Public API --- */

void bleprph_set_motor_ctl_chr_sta(uint8_t state)
{
    if (motor_ctl_chr_sta_ind_status && motor_ctl_chr_sta_conn_handle_inited) {
        ble_gatts_notify(motor_ctl_chr_sta_conn_handle, motor_ctl_chr_sta_val_handle);
        ESP_LOGI(TAG, "Motor control status notification sent");
    }
}

/* --- Protected API --- */

/* Called upon BLE_GAP_EVENT_SUBSCRIBE event */
void bleprph_on_gatt_srv_subscribe(struct ble_gap_event *event)
{
    /* Check connection handle */
    if (event->subscribe.conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        ESP_LOGI(TAG, "subscribe event; conn_handle=%d attr_handle=%d",
                 event->subscribe.conn_handle, event->subscribe.attr_handle);
    } else {
        ESP_LOGI(TAG, "subscribe by nimble stack; attr_handle=%d",
                 event->subscribe.attr_handle);
    }

    /* Check attribute handle */
    if (event->subscribe.attr_handle == motor_ctl_chr_sta_val_handle) {
        /* Update relay channel subscription status*/
        motor_ctl_chr_sta_conn_handle = event->subscribe.conn_handle;
        motor_ctl_chr_sta_conn_handle_inited = true;
        motor_ctl_chr_sta_ind_status = event->subscribe.cur_notify;
    }
}

esp_err_t bleprph_gatt_init(void)
{
    int rc = 0;

    /* Initialize GATT service */
    ble_svc_gatt_init();

    /* Update GATT services counter */
    rc = ble_gatts_count_cfg(bleprph_gatt_srv_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "failed to add GATT services, error code: %d", rc);
        return ESP_FAIL;
    }

    /* Add GATT services */
    rc = ble_gatts_add_svcs(bleprph_gatt_srv_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "failed to add GATT services, error code: %d", rc);
        return ESP_FAIL;
    }

    return ESP_OK;
}
