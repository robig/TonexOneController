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

#ifdef ENCODER_MODE_UI_NAVIGATION
#include "tonex_params.h"
#include "usb_comms.h"

// UI navigation state
typedef enum {
    UI_NAV_PRESET = 0,
    UI_NAV_TEMPO,
    UI_NAV_COMPRESSOR,
    UI_NAV_MODULATION,
    UI_NAV_DELAY,
    UI_NAV_REVERB,
    UI_NAV_MAX
} ui_nav_element_t;

static ui_nav_element_t current_nav_element = UI_NAV_PRESET;

// Helper to get current parameter value (simplified - would need actual implementation)
static float get_current_bpm(void) {
    // TODO: Get actual BPM value from modeller
    return 120.0f; // Default for now
}

static float get_parameter_value(uint16_t param_index) {
    // TODO: Implement parameter value retrieval
    return 0.0f;
}
#endif


static void encoder_rotation_handler(encoder_direction_t direction)
{
#ifdef ENCODER_MODE_UI_NAVIGATION
    // UI Navigation mode - rotation changes value of selected element
    switch (current_nav_element) {
        case UI_NAV_PRESET:
            if (direction == ENCODER_DIRECTION_CW) {
                ESP_LOGI(TAG, "Encoder CW - Next preset");
                control_request_preset_up();
            } else {
                ESP_LOGI(TAG, "Encoder CCW - Previous preset");
                control_request_preset_down();
            }
            break;
            
        case UI_NAV_TEMPO:
            // Adjust BPM by ±1
            {
                float current_bpm = get_current_bpm();
                float new_bpm = (direction == ENCODER_DIRECTION_CW) ? current_bpm + 1.0f : current_bpm - 1.0f;
                // Clamp BPM to reasonable range (40-300)
                if (new_bpm < 40.0f) new_bpm = 40.0f;
                if (new_bpm > 300.0f) new_bpm = 300.0f;
                
                ESP_LOGI(TAG, "Encoder - Set tempo: %.0f BPM", new_bpm);
                usb_modify_parameter(TONEX_GLOBAL_BPM, new_bpm);
            }
            break;
            
        case UI_NAV_COMPRESSOR:
            // Toggle compressor on/off
            {
                float current_val = get_parameter_value(TONEX_PARAM_COMP_ENABLE);
                float new_val = (current_val > 0.5f) ? 0.0f : 1.0f;
                ESP_LOGI(TAG, "Encoder - Toggle compressor: %s", (new_val > 0.5f) ? "ON" : "OFF");
                usb_modify_parameter(TONEX_PARAM_COMP_ENABLE, new_val);
            }
            break;
            
        case UI_NAV_MODULATION:
            // Toggle modulation on/off
            {
                float current_val = get_parameter_value(TONEX_PARAM_MODULATION_ENABLE);
                float new_val = (current_val > 0.5f) ? 0.0f : 1.0f;
                ESP_LOGI(TAG, "Encoder - Toggle modulation: %s", (new_val > 0.5f) ? "ON" : "OFF");
                usb_modify_parameter(TONEX_PARAM_MODULATION_ENABLE, new_val);
            }
            break;
            
        case UI_NAV_DELAY:
            // Toggle delay on/off
            {
                float current_val = get_parameter_value(TONEX_PARAM_DELAY_ENABLE);
                float new_val = (current_val > 0.5f) ? 0.0f : 1.0f;
                ESP_LOGI(TAG, "Encoder - Toggle delay: %s", (new_val > 0.5f) ? "ON" : "OFF");
                usb_modify_parameter(TONEX_PARAM_DELAY_ENABLE, new_val);
            }
            break;
            
        case UI_NAV_REVERB:
            // Toggle reverb on/off
            {
                float current_val = get_parameter_value(TONEX_PARAM_REVERB_ENABLE);
                float new_val = (current_val > 0.5f) ? 0.0f : 1.0f;
                ESP_LOGI(TAG, "Encoder - Toggle reverb: %s", (new_val > 0.5f) ? "ON" : "OFF");
                usb_modify_parameter(TONEX_PARAM_REVERB_ENABLE, new_val);
            }
            break;
            
        default:
            break;
    }
#else
    // Tap Tempo mode - rotation changes presets
    if (direction == ENCODER_DIRECTION_CW) {
        ESP_LOGI(TAG, "Encoder CW - Next preset");
        control_request_preset_up();
    } else if (direction == ENCODER_DIRECTION_CCW) {
        ESP_LOGI(TAG, "Encoder CCW - Previous preset");
        control_request_preset_down();
    }
#endif
}

static void encoder_button_handler(encoder_button_state_t state)
{
    if (state == ENCODER_BUTTON_PRESSED) {
#ifdef ENCODER_MODE_UI_NAVIGATION
        // UI Navigation mode - button cycles through UI elements
        current_nav_element = (current_nav_element + 1) % UI_NAV_MAX;
        
        const char* nav_names[] = {
            "Preset",
            "Tempo",
            "Compressor",
            "Modulation",
            "Delay",
            "Reverb"
        };
        
        ESP_LOGI(TAG, "Encoder button - Navigate to: %s", nav_names[current_nav_element]);
        
        // TODO: Highlight selected element on display
        // This will require adding a function to the display module
        // control_request_ui_highlight(current_nav_element);
#else
        // Tap Tempo mode - button triggers tap tempo
        ESP_LOGI(TAG, "Encoder button pressed - Tap tempo");
        control_trigger_tap_tempo();
#endif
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
    
#ifdef ENCODER_MODE_UI_NAVIGATION
    ESP_LOGI(TAG, "Encoder integration initialized - Mode: UI Navigation");
    ESP_LOGI(TAG, "  Button: Cycle through UI elements");
    ESP_LOGI(TAG, "  Rotation: Change value of selected element");
#else
    ESP_LOGI(TAG, "Encoder integration initialized - Mode: Tap Tempo");
    ESP_LOGI(TAG, "  Rotation: Preset switching");
    ESP_LOGI(TAG, "  Button: Tap tempo");
#endif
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
