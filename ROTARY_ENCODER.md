# Rotary Encoder Integration

This document describes the rotary encoder integration for the TONEX One Controller project.

## Overview

The rotary encoder provides an intuitive way to navigate presets and trigger tap tempo:
- **Rotate Clockwise**: Next preset
- **Rotate Counter-Clockwise**: Previous preset
- **Press Button**: Tap tempo

## Hardware Requirements

### Encoder Type
- Standard rotary encoder with push button (common ground type)
- Example: KY-040 or similar quadrature encoders
- 5 pins total: 3 for rotation (CLK, DT, GND), 2 for button (SW, GND)

### Wiring

#### Rotation Pins (3-pin side)
```
L (Left)   → GPIO 12 (CLK)
M (Middle) → GND (Common Ground)
R (Right)  → GPIO 13 (DT)
```

#### Button Pins (2-pin side)
```
SW (Switch) → GPIO 15
GND         → GND (Common Ground)
```

**Important Notes:**
- No external power required - uses ESP32 internal pull-ups
- Middle pin (M) is common ground, NOT power
- Connecting middle pin to 3.3V will cause a short circuit
- If rotation direction is backwards, swap L and R wires

### GPIO Pin Assignment (DEVKITC Platform)

Defined in `source/main/main.h`:
```c
#define ENCODER_CLK_GPIO    GPIO_NUM_12
#define ENCODER_DT_GPIO     GPIO_NUM_13
#define ENCODER_SW_GPIO     GPIO_NUM_15
```

## Software Configuration

### Enable in Kconfig

The encoder feature is enabled in the platform-specific sdkconfig file:

**File**: `source/sdkconfig.devkitc_N16R8`
```
CONFIG_TONEX_CONTROLLER_ROTARY_ENCODER_ENABLE=y
```

Or via menuconfig:
```bash
idf.py menuconfig
# Navigate to: Tonex Controller Configuration
# Enable: "Enable Rotary Encoder"
```

### Build and Flash

```bash
idf.py build flash monitor
```

## Implementation Details

### Architecture

The encoder integration consists of three main components:

1. **`rotary_encoder.c/h`** - Low-level driver
   - GPIO interrupt handling for CLK, DT, and SW pins
   - Quadrature decoding for rotation direction
   - Debouncing (10ms for rotation, 50ms for button)
   - FreeRTOS task for event processing
   - Event queue for non-blocking operation

2. **`encoder_integration.c/h`** - High-level integration
   - Connects encoder events to control system
   - Maps rotation to `control_request_preset_up()` / `control_request_preset_down()`
   - Maps button press to `control_trigger_tap_tempo()`
   - Conditionally compiled based on Kconfig

3. **Platform Configuration** - `main.h`
   - Platform-specific GPIO pin definitions
   - Follows existing pattern for hardware configuration

### Key Features

- **Quadrature Decoding**: Full state machine for reliable direction detection
- **Debouncing**: 10ms for rotation, 50ms for button press
- **Non-blocking**: Events processed in dedicated FreeRTOS task
- **Stack Size**: 4096 bytes (increased from initial 2048 to prevent overflow)
- **ISR Safety**: Minimal work in interrupt handlers, processing in task context
- **Internal Pull-ups**: Enabled on all encoder GPIOs

### Initialization Sequence

1. `main.c` calls `encoder_integration_init()`
2. If `CONFIG_TONEX_CONTROLLER_ROTARY_ENCODER_ENABLE` is set:
   - Reads GPIO pins from platform defines in `main.h`
   - Calls `rotary_encoder_init()` with GPIO pins and callbacks
   - Configures GPIO interrupts with pull-ups
   - Creates encoder event queue
   - Spawns encoder processing task

### Log Output

**Startup:**
```
I (xxxx) encoder_integration: Initializing encoder integration
I (xxxx) encoder_integration:   CLK GPIO: 12
I (xxxx) encoder_integration:   DT GPIO: 13
I (xxxx) encoder_integration:   SW GPIO: 15
I (xxxx) rotary_encoder: Initializing rotary encoder: CLK=12, DT=13, SW=15
I (xxxx) rotary_encoder: Encoder rotation pins configured
I (xxxx) rotary_encoder: Encoder button pin configured
I (xxxx) rotary_encoder: Rotary encoder initialized successfully
I (xxxx) encoder_integration: Encoder integration initialized - Rotation: Preset switching, Button: Tap tempo
```

**During Use:**
```
I (xxxx) encoder_integration: Encoder CW - Next preset
I (xxxx) app_control: control_request_preset_up
I (xxxx) encoder_integration: Encoder CCW - Previous preset
I (xxxx) app_control: control_request_preset_down
I (xxxx) encoder_integration: Encoder button pressed
```

## Troubleshooting

### Encoder Not Detected
- Verify `CONFIG_TONEX_CONTROLLER_ROTARY_ENCODER_ENABLE=y` in your platform's sdkconfig
- Check that GPIO pins are not already in use by other peripherals
- Ensure wiring is correct (middle pin to GND, not power)

### Random Direction / Jittery Behavior
- Increase debounce time in `rotary_encoder.c`:
  ```c
  #define DEBOUNCE_TIME_US 10000  // Try 15000 or 20000
  ```
- Check for loose connections
- Verify encoder is not damaged

### Direction Backwards
- Physically swap CLK and DT wires (L and R pins)
- Or update pin definitions in `main.h`

### Stack Overflow
- Task stack size is set to 4096 bytes
- If overflow occurs, increase in `rotary_encoder.c`:
  ```c
  xTaskCreate(encoder_task, "encoder_task", 4096, NULL, 10, NULL);
  ```

### No Response
- Check that middle pin is connected to GND, not floating
- Verify internal pull-ups are enabled (already in code)
- Test encoder with multimeter to confirm it's working

## Adding Support for Other Platforms

To add encoder support for a new platform:

1. **Add GPIO defines in `main.h`:**
   ```c
   #elif CONFIG_TONEX_CONTROLLER_HARDWARE_PLATFORM_YOUR_PLATFORM
       // ... other platform defines ...
       
       // Rotary Encoder
       #define ENCODER_CLK_GPIO    GPIO_NUM_XX
       #define ENCODER_DT_GPIO     GPIO_NUM_YY
       #define ENCODER_SW_GPIO     GPIO_NUM_ZZ
   ```

2. **Enable in platform sdkconfig:**
   ```
   CONFIG_TONEX_CONTROLLER_ROTARY_ENCODER_ENABLE=y
   ```

3. **Choose unused GPIOs** - Verify pins are not used by:
   - I2C (SCL/SDA)
   - UART (RX/TX)
   - Footswitches
   - LEDs
   - Display
   - Other peripherals

## Technical Details

### Quadrature Encoding

The encoder generates two square wave signals (CLK and DT) that are 90° out of phase. The direction is determined by which signal leads:

- **Clockwise**: CLK leads DT
- **Counter-Clockwise**: DT leads CLK

Valid state transitions detected:
- CW: `0b0010`, `0b1011`, `0b1101`, `0b0100`
- CCW: `0b0001`, `0b0111`, `0b1110`, `0b1000`

### FreeRTOS Task

The encoder task runs at priority 10 with 4096 bytes of stack:
```c
xTaskCreate(encoder_task, "encoder_task", 4096, NULL, 10, NULL);
```

It waits on a queue for events from the ISR handlers and dispatches them to the registered callbacks.

## Files Modified/Created

### New Files
- `source/main/rotary_encoder.h` - Encoder driver API
- `source/main/rotary_encoder.c` - Encoder driver implementation
- `source/main/encoder_integration.h` - Integration API
- `source/main/encoder_integration.c` - Integration with control system

### Modified Files
- `source/main/main.h` - Added GPIO pin definitions per platform
- `source/main/main.c` - Added `encoder_integration_init()` call
- `source/main/Kconfig.projbuild` - Added encoder enable option
- `source/main/CMakeLists.txt` - Added encoder source files
- `source/sdkconfig.devkitc_N16R8` - Enabled encoder for DEVKITC platform

## License

Copyright (C) 2024 Greg Smith

Licensed under the Apache License, Version 2.0
