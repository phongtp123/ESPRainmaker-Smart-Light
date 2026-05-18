/* ESP32-C3 Light Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"

#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "lwip/sockets.h"
#include "lwip/err.h"
#include "lwip/sys.h"

#include "esp_rmaker_core.h"
#include "esp_rmaker_standard_params.h"
#include "esp_rmaker_standard_devices.h"
#include "esp_rmaker_ota.h"
#include "esp_rmaker_schedule.h"

#include "app_wifi.h"
#include "app_storage.h"
#include "app_priv.h"
#include "app_insights.h"

#include "light_driver.h"
#include <esp_insights.h>
#include "esp_diagnostics_metrics.h"


static const char *TAG = "rainmaker_insight";

static void app_light_metrics_task(void *pvParameter);

static uint16_t g_current_brightness = DEFAULT_BRIGHTNESS;
static uint16_t g_current_hue = DEFAULT_HUE;
static uint16_t g_current_saturation = DEFAULT_SATURATION;
static bool g_current_power = DEFAULT_POWER;

esp_rmaker_device_t *light_device;

extern const char ota_server_cert[] asm("_binary_server_crt_start");

/* Callback to handle commands received from the RainMaker cloud */
static esp_err_t write_cb(const esp_rmaker_device_t *device,
     const esp_rmaker_param_t *param,
            const esp_rmaker_param_val_t val,
             void *priv_data, 
             esp_rmaker_write_ctx_t *ctx)
{
    if (ctx) {
        ESP_LOGI(TAG, "Received write request via : %s", esp_rmaker_device_cb_src_to_str(ctx->src));
    }
    const char *device_name = esp_rmaker_device_get_name(device);
    const char *param_name = esp_rmaker_param_get_name(param);
    if (strcmp(param_name, ESP_RMAKER_DEF_POWER_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %s for %s - %s",
                val.val.b? "true" : "false", device_name, param_name);
        g_current_power = val.val.b;
        app_light_set_power(val.val.b);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_BRIGHTNESS_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %d for %s - %s",
                val.val.i, device_name, param_name);
        g_current_brightness = val.val.i;
        app_light_set_brightness(val.val.i);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_HUE_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %d for %s - %s",
                val.val.i, device_name, param_name);    
        g_current_hue = val.val.i;
        app_light_set_hue(val.val.i);
    } else if (strcmp(param_name, ESP_RMAKER_DEF_SATURATION_NAME) == 0) {
        ESP_LOGI(TAG, "Received value = %d for %s - %s",
                val.val.i, device_name, param_name);
        g_current_saturation = val.val.i;
        app_light_set_saturation(val.val.i);
    } else {
        /* Silently ignoring invalid params */
        return ESP_OK;
    }
    esp_rmaker_param_update_and_report(param, val);
    return ESP_OK;
}




static void app_light_metrics_task(void *pvParameter)
{
#ifdef CONFIG_ESP_INSIGHTS_ENABLED
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    ESP_LOGI(TAG, "Starting Light Metrics Task");

    // Dùng chung path "light" để gộp vào một đồ thị
    esp_diag_metrics_register("smartlight", "brightness", "Brightness", "light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("brightness", "%");

    esp_diag_metrics_register("smartlight", "hue", "Hue", "light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("hue", "°");

    esp_diag_metrics_register("smartlight", "saturation", "Saturation", "light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("saturation", "%");

    esp_diag_metrics_register("smartlight", "power", "Power", "light", ESP_DIAG_DATA_TYPE_UINT);
    esp_diag_metrics_add_unit("power", "state");

    ESP_LOGI(TAG, "Light metrics registered successfully");

    while (1) {
        esp_diag_metrics_add_uint("brightness", g_current_brightness);
        esp_diag_metrics_add_uint("hue", g_current_hue);
        esp_diag_metrics_add_uint("saturation", g_current_saturation);
        esp_diag_metrics_add_uint("power", g_current_power ? 1 : 0);

        vTaskDelay(pdMS_TO_TICKS(5000));
    }
#else
    vTaskDelete(NULL);
#endif
}


void app_main()
{
    int i = 0;
    esp_err_t err = ESP_OK;
    ESP_LOGE(TAG, "app_main");

    /**
     * @brief NVS Flash initialization
     */
    ESP_LOGI(TAG, "NVS Flash initialization");
    app_storage_init();

    /**
     * @brief Power Manager initialization
     */
    app_pm_init();
    
    /**
     * @brief Application driver initialization
     */
    ESP_LOGI(TAG, "Application driver initialization");
    app_driver_init();

    /**
     * @brief Initialize Wi-Fi. Note that, this should be called before esp_rmaker_init()
     */
    app_wifi_init();
    
    /**
     * @brief Initialize the ESP RainMaker Agent.
     * Note that this should be called after app_wifi_init() but before app_wifi_start()
     * */
    esp_rmaker_config_t rainmaker_cfg = {
        .enable_time_sync = false,
    };
    esp_rmaker_node_t *node = esp_rmaker_node_init(&rainmaker_cfg, "ESP RainMaker Device", "Lightbulb");
    if (!node) {
        ESP_LOGE(TAG, "Could not initialise node. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    /* Create a device and add the relevant parameters to it */
    light_device = esp_rmaker_lightbulb_device_create("Light", NULL, DEFAULT_POWER);
    esp_rmaker_device_add_cb(light_device, write_cb, NULL);

    esp_rmaker_device_add_param(light_device, esp_rmaker_brightness_param_create(ESP_RMAKER_DEF_BRIGHTNESS_NAME, DEFAULT_BRIGHTNESS));
    esp_rmaker_device_add_param(light_device, esp_rmaker_hue_param_create(ESP_RMAKER_DEF_HUE_NAME, DEFAULT_HUE));
    esp_rmaker_device_add_param(light_device, esp_rmaker_saturation_param_create(ESP_RMAKER_DEF_SATURATION_NAME, DEFAULT_SATURATION));

    esp_rmaker_node_add_device(node, light_device);


    /* Enable OTA */
    esp_rmaker_ota_config_t ota_config = {
        .server_cert = ota_server_cert,
    };
    esp_rmaker_ota_enable(&ota_config, OTA_USING_PARAMS);

    /* Enable timezone service which will be require for setting appropriate timezone
     * from the phone apps for scheduling to work correctly.
     * For more information on the various ways of setting timezone, please check
     * https://rainmaker.espressif.com/docs/time-service.html.
     */
    esp_rmaker_timezone_service_enable();

    /* Enable scheduling. */
    esp_rmaker_schedule_enable();

    /* Enable Insights. Requires CONFIG_ESP_INSIGHTS_ENABLED=y */
    app_insights_enable();

    /* Start the ESP RainMaker Agent */
    esp_rmaker_start();

    /* Start the Wi-Fi.
     * If the node is provisioned, it will start connection attempts,
     * else, it will start Wi-Fi provisioning. The function will return
     * after a connection has been successfully established
     */
    err = app_wifi_start(POP_TYPE_RANDOM);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not start Wifi. Aborting!!!");
        vTaskDelay(pdMS_TO_TICKS(5000));
        abort();
    }

    if (err == ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(3000)); 
        xTaskCreate(app_light_metrics_task, "light_metrics", 4096, NULL, 5, NULL);
    }

    // while (1) {
    //     ESP_LOGI(TAG, "[%02d] Hello world!", i++); 
    //     vTaskDelay(pdMS_TO_TICKS(5000));
    // }
}



























