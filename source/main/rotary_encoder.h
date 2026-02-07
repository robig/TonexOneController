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

#pragma once

#include <stdint.h>

typedef enum {
    ENCODER_DIRECTION_CW = 1,
    ENCODER_DIRECTION_CCW = -1,
    ENCODER_DIRECTION_NONE = 0
} encoder_direction_t;

typedef enum {
    ENCODER_BUTTON_RELEASED = 0,
    ENCODER_BUTTON_PRESSED = 1
} encoder_button_state_t;

typedef void (*encoder_rotation_callback_t)(encoder_direction_t direction);
typedef void (*encoder_button_callback_t)(encoder_button_state_t state);

void rotary_encoder_init(int clk_gpio, int dt_gpio, int sw_gpio, 
                         encoder_rotation_callback_t rotation_cb,
                         encoder_button_callback_t button_cb);
void rotary_encoder_deinit(void);
