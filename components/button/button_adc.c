
// Copyright 2020 Espressif Systems (Shanghai) Co. Ltd.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
#include <string.h>
#include "esp_log.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "button_adc.h"
#include "esp_timer.h"

static const char *TAG = "adc button";

#define ADC_BTN_CHECK(a, str, ret_val) \
    if (!(a)) { \
        ESP_LOGE(TAG, "%s(%d): %s", __FUNCTION__, __LINE__, str); \
        return (ret_val); \
    }

#define NO_OF_SAMPLES   CONFIG_ADC_BUTTON_SAMPLE_TIMES
#define ADC_BUTTON_ATTEN       ADC_ATTEN_DB_12

#if CONFIG_IDF_TARGET_ESP32C3
#define ADC_CHANNEL_MAX 5
#elif CONFIG_IDF_TARGET_ESP32S3
#define ADC_CHANNEL_MAX 10
#elif CONFIG_IDF_TARGET_ESP32
#define ADC_CHANNEL_MAX 8
#else
#define ADC_CHANNEL_MAX 10
#endif

#define ADC_BUTTON_MAX_CHANNEL CONFIG_ADC_BUTTON_MAX_CHANNEL
#define ADC_BUTTON_MAX_BUTTON  CONFIG_ADC_BUTTON_MAX_BUTTON_PER_CHANNEL


typedef struct {
    uint16_t min;
    uint16_t max;
} button_data_t;

typedef struct {
    adc_channel_t channel;
    uint8_t is_init;
    button_data_t btns[ADC_BUTTON_MAX_BUTTON];
    uint64_t last_time;
} btn_adc_channel_t;

typedef struct {
    bool is_configured;
    adc_cali_handle_t cali_handle;
    adc_oneshot_unit_handle_t adc_handle;
    btn_adc_channel_t ch[ADC_BUTTON_MAX_CHANNEL];
    uint8_t ch_num;
} adc_button_t;

static adc_button_t g_button = {0};

/* ---------------- Helper Functions ---------------- */

static int find_unused_channel(void)
{
    for (size_t i = 0; i < ADC_BUTTON_MAX_CHANNEL; i++) {
        if (0 == g_button.ch[i].is_init) {
            return i;
        }
    }
    return -1;
}

static int find_channel(adc_channel_t channel)
{
    for (size_t i = 0; i < ADC_BUTTON_MAX_CHANNEL; i++) {
        if (channel == g_button.ch[i].channel) {
            return i;
        }
    }
    return -1;
}

static bool adc_calibration_init(void)
{
    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_BUTTON_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    if (adc_cali_create_scheme_curve_fitting(&cali_config, &g_button.cali_handle) == ESP_OK) {
        ESP_LOGI(TAG, "ADC calibration initialized (curve fitting)");
        return true;
    }
    ESP_LOGW(TAG, "ADC calibration not supported, continue without calibration");
    return false;
}

/* ---------------- API Implementations ---------------- */

esp_err_t button_adc_init(const button_adc_config_t *config)
{
    ADC_BTN_CHECK(NULL != config, "Pointer of config is invalid", ESP_ERR_INVALID_ARG);
    ADC_BTN_CHECK(config->adc_channel < ADC_CHANNEL_MAX, "channel out of range", ESP_ERR_NOT_SUPPORTED);
    ADC_BTN_CHECK(config->button_index < ADC_BUTTON_MAX_BUTTON, "button_index out of range", ESP_ERR_NOT_SUPPORTED);
    ADC_BTN_CHECK(config->max > 0, "key max voltage invalid", ESP_ERR_INVALID_ARG);

    int ch_index = find_channel(config->adc_channel);
    if (ch_index >= 0) {
        ADC_BTN_CHECK(g_button.ch[ch_index].btns[config->button_index].max == 0, "button_index already used", ESP_ERR_INVALID_STATE);
    } else {
        int unused_ch_index = find_unused_channel();
        ADC_BTN_CHECK(unused_ch_index >= 0, "exceed max channel number", ESP_ERR_INVALID_STATE);
        ch_index = unused_ch_index;
    }

    /** initialize adc (once only) */
    if (!g_button.is_configured) {
        adc_oneshot_unit_init_cfg_t init_config = {
            .unit_id = ADC_UNIT_1,
        };
        ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &g_button.adc_handle));

        adc_calibration_init();
        g_button.is_configured = true;
    }

    /** initialize adc channel */
    if (0 == g_button.ch[ch_index].is_init) {
        adc_oneshot_chan_cfg_t chan_cfg = {
            .atten = ADC_BUTTON_ATTEN,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        ESP_ERROR_CHECK(adc_oneshot_config_channel(g_button.adc_handle, config->adc_channel, &chan_cfg));
        g_button.ch[ch_index].channel = config->adc_channel;
        g_button.ch[ch_index].is_init = 1;
        g_button.ch[ch_index].last_time = 0;
    }

    g_button.ch[ch_index].btns[config->button_index].max = config->max;
    g_button.ch[ch_index].btns[config->button_index].min = config->min;
    g_button.ch_num++;

    return ESP_OK;
}

esp_err_t button_adc_deinit(adc_channel_t channel, int button_index)
{
    ADC_BTN_CHECK(channel < ADC_CHANNEL_MAX, "channel out of range", ESP_ERR_INVALID_ARG);
    ADC_BTN_CHECK(button_index < ADC_BUTTON_MAX_BUTTON, "button_index out of range", ESP_ERR_INVALID_ARG);

    int ch_index = find_channel(channel);
    ADC_BTN_CHECK(ch_index >= 0, "can't find channel", ESP_ERR_INVALID_ARG);

    g_button.ch[ch_index].btns[button_index].max = 0;
    g_button.ch[ch_index].btns[button_index].min = 0;

    uint8_t unused_button = 0;
    for (size_t i = 0; i < ADC_BUTTON_MAX_BUTTON; i++) {
        if (0 == g_button.ch[ch_index].btns[i].max) {
            unused_button++;
        }
    }
    if (unused_button == ADC_BUTTON_MAX_BUTTON && g_button.ch[ch_index].is_init) {
        g_button.ch[ch_index].is_init = 0;
        g_button.ch[ch_index].channel = ADC_CHANNEL_MAX;
        ESP_LOGD(TAG, "all button unused on channel %d", ch_index);
    }

    uint8_t unused_ch = 0;
    for (size_t i = 0; i < ADC_BUTTON_MAX_CHANNEL; i++) {
        if (0 == g_button.ch[i].is_init) {
            unused_ch++;
        }
    }
    if (unused_ch == ADC_BUTTON_MAX_CHANNEL && g_button.is_configured) {
        if (g_button.cali_handle) {
            adc_cali_delete_scheme_curve_fitting(g_button.cali_handle);
            g_button.cali_handle = NULL;
        }
        if (g_button.adc_handle) {
            adc_oneshot_del_unit(g_button.adc_handle);
            g_button.adc_handle = NULL;
        }
        g_button.is_configured = false;
        memset(&g_button, 0, sizeof(adc_button_t));
        ESP_LOGD(TAG, "all channel unused, deinit adc");
    }

    return ESP_OK;
}

static uint32_t get_adc_voltage(adc_channel_t channel)
{
    uint32_t adc_reading = 0;
    int val = 0;

    for (int i = 0; i < NO_OF_SAMPLES; i++) {
        int raw;
        adc_oneshot_read(g_button.adc_handle, channel, &raw);
        adc_reading += raw;
    }
    adc_reading /= NO_OF_SAMPLES;

    if (g_button.cali_handle) {
        adc_cali_raw_to_voltage(g_button.cali_handle, adc_reading, &val);
    } else {
        val = adc_reading; // nếu không có hiệu chuẩn
    }

    ESP_LOGV(TAG, "Raw: %d  Voltage: %dmV", adc_reading, val);
    return val;
}

uint8_t button_adc_get_key_level(void *button_index)
{
    static uint16_t vol = 0;
    uint32_t ch = ADC_BUTTON_SPLIT_CHANNEL(button_index);
    uint32_t index = ADC_BUTTON_SPLIT_INDEX(button_index);
    ADC_BTN_CHECK(ch < ADC_CHANNEL_MAX, "channel out of range", 0);
    ADC_BTN_CHECK(index < ADC_BUTTON_MAX_BUTTON, "button_index out of range", 0);
    int ch_index = find_channel(ch);
    ADC_BTN_CHECK(ch_index >= 0, "The button_index is not init", 0);

    if ((esp_timer_get_time() - g_button.ch[ch_index].last_time) > 1000) {
        vol = get_adc_voltage(ch);
        g_button.ch[ch_index].last_time = esp_timer_get_time();
    }

    if (vol <= g_button.ch[ch_index].btns[index].max &&
        vol > g_button.ch[ch_index].btns[index].min) {
        return 1;
    }
    return 0;
}
