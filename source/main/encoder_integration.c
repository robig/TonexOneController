/*
 Copyright (C) 2024  Greg Smith

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
 
*/

#include "sdkconfig.h"
#include "esp_log.h"

static const char *TAG = "encoder_integration";

#ifdef CONFIG_TONEX_CONTROLLER_ROTARY_ENCODER_ENABLE

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "main.h"
#include "rotary_encoder.h"
#include "control.h"


static void encoder_rotation_handler(encoder_direction_t direction)
{
    if (direction == ENCODER_DIRECTION_CW) {
        ESP_LOGI(TAG, "Encoder CW - Next preset");
        control_request_preset_up();
    } else if (direction == ENCODER_DIRECTION_CCW) {
        ESP_LOGI(TAG, "Encoder CCW - Previous preset");
        control_request_preset_down();
    }
}

static void encoder_button_handler(encoder_button_state_t state)
{
    if (state == ENCODER_BUTTON_PRESSED) {
        ESP_LOGI(TAG, "Encoder button pressed");
        control_trigger_tap_tempo();
    }
}

void encoder_integration_init(void)
{
#ifdef ENCODER_CLK_GPIO
    int clk_gpio = ENCODER_CLK_GPIO;
    int dt_gpio = ENCODER_DT_GPIO;
    int sw_gpio = ENCODER_SW_GPIO;
    
    ESP_LOGI(TAG, "Initializing encoder integration");
    ESP_LOGI(TAG, "  CLK GPIO: %d", clk_gpio);
    ESP_LOGI(TAG, "  DT GPIO: %d", dt_gpio);
    ESP_LOGI(TAG, "  SW GPIO: %d", sw_gpio);
    
    rotary_encoder_init(clk_gpio, dt_gpio, sw_gpio,
                       encoder_rotation_handler,
                       encoder_button_handler);
    
    ESP_LOGI(TAG, "Encoder integration initialized - Rotation: Preset switching, Button: Tap tempo");
#else
    ESP_LOGI(TAG, "Encoder pins not defined for this platform");
#endif
}

#else

void encoder_integration_init(void)
{
    ESP_LOGI(TAG, "Encoder integration disabled");
}

#endif
