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
#include "display.h"
#include "esp_timer.h"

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

// Track current BPM value locally (initialized to reasonable default)
static float current_bpm = 120.0f;

// Track effect states locally (0 = off, 1 = on)
static uint8_t compressor_state = 0;
static uint8_t modulation_state = 0;
static uint8_t delay_state = 0;
static uint8_t reverb_state = 0;

// Track mix values for delay/reverb (0-100 range)
static float delay_mix = 50.0f;
static float reverb_mix = 50.0f;

// Track last encoder change time to prevent conflicts with parameter updates
static int64_t last_encoder_change_time = 0;
#define ENCODER_UPDATE_LOCKOUT_MS 500  // Ignore external updates for 500ms after encoder change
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
            if (direction == ENCODER_DIRECTION_CW) {
                current_bpm += 1.0f;
            } else {
                current_bpm -= 1.0f;
            }
            
            // Clamp BPM to reasonable range (40-300)
            if (current_bpm < 40.0f) current_bpm = 40.0f;
            if (current_bpm > 300.0f) current_bpm = 300.0f;
            
            ESP_LOGI(TAG, "Encoder - Set tempo: %.0f BPM", current_bpm);
            usb_modify_parameter(TONEX_GLOBAL_BPM, current_bpm);
            break;
            
        case UI_NAV_COMPRESSOR:
            // Directional control: CW=ON, CCW=OFF
            if (direction == ENCODER_DIRECTION_CW && !compressor_state) {
                compressor_state = 1;
                ESP_LOGI(TAG, "Encoder - Turn compressor ON");
                usb_modify_parameter(TONEX_PARAM_COMP_ENABLE, 1.0f);
            } else if (direction == ENCODER_DIRECTION_CCW && compressor_state) {
                compressor_state = 0;
                ESP_LOGI(TAG, "Encoder - Turn compressor OFF");
                usb_modify_parameter(TONEX_PARAM_COMP_ENABLE, 0.0f);
            }
            break;
            
        case UI_NAV_MODULATION:
            // Directional control: CW=ON, CCW=OFF
            if (direction == ENCODER_DIRECTION_CW && !modulation_state) {
                modulation_state = 1;
                ESP_LOGI(TAG, "Encoder - Turn modulation ON");
                usb_modify_parameter(TONEX_PARAM_MODULATION_ENABLE, 1.0f);
            } else if (direction == ENCODER_DIRECTION_CCW && modulation_state) {
                modulation_state = 0;
                ESP_LOGI(TAG, "Encoder - Turn modulation OFF");
                usb_modify_parameter(TONEX_PARAM_MODULATION_ENABLE, 0.0f);
            }
            break;
            
        case UI_NAV_DELAY:
            // Auto-enable delay if it's off
            if (!delay_state) {
                delay_state = 1;
                ESP_LOGI(TAG, "Encoder - Auto-enable delay");
                usb_modify_parameter(TONEX_PARAM_DELAY_ENABLE, 1.0f);
            }
            
            // Adjust delay mix value (0-100 range)
            if (direction == ENCODER_DIRECTION_CW) {
                delay_mix += 5.0f;  // Increase by 5
                if (delay_mix > 100.0f) delay_mix = 100.0f;
            } else {
                delay_mix -= 5.0f;  // Decrease by 5
                if (delay_mix < 0.0f) delay_mix = 0.0f;
            }
            
            // Mark time of encoder change to prevent external update conflicts
            last_encoder_change_time = esp_timer_get_time();
            
            ESP_LOGI(TAG, "Encoder - Set delay mix: %.0f%%", delay_mix);
            
            // Update both delay types (Digital and Tape) - the active one will take effect
            usb_modify_parameter(TONEX_PARAM_DELAY_DIGITAL_MIX, delay_mix);
            usb_modify_parameter(TONEX_PARAM_DELAY_TAPE_MIX, delay_mix);
            
            // Update progress bar (convert 0-100 to 0.0-1.0 for display)
            UI_UpdateMixBar(UI_ELEMENT_DELAY, delay_mix / 100.0f);
            break;
            
        case UI_NAV_REVERB:
            // Auto-enable reverb if it's off
            if (!reverb_state) {
                reverb_state = 1;
                ESP_LOGI(TAG, "Encoder - Auto-enable reverb");
                usb_modify_parameter(TONEX_PARAM_REVERB_ENABLE, 1.0f);
            }
            
            // Adjust reverb mix value (0-100 range)
            if (direction == ENCODER_DIRECTION_CW) {
                reverb_mix += 5.0f;  // Increase by 5
                if (reverb_mix > 100.0f) reverb_mix = 100.0f;
            } else {
                reverb_mix -= 5.0f;  // Decrease by 5
                if (reverb_mix < 0.0f) reverb_mix = 0.0f;
            }
            
            // Mark time of encoder change to prevent external update conflicts
            last_encoder_change_time = esp_timer_get_time();
            
            ESP_LOGI(TAG, "Encoder - Set reverb mix: %.0f%%", reverb_mix);
            
            // Update all reverb types - the active one will take effect
            usb_modify_parameter(TONEX_PARAM_REVERB_SPRING1_MIX, reverb_mix);
            usb_modify_parameter(TONEX_PARAM_REVERB_SPRING2_MIX, reverb_mix);
            usb_modify_parameter(TONEX_PARAM_REVERB_SPRING3_MIX, reverb_mix);
            usb_modify_parameter(TONEX_PARAM_REVERB_SPRING4_MIX, reverb_mix);
            usb_modify_parameter(TONEX_PARAM_REVERB_ROOM_MIX, reverb_mix);
            usb_modify_parameter(TONEX_PARAM_REVERB_PLATE_MIX, reverb_mix);
            
            // Update progress bar (convert 0-100 to 0.0-1.0 for display)
            UI_UpdateMixBar(UI_ELEMENT_REVERB, reverb_mix / 100.0f);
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
        
        // Highlight selected element on display
        control_request_ui_highlight(current_nav_element);
        
        // Update mix bar for delay/reverb (convert 0-100 to 0.0-1.0 for display)
        if (current_nav_element == UI_NAV_DELAY) {
            UI_UpdateMixBar(UI_ELEMENT_DELAY, delay_mix / 100.0f);
        } else if (current_nav_element == UI_NAV_REVERB) {
            UI_UpdateMixBar(UI_ELEMENT_REVERB, reverb_mix / 100.0f);
        } else {
            // Hide mix bar for other elements
            UI_UpdateMixBar(UI_ELEMENT_PRESET, 0.0f);
        }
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
