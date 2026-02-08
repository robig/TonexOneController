# Rotary Encoder Integration

This document describes the rotary encoder integration for the TONEX One Controller project.

## Overview

The rotary encoder has two configurable modes depending on the platform:

### Mode 1: Tap Tempo (Non-Display Platforms)
For platforms without a display (e.g., DEVKITC):
- **Rotate Clockwise**: Next preset
- **Rotate Counter-Clockwise**: Previous preset
- **Press Button**: Tap tempo

### Mode 2: UI Navigation (Display Platforms)
For platforms with a display (e.g., LILYGO T-Display S3, Waveshare 1.9 Touch):
- **Press Button**: Cycle through UI elements (Preset → Tempo → Compressor → Modulation → Delay → Reverb)
- **Rotate Encoder**: Change value of selected element
  - **Preset**: Navigate through presets (CW=next, CCW=previous)
  - **Tempo**: Adjust BPM (CW=increase, CCW=decrease)
  - **Compressor/Modulation/Delay/Reverb**: Toggle effect on/off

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

### GPIO Pin Assignment Examples

**DEVKITC Platform** (Tap Tempo Mode):
```c
#define ENCODER_CLK_GPIO    GPIO_NUM_12
#define ENCODER_DT_GPIO     GPIO_NUM_13
#define ENCODER_SW_GPIO     GPIO_NUM_15
#define ENCODER_MODE_TAP_TEMPO  // No display - use tap tempo mode
```

**LILYGO T-Display S3** (UI Navigation Mode):
```c
#define ENCODER_CLK_GPIO    GPIO_NUM_13
#define ENCODER_DT_GPIO     GPIO_NUM_14
#define ENCODER_SW_GPIO     GPIO_NUM_4
#define ENCODER_MODE_UI_NAVIGATION  // Has display - use UI navigation mode
```

**Waveshare 1.9 Touch** (UI Navigation Mode):
```c
#define ENCODER_CLK_GPIO    GPIO_NUM_15
#define ENCODER_DT_GPIO     GPIO_NUM_16
#define ENCODER_SW_GPIO     GPIO_NUM_18
#define ENCODER_MODE_UI_NAVIGATION  // Has display - use UI navigation mode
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

### Encoder Modes

The encoder behavior is configured per-platform in `main.h`:

**`ENCODER_MODE_TAP_TEMPO`** - For platforms without displays:
- Button triggers tap tempo function
- Rotation always changes presets
- Simple, single-purpose operation

**`ENCODER_MODE_UI_NAVIGATION`** - For platforms with displays:
- Button cycles through UI elements
- Rotation changes the value of the selected element
- Provides access to multiple parameters without touching the screen
- Currently supports: Preset, Tempo, Compressor, Modulation, Delay, Reverb

The mode is automatically selected based on the platform's `#define` in `main.h`.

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

**Startup (Tap Tempo Mode):**
```
I (xxxx) encoder_integration: Initializing encoder integration
I (xxxx) encoder_integration:   CLK GPIO: 12
I (xxxx) encoder_integration:   DT GPIO: 13
I (xxxx) encoder_integration:   SW GPIO: 15
I (xxxx) rotary_encoder: Initializing rotary encoder: CLK=12, DT=13, SW=15
I (xxxx) rotary_encoder: Encoder rotation pins configured
I (xxxx) rotary_encoder: Encoder button pin configured
I (xxxx) rotary_encoder: Rotary encoder initialized successfully
I (xxxx) encoder_integration: Encoder integration initialized - Mode: Tap Tempo
I (xxxx) encoder_integration:   Rotation: Preset switching
I (xxxx) encoder_integration:   Button: Tap tempo
```

**Startup (UI Navigation Mode):**
```
I (xxxx) encoder_integration: Initializing encoder integration
I (xxxx) encoder_integration:   CLK GPIO: 13
I (xxxx) encoder_integration:   DT GPIO: 14
I (xxxx) encoder_integration:   SW GPIO: 4
I (xxxx) rotary_encoder: Initializing rotary encoder: CLK=13, DT=14, SW=4
I (xxxx) rotary_encoder: Encoder rotation pins configured
I (xxxx) rotary_encoder: Encoder button pin configured
I (xxxx) rotary_encoder: Rotary encoder initialized successfully
I (xxxx) encoder_integration: Encoder integration initialized - Mode: UI Navigation
I (xxxx) encoder_integration:   Button: Cycle through UI elements
I (xxxx) encoder_integration:   Rotation: Change value of selected element
```

**During Use (Tap Tempo Mode):**
```
I (xxxx) encoder_integration: Encoder CW - Next preset
I (xxxx) app_control: control_request_preset_up
I (xxxx) encoder_integration: Encoder CCW - Previous preset
I (xxxx) app_control: control_request_preset_down
I (xxxx) encoder_integration: Encoder button pressed - Tap tempo
```

**During Use (UI Navigation Mode):**
```
I (xxxx) encoder_integration: Encoder button - Navigate to: Tempo
I (xxxx) encoder_integration: Encoder - Set tempo: 125 BPM
I (xxxx) encoder_integration: Encoder button - Navigate to: Compressor
I (xxxx) encoder_integration: Encoder - Toggle compressor: ON
I (xxxx) encoder_integration: Encoder button - Navigate to: Preset
I (xxxx) encoder_integration: Encoder CW - Next preset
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

1. **Add GPIO defines and mode in `main.h`:**
   ```c
   #elif CONFIG_TONEX_CONTROLLER_HARDWARE_PLATFORM_YOUR_PLATFORM
       // ... other platform defines ...
       
       // Rotary Encoder
       #define ENCODER_CLK_GPIO    GPIO_NUM_XX
       #define ENCODER_DT_GPIO     GPIO_NUM_YY
       #define ENCODER_SW_GPIO     GPIO_NUM_ZZ
       
       // Choose mode based on platform capabilities:
       #define ENCODER_MODE_TAP_TEMPO          // For non-display platforms
       // OR
       #define ENCODER_MODE_UI_NAVIGATION      // For display platforms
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

4. **Select appropriate mode:**
   - Use `ENCODER_MODE_TAP_TEMPO` for platforms without displays
   - Use `ENCODER_MODE_UI_NAVIGATION` for platforms with displays
   - Only define ONE mode per platform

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
