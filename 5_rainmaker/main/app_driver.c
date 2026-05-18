/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/

#include <stdio.h>
#include "esp_log.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "iot_button.h"
#include "light_driver.h"

#include <esp_rmaker_utils.h>

#include DEVELOPMENT_BOARD
#include "app_priv.h"

#define TAG "app_driver"

#define REBOOT_DELAY        2

static bool g_output_state = true;

static void push_btn_cb(void *arg)
{
    app_driver_set_state(!g_output_state);
}

static void factory_reset_trigger(void *arg)
{
    esp_rmaker_factory_reset(0, REBOOT_DELAY);
}

void app_driver_init()
{
    /* Configure push button */
    button_config_t btn_cfg = {
        .type = BUTTON_TYPE_GPIO,
        .gpio_button_config = {
            .gpio_num     = LIGHT_BUTTON_GPIO,
            .active_level = LIGHT_BUTTON_ACTIVE_LEVEL,
        },
    };
    button_handle_t btn_handle = iot_button_create(&btn_cfg);
    if (btn_handle) {
        /* Register a callback for a button short press event */
        iot_button_register_cb(btn_handle, BUTTON_SINGLE_CLICK, push_btn_cb);
        /* Register a callback for a button long press event */
        iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_START, factory_reset_trigger);
    }

    /**
     * @brief Light driver initialization
     */
    light_driver_config_t driver_config = {
        .gpio_red        = LIGHT_GPIO_RED,
        .gpio_green      = LIGHT_GPIO_GREEN,
        .gpio_blue       = LIGHT_GPIO_BLUE,
        .gpio_cold       = LIGHT_GPIO_COLD,
        .gpio_warm       = LIGHT_GPIO_WARM,
        .fade_period_ms  = LIGHT_FADE_PERIOD_MS,
        .blink_period_ms = LIGHT_BLINK_PERIOD_MS,
        .freq_hz         = LIGHT_FREQ_HZ,
        .clk_cfg         = LEDC_USE_APB_CLK,
        .duty_resolution = LEDC_TIMER_11_BIT,
    };
    ESP_ERROR_CHECK(light_driver_init(&driver_config));
    app_light_set_power(true);
}

int IRAM_ATTR app_driver_set_state(bool state)
{
    if (g_output_state != state) {
        g_output_state = state;
        if (g_output_state) {
            // light on
            ESP_LOGI(TAG, "Light ON");
            light_driver_set_switch(true);
        } else {
            // light off
            ESP_LOGI(TAG, "Light OFF");
            light_driver_set_switch(false);
        }
    }
    return ESP_OK;
}

bool app_driver_get_state(void)
{
    return g_output_state;
}

esp_err_t app_light_set_power(bool power)
{
    if (power) {
        // light on
        light_driver_set_switch(true);
    } else {
        // light off
        light_driver_set_switch(false);
    }
    return ESP_OK;
}

esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness)
{
    return light_driver_set_hsv(hue,saturation, brightness);
}

esp_err_t app_light_set_brightness(uint16_t brightness)
{
    return light_driver_set_value(brightness);
}

esp_err_t app_light_set_hue(uint16_t hue)
{
    return light_driver_set_hue(hue);
}

esp_err_t app_light_set_saturation(uint16_t saturation)
{
    return light_driver_set_saturation(saturation);
}




// #include <stdio.h>
// #include "esp_log.h"

// #include "freertos/FreeRTOS.h"
// #include "freertos/semphr.h"
// #include "freertos/task.h"

// #include "iot_button.h"
// #include "esp_rmaker_utils.h"

// #include "driver/rmt.h"
// #include "led_strip.h"

// #include DEVELOPMENT_BOARD
// #include "app_priv.h"

// #define TAG "app_driver"
// #define REBOOT_DELAY        2

// #define LED_STRIP_GPIO 8              // GPIO WS2812
// #define LED_STRIP_LED_COUNT 4         // Số lượng LED
// #define RMT_TX_CHANNEL RMT_CHANNEL_0  // Kênh RMT

// /* Trạng thái và tham số màu */
// static bool g_output_state = true;
// static uint32_t g_hue = 0;
// static uint32_t g_saturation = 50;
// static uint32_t g_brightness = 100;

// static led_strip_t *strip = NULL;

// /* ---------------- Chuyển HSV sang RGB ---------------- */
// static void hsv2rgb(uint32_t h, uint32_t s, uint32_t v, uint32_t *r, uint32_t *g, uint32_t *b)
// {
// h %= 360; // h -> [0,360]
//     uint32_t rgb_max = v * 2.55f;
//     uint32_t rgb_min = rgb_max * (100 - s) / 100.0f;

//     uint32_t i = h / 60;
//     uint32_t diff = h % 60;

//     // RGB adjustment amount by hue
//     uint32_t rgb_adj = (rgb_max - rgb_min) * diff / 60;

//     switch (i) {
//     case 0:
//         *r = rgb_max;
//         *g = rgb_min + rgb_adj;
//         *b = rgb_min;
//         break;
//     case 1:
//         *r = rgb_max - rgb_adj;
//         *g = rgb_max;
//         *b = rgb_min;
//         break;
//     case 2:
//         *r = rgb_min;
//         *g = rgb_max;
//         *b = rgb_min + rgb_adj;
//         break;
//     case 3:
//         *r = rgb_min;
//         *g = rgb_max - rgb_adj;
//         *b = rgb_max;
//         break;
//     case 4:
//         *r = rgb_min + rgb_adj;
//         *g = rgb_min;
//         *b = rgb_max;
//         break;
//     default:
//         *r = rgb_max;
//         *g = rgb_min;
//         *b = rgb_max - rgb_adj;
//         break;
//     }
// }

// /* ---------------- Nút nhấn ---------------- */
// static void push_btn_cb(void *arg)
// {
//     app_driver_set_state(!g_output_state);
// }

// static void factory_reset_trigger(void *arg)
// {
//     esp_rmaker_factory_reset(0, REBOOT_DELAY);
// }

// /* ---------------- Khởi tạo LED ---------------- */
// static esp_err_t led_strip_init(void)
// {
//     rmt_config_t config = RMT_DEFAULT_CONFIG_TX(LED_STRIP_GPIO, RMT_TX_CHANNEL);
//     config.clk_div = 2; // tốc độ 40MHz
//     ESP_ERROR_CHECK(rmt_config(&config));
//     ESP_ERROR_CHECK(rmt_driver_install(config.channel, 0, 0));

//     led_strip_config_t strip_config = LED_STRIP_DEFAULT_CONFIG(LED_STRIP_LED_COUNT, (led_strip_dev_t)config.channel);
//     strip = led_strip_new_rmt_ws2812(&strip_config);
//     if (!strip) {
//         ESP_LOGE(TAG, "Failed to initialize WS2812 strip");
//         return ESP_FAIL;
//     }

//     strip->clear(strip, 100);
//     ESP_LOGI(TAG, "WS2812 LED strip initialized on GPIO %d", LED_STRIP_GPIO);
//     return ESP_OK;
// }

// /* ---------------- Áp dụng màu HSV cho tất cả LED ---------------- */
// static void apply_hsv_to_strip(uint32_t h, uint32_t s, uint32_t v)
// {
//     uint32_t r, g, b;
//     hsv2rgb(h, s, v, &r, &g, &b);
//     for (int i = 0; i < LED_STRIP_LED_COUNT; i++) {
//         strip->set_pixel(strip, i, r, g, b);
//     }
//     strip->refresh(strip, 100);
// }

// /* ---------------- app_driver_init ---------------- */
// void app_driver_init()
// {
//     /* Nút nhấn */
//     button_config_t btn_cfg = {
//         .type = BUTTON_TYPE_GPIO,
//         .gpio_button_config = {
//             .gpio_num     = LIGHT_BUTTON_GPIO,
//             .active_level = LIGHT_BUTTON_ACTIVE_LEVEL,
//         },
//     };
//     button_handle_t btn_handle = iot_button_create(&btn_cfg);
//     if (btn_handle) {
//         iot_button_register_cb(btn_handle, BUTTON_SINGLE_CLICK, push_btn_cb);
//         iot_button_register_cb(btn_handle, BUTTON_LONG_PRESS_START, factory_reset_trigger);
//     }

//     /* LED driver */
//     esp_err_t err = led_strip_init();
//     if (err != ESP_OK) {
//         ESP_LOGE(TAG, "WS2812 init failed");
//         return;
//     }
//     apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
// }

// /* ---------------- Bật/tắt đèn ---------------- */
// int IRAM_ATTR app_driver_set_state(bool state)
// {
//     if (g_output_state != state) {
//         g_output_state = state;
//         if (g_output_state) {
//             ESP_LOGI(TAG, "Light ON");
//             apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
//         } else {
//             ESP_LOGI(TAG, "Light OFF");
//             strip->clear(strip, 100);
//         }
//     }
//     return ESP_OK;
// }

// bool app_driver_get_state(void)
// {
//     return g_output_state;
// }

// /* ---------------- Điều khiển màu sáng ---------------- */
// esp_err_t app_light_set(uint32_t hue, uint32_t saturation, uint32_t brightness)
// {
//     g_hue = hue;
//     g_saturation = saturation;
//     g_brightness = brightness;
//     if (g_output_state) apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
//     return ESP_OK;
// }

// esp_err_t app_light_set_power(bool power)
// {
//     g_output_state = power;
//     if (power)
//         apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
//     else
//         strip->clear(strip, 100);
//     return ESP_OK;
// }

// esp_err_t app_light_set_brightness(uint16_t brightness)
// {
//     g_brightness = brightness;
//     if (g_output_state) apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
//     return ESP_OK;
// }

// esp_err_t app_light_set_hue(uint16_t hue)
// {
//     g_hue = hue;
//     if (g_output_state) apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
//     return ESP_OK;
// }

// esp_err_t app_light_set_saturation(uint16_t saturation)
// {
//     g_saturation = saturation;
//     if (g_output_state) apply_hsv_to_strip(g_hue, g_saturation, g_brightness);
//     return ESP_OK;
// }
