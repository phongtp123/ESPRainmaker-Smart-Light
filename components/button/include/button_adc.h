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
#ifndef __IOT_BUTTON_ADC_H__
#define __IOT_BUTTON_ADC_H__

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"   

#ifdef __cplusplus
extern "C" {
#endif

#define ADC_BUTTON_COMBINE(channel, index) ((channel)<<8 | (index))
#define ADC_BUTTON_SPLIT_INDEX(data) ((uint32_t)(data)&0xff)
#define ADC_BUTTON_SPLIT_CHANNEL(data) (((uint32_t)(data) >> 8) & 0xff)

/**
 * @brief adc button configuration
 */
typedef struct {
    adc_channel_t adc_channel;     /**< Kênh ADC (API mới không còn adc1_channel_t) */
    uint8_t button_index;          /**< button index trên kênh */
    uint16_t min;                  /**< min voltage (mV) tương ứng với button */
    uint16_t max;                  /**< max voltage (mV) tương ứng với button */
} button_adc_config_t;

/**
 * @brief Initialize adc button
 *
 * @param config pointer tới cấu hình
 *
 * @return ESP_OK nếu thành công
 */
esp_err_t button_adc_init(const button_adc_config_t *config);

/**
 * @brief Deinitialize adc button
 *
 * @param channel ADC channel
 * @param button_index chỉ số nút
 *
 * @return ESP_OK nếu thành công
 */
esp_err_t button_adc_deinit(adc_channel_t channel, int button_index);

/**
 * @brief Get the adc button level
 *
 * @param button_index kết hợp channel & index bằng macro ADC_BUTTON_COMBINE
 *
 * @return 0: Not pressed, 1: Pressed
 */
uint8_t button_adc_get_key_level(void *button_index);

#ifdef __cplusplus
}
#endif

#endif /**< __IOT_BUTTON_ADC_H__ */
