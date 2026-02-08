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

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "rotary_encoder.h"

static const char *TAG = "rotary_encoder";

#define DEBOUNCE_TIME_US 5000   // Reduced for better responsiveness
#define BUTTON_DEBOUNCE_TIME_US 50000

typedef struct {
    int clk_gpio;
    int dt_gpio;
    int sw_gpio;
    encoder_rotation_callback_t rotation_callback;
    encoder_button_callback_t button_callback;
    int8_t last_encoded;
    int64_t last_rotation_time;
    int64_t last_button_time;
    uint8_t button_state;
    int8_t last_direction;  // Track last direction to prevent double-triggering
} encoder_state_t;

static encoder_state_t encoder_state = {0};
static QueueHandle_t encoder_event_queue = NULL;

typedef struct {
    uint8_t type;
    int8_t value;
} encoder_event_t;

#define EVENT_TYPE_ROTATION 1
#define EVENT_TYPE_BUTTON 2

static void IRAM_ATTR encoder_clk_isr_handler(void* arg)
{
    int64_t now = esp_timer_get_time();
    
    if ((now - encoder_state.last_rotation_time) < DEBOUNCE_TIME_US) {
        return;
    }
    
    int clk_state = gpio_get_level(encoder_state.clk_gpio);
    int dt_state = gpio_get_level(encoder_state.dt_gpio);
    
    int encoded = (clk_state << 1) | dt_state;
    int sum = (encoder_state.last_encoded << 2) | encoded;
    
    encoder_event_t event = {0};
    event.type = EVENT_TYPE_ROTATION;
    int8_t direction = 0;
    
    // Simplified quadrature decoding - only trigger on specific transitions
    // This ensures one event per detent (click)
    if (sum == 0b1101 || sum == 0b0100) {
        direction = ENCODER_DIRECTION_CW;
    } else if (sum == 0b1110 || sum == 0b1000) {
        direction = ENCODER_DIRECTION_CCW;
    }
    
    // Only send event if direction changed or is new
    if (direction != 0 && direction != encoder_state.last_direction) {
        event.value = direction;
        xQueueSendFromISR(encoder_event_queue, &event, NULL);
        encoder_state.last_rotation_time = now;
        encoder_state.last_direction = direction;
    } else if (direction == 0) {
        // Reset direction tracking when encoder is at rest
        encoder_state.last_direction = 0;
    }
    
    encoder_state.last_encoded = encoded;
}

static void IRAM_ATTR encoder_dt_isr_handler(void* arg)
{
    encoder_clk_isr_handler(arg);
}

static void IRAM_ATTR encoder_button_isr_handler(void* arg)
{
    int64_t now = esp_timer_get_time();
    
    if ((now - encoder_state.last_button_time) < BUTTON_DEBOUNCE_TIME_US) {
        return;
    }
    
    encoder_state.last_button_time = now;
    
    int button_level = gpio_get_level(encoder_state.sw_gpio);
    
    encoder_event_t event = {0};
    event.type = EVENT_TYPE_BUTTON;
    event.value = (button_level == 0) ? ENCODER_BUTTON_PRESSED : ENCODER_BUTTON_RELEASED;
    
    xQueueSendFromISR(encoder_event_queue, &event, NULL);
}

static void encoder_task(void* arg)
{
    encoder_event_t event;
    
    while (1) {
        if (xQueueReceive(encoder_event_queue, &event, portMAX_DELAY)) {
            if (event.type == EVENT_TYPE_ROTATION) {
                if (encoder_state.rotation_callback) {
                    encoder_state.rotation_callback((encoder_direction_t)event.value);
                }
            } else if (event.type == EVENT_TYPE_BUTTON) {
                if (encoder_state.button_callback) {
                    encoder_state.button_callback((encoder_button_state_t)event.value);
                }
            }
        }
    }
}

void rotary_encoder_init(int clk_gpio, int dt_gpio, int sw_gpio,
                         encoder_rotation_callback_t rotation_cb,
                         encoder_button_callback_t button_cb)
{
    ESP_LOGI(TAG, "Initializing rotary encoder: CLK=%d, DT=%d, SW=%d", clk_gpio, dt_gpio, sw_gpio);
    
    encoder_state.clk_gpio = clk_gpio;
    encoder_state.dt_gpio = dt_gpio;
    encoder_state.sw_gpio = sw_gpio;
    encoder_state.rotation_callback = rotation_cb;
    encoder_state.button_callback = button_cb;
    encoder_state.last_encoded = 0;
    encoder_state.last_rotation_time = 0;
    encoder_state.last_button_time = 0;
    encoder_state.button_state = ENCODER_BUTTON_RELEASED;
    encoder_state.last_direction = 0;
    
    encoder_event_queue = xQueueCreate(10, sizeof(encoder_event_t));
    
    gpio_config_t io_conf = {0};
    esp_err_t ret;
    
    if (clk_gpio >= 0 && dt_gpio >= 0) {
        io_conf.intr_type = GPIO_INTR_ANYEDGE;
        io_conf.mode = GPIO_MODE_INPUT;
        io_conf.pin_bit_mask = (1ULL << clk_gpio) | (1ULL << dt_gpio);
        io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
        gpio_config(&io_conf);
        
        ret = gpio_install_isr_service(0);
        if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Failed to install ISR service: %s", esp_err_to_name(ret));
        }
        
        gpio_isr_handler_add(clk_gpio, encoder_clk_isr_handler, NULL);
        gpio_isr_handler_add(dt_gpio, encoder_dt_isr_handler, NULL);
        
        encoder_state.last_encoded = (gpio_get_level(clk_gpio) << 1) | gpio_get_level(dt_gpio);
        
        ESP_LOGI(TAG, "Encoder rotation pins configured");
    }
    
    if (sw_gpio >= 0) {
        io_conf.intr_type = GPIO_INTR_ANYEDGE;
        io_conf.mode = GPIO_MODE_INPUT;
        io_conf.pin_bit_mask = (1ULL << sw_gpio);
        io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
        gpio_config(&io_conf);
        
        gpio_isr_handler_add(sw_gpio, encoder_button_isr_handler, NULL);
        
        ESP_LOGI(TAG, "Encoder button pin configured");
    }
    
    xTaskCreate(encoder_task, "encoder_task", 4096, NULL, 10, NULL);
    
    ESP_LOGI(TAG, "Rotary encoder initialized successfully");
}

void rotary_encoder_deinit(void)
{
    if (encoder_state.clk_gpio >= 0) {
        gpio_isr_handler_remove(encoder_state.clk_gpio);
    }
    if (encoder_state.dt_gpio >= 0) {
        gpio_isr_handler_remove(encoder_state.dt_gpio);
    }
    if (encoder_state.sw_gpio >= 0) {
        gpio_isr_handler_remove(encoder_state.sw_gpio);
    }
    
    if (encoder_event_queue) {
        vQueueDelete(encoder_event_queue);
        encoder_event_queue = NULL;
    }
    
    ESP_LOGI(TAG, "Rotary encoder deinitialized");
}
