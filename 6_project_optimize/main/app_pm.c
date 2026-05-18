
#include <stdio.h>
#include "esp_log.h"
#include "esp_pm.h"
#include "app_priv.h"

#if CONFIG_PM_ENABLE

#define LIGHT_EXAMPLE_MAX_CPU_FREQ_MHZ (160)
#define LIGHT_EXAMPLE_MIN_CPU_FREQ_MHZ (10)

static const char *TAG = "app-pm";
static bool g_pm_lock_acquired = false;
static esp_pm_lock_handle_t g_pm_apb_lock = NULL;

esp_err_t app_pm_init()
{
#if CONFIG_PM_ENABLE
    ESP_LOGI(TAG, "Initializing Power Management...");
    
    // Configure dynamic frequency scaling with auto light sleep
#if CONFIG_IDF_TARGET_ESP32C3
    esp_pm_config_esp32c3_t pm_config = {
#elif CONFIG_IDF_TARGET_ESP32
    esp_pm_config_esp32_t pm_config = {
#elif CONFIG_IDF_TARGET_ESP32S2
    esp_pm_config_esp32s2_t pm_config = {
#endif
        .max_freq_mhz = LIGHT_EXAMPLE_MAX_CPU_FREQ_MHZ,
        .min_freq_mhz = LIGHT_EXAMPLE_MIN_CPU_FREQ_MHZ,
#if CONFIG_FREERTOS_USE_TICKLESS_IDLE
        .light_sleep_enable = true  // CRITICAL: Enable auto light sleep
#endif
    };
    
    esp_err_t ret = esp_pm_configure(&pm_config);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "Power management configured successfully");
        ESP_LOGI(TAG, "  Max CPU freq: %d MHz", pm_config.max_freq_mhz);
        ESP_LOGI(TAG, "  Min CPU freq: %d MHz", pm_config.min_freq_mhz);
#if CONFIG_FREERTOS_USE_TICKLESS_IDLE
        ESP_LOGI(TAG, "  Auto light sleep: ENABLED");
#else
        ESP_LOGW(TAG, "  Auto light sleep: DISABLED (tickless idle not enabled)");
#endif
    } else {
        ESP_LOGE(TAG, "Power management configuration FAILED: %s", esp_err_to_name(ret));
        return ret;
    }
#endif // CONFIG_PM_ENABLE

    // Create APB frequency lock (but don't acquire yet)
    if (g_pm_apb_lock == NULL) {
        ret = esp_pm_lock_create(ESP_PM_APB_FREQ_MAX, 0, "l_apb", &g_pm_apb_lock);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to create PM APB lock: %s", esp_err_to_name(ret));
            return ret;
        }
        ESP_LOGI(TAG, "PM APB lock created successfully");
    }

    return ESP_OK;
}

esp_err_t app_pm_lock_acquire()
{
    if (!g_pm_lock_acquired && g_pm_apb_lock != NULL) {
        esp_err_t ret = esp_pm_lock_acquire(g_pm_apb_lock);
        if (ret == ESP_OK) {
            g_pm_lock_acquired = true;
            ESP_LOGI(TAG, "PM lock acquired - preventing light sleep");
        } else {
            ESP_LOGE(TAG, "Failed to acquire PM lock: %s", esp_err_to_name(ret));
            return ret;
        }
    } else if (g_pm_lock_acquired) {
        ESP_LOGD(TAG, "PM lock already acquired");
    }
    return ESP_OK;
}

esp_err_t app_pm_lock_release()
{
    if (g_pm_lock_acquired && g_pm_apb_lock != NULL) {
        esp_err_t ret = esp_pm_lock_release(g_pm_apb_lock);
        if (ret == ESP_OK) {
            g_pm_lock_acquired = false;
            ESP_LOGI(TAG, "PM lock released - light sleep allowed");
        } else {
            ESP_LOGE(TAG, "Failed to release PM lock: %s", esp_err_to_name(ret));
            return ret;
        }
    } else if (!g_pm_lock_acquired) {
        ESP_LOGD(TAG, "PM lock already released");
    }
    return ESP_OK;
}

#else // CONFIG_PM_ENABLE not set

esp_err_t app_pm_init()
{
    ESP_LOGW("app-pm", "Power Management is DISABLED in sdkconfig");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t app_pm_lock_acquire()
{
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t app_pm_lock_release()
{
    return ESP_ERR_NOT_SUPPORTED;
}

#endif // CONFIG_PM_ENABLE