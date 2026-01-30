#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_zigbee_core.h"
#include "esp_zigbee_zcl_common.h"
#include "esp_zigbee_zcl_on_off.h"

#define HA_ON_OFF_ENDPOINT            10
#define ZB_PRIMARY_CHANNEL_MASK       ESP_ZB_TRANSCEIVER_ALL_CHANNELS_MASK
#define ZB_ENDPOINT_DEVICE_ID         ESP_ZB_HA_ON_OFF_LIGHT_DEVICE_ID
#define ZB_ENDPOINT_DEVICE_VERSION    0
#define ZB_OUTPUT_GPIO                GPIO_NUM_4
#define ZB_BOOT_BUTTON_GPIO           GPIO_NUM_9
#define ZB_BUTTON_ACTIVE_LEVEL        0

static const char *TAG = "zb_switch";

static void set_output_level(bool on)
{
    gpio_set_level(ZB_OUTPUT_GPIO, on ? 1 : 0);
    ESP_LOGI(TAG, "Salida GPIO %d -> %s", ZB_OUTPUT_GPIO, on ? "ON" : "OFF");
}

static esp_err_t zb_action_handler(esp_zb_core_action_callback_id_t callback_id, const void *message)
{
    switch (callback_id) {
    case ESP_ZB_ZCL_ON_OFF_SET_VALUE_CB_ID: {
        const esp_zb_zcl_on_off_set_value_message_t *on_off_message =
            (const esp_zb_zcl_on_off_set_value_message_t *)message;
        if (on_off_message == NULL) {
            return ESP_ERR_INVALID_ARG;
        }
        set_output_level(on_off_message->on_off);
        break;
    }
    default:
        break;
    }
    return ESP_OK;
}

static void zigbee_task(void *pvParameters)
{
    esp_zb_cfg_t zb_nwk_cfg = {
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_END_DEVICE,
        .install_code_policy = false,
        .nwk_cfg.zed_cfg = {
            .ed_timeout = ESP_ZB_ED_AGING_TIMEOUT_64MIN,
            .keep_alive = 3000,
        },
    };

    esp_zb_init(&zb_nwk_cfg);

    esp_zb_basic_cluster_cfg_t basic_cfg = {
        .zcl_version = ESP_ZB_ZCL_VERSION,
        .power_source = ESP_ZB_POWER_SOURCE_UNKNOWN,
    };

    esp_zb_identify_cluster_cfg_t identify_cfg = {
        .identify_time = 0,
    };

    esp_zb_on_off_cluster_cfg_t on_off_cfg = {
        .on_off = false,
    };

    esp_zb_cluster_list_t *cluster_list = esp_zb_zcl_cluster_list_create();
    esp_zb_attribute_list_t *basic_cluster = esp_zb_basic_cluster_create(&basic_cfg);
    esp_zb_attribute_list_t *identify_cluster = esp_zb_identify_cluster_create(&identify_cfg);
    esp_zb_attribute_list_t *on_off_cluster = esp_zb_on_off_cluster_create(&on_off_cfg);

    esp_zb_cluster_list_add_basic_cluster(cluster_list, basic_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_identify_cluster(cluster_list, identify_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);
    esp_zb_cluster_list_add_on_off_cluster(cluster_list, on_off_cluster, ESP_ZB_ZCL_CLUSTER_SERVER_ROLE);

    esp_zb_ep_list_t *ep_list = esp_zb_ep_list_create();
    esp_zb_endpoint_config_t endpoint_cfg = {
        .endpoint = HA_ON_OFF_ENDPOINT,
        .app_profile_id = ESP_ZB_AF_HA_PROFILE_ID,
        .app_device_id = ZB_ENDPOINT_DEVICE_ID,
        .app_device_version = ZB_ENDPOINT_DEVICE_VERSION,
    };

    esp_zb_ep_list_add_ep(ep_list, cluster_list, endpoint_cfg);
    esp_zb_device_register(ep_list);

    esp_zb_core_action_handler_register(zb_action_handler);
    esp_zb_set_primary_network_channel_set(ZB_PRIMARY_CHANNEL_MASK);

    esp_zb_start(false);

    bool steering_started = false;

    while (true) {
        if (!steering_started) {
            int level = gpio_get_level(ZB_BOOT_BUTTON_GPIO);
            if (level == ZB_BUTTON_ACTIVE_LEVEL) {
                ESP_LOGI(TAG, "Boton BOOT presionado, entrando en modo de sincronizacion");
                esp_zb_bdb_start_top_level_commissioning(ESP_ZB_BDB_MODE_NETWORK_STEERING);
                steering_started = true;
            }
        }
        esp_zb_main_loop_iteration();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << ZB_OUTPUT_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    set_output_level(false);

    gpio_config_t button_conf = {
        .pin_bit_mask = 1ULL << ZB_BOOT_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&button_conf));

    esp_zb_platform_config_t config = {
        .radio_config = ESP_ZB_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_ZB_DEFAULT_HOST_CONFIG(),
    };
    ESP_ERROR_CHECK(esp_zb_platform_config(&config));

    xTaskCreate(zigbee_task, "zigbee_task", 8192, NULL, 5, NULL);
}
