# My32Blit_C Systems Architecture Reference

This document provides a detailed technical reference for the underlying hardware systems, driver architectures, initialization steps, and the engine APIs of the `My32Blit_C` SDK and firmware.

---

## 1. System Boot & Initialization Sequence

When the STM32H750VBT6 microcontroller boots, it executes the initialization steps below to bring up the hardware and hand control over to the game engine.

```mermaid
graph TD
    A[Reset Handler] --> B[SystemInit & DTCM/ITCM Enable]
    B --> C[main.c Entry]
    C --> D[bsp_init: Clocks, GPIO, I2C]
    D --> E[Peripherals: LCD, SAI Audio, SDMMC, USB]
    E --> F[App Manager Initialization]
    F --> G[Launcher / Dashboard Run Loop]
```

### Step 1: Low-level Startup & Assembly
1. **Reset Handler**: Located in [startup_stm32h750xx.s](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/startup_stm32h750xx.s), setting up the stack pointer, copying initialized data (`.data`) from Flash to RAM, and zeroing the `.bss` section.
2. **SystemInit()**: Configures the external memory controller, enables the CPU Cache (I-Cache and D-Cache), and configures access to DTCM RAM (`0x20000000`) and ITCM RAM (`0x00000000`).

### Step 2: System Clock Configuration
In [bsp.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/src/platform/bsp/bsp.c), the system clocks are configured to their absolute maximum stable limits:
* **HSE (High-Speed External Oscillator)**: 12 MHz external crystal.
* **SYSCLK (CPU Core Clock)**: 480 MHz via Phase-Locked Loop (PLL1).
* **HCLK (AXI Bus)**: 240 MHz.
* **APB1/APB2/APB3/APB4 Clocks**: 120 MHz.

### Step 3: BSP Core Initialization
The firmware entry point [main.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/src/platform/main.c) calls `bsp_init()`, which executes:
1. **HAL Initialization**: Invokes `HAL_Init()` to set up tick priorities and timers.
2. **GPIO Configuration**: Enables clocks for GPIO ports A through K, setting pins for buttons, display control, and status LEDs.
3. **I2C Manager**: Initializes `I2C4` at 400kHz to communicate with the LIS3DH accelerometer and BQ24295 power management chips.
4. **Hardware RNG**: Enables the true random number generator peripheral.

### Step 4: Peripherals & Driver Initialization
Once core systems are online, the second stage of `bsp_init()` runs:
1. **SPI4 & LTDC**: Displays parameters are initialized, LTDC layers are mapped, and the back-buffer is cleared.
2. **SAI Audio**: The Serial Audio Interface is configured for 16-bit, 44.1kHz stereo audio, and DMA transfers are armed.
3. **SDMMC FATFS**: Registers the SD Card hardware block and mounts the FAT32 filesystem.
4. **USB Stack**: Detects USB connection status and starts the USB CDC (serial logging) or MSC (mass storage) driver.

---

## 2. Hardware Driver Subsystems (BSP)

### 2.1 LCD Display Pipeline
The LCD display pipeline uses the STM32 LTDC (LCD-TFT Display Controller) and the DMA2D graphic accelerator for hardware-assisted blitting and scaling:

* **LTDC Configuration**: Standard 320x240 active resolution. Screen-space front buffer (`__ltdc_start`) is located in LTDC-dedicated RAM.
* **DMA2D Acceleration**:
  * **Hires Mode (320x240 RGB565)**: The game renders to the back buffer. On VBlank, DMA2D executes a direct Memory-to-Memory transfer from the back buffer to the LTDC front buffer with cache cleaning.
  * **Hires Palette Mode (320x240 L8)**: The game renders 8-bit index values. DMA2D performs pixel format conversion (PFC) using the LTDC CLUT hardware to map indices to 16-bit colors.
  * **Lores Mode (160x120 RGB565)**: To scale Lores up to 320x240, a custom **4-step DMA2D upscale pipeline** runs asynchronously via interrupts to avoid stalling the CPU. Each step processes a quadrant of the screen, expanding a single pixel into a 2x2 grid.

### 2.2 SAI DMA Audio Subsystem
The SAI (Serial Audio Interface) peripheral operates in master transmitter mode, driving the external audio DAC:
* **Audio Format**: 16-bit, stereo, 44,100 Hz sampling rate.
* **DMA Buffering**: Uses a DMA double-buffer (`sai_dma_buffer` of size 512 samples). 
* **Interrupt Handlers**:
  * `Half Transfer Callback`: Invoked when the first half of the DMA buffer has been sent. The audio mixer writes the next 128 stereo samples into the first half.
  * `Transfer Complete Callback`: Invoked when the second half has been sent. The mixer writes the next 128 samples into the second half.
* This ensures zero audio crackling and high performance by offloading playback entirely to DMA.

### 2.3 SDMMC & FATFS Storage
* **Interface**: SDMMC1 interface configured in 4-bit bus mode operating at 25MHz.
* **FATFS Wrapper**: Standard FatFS middleware handles directories, reads, and writes.
* **Bridge**: Bridged to the SDK via standard read/write APIs, supporting game listings, asset extraction, and log files.

### 2.4 USB Dual-Mode Stack
The USB OTG HS peripheral dynamically switches modes based on device state or menu settings:
1. **USB CDC (Virtual COM Port)**: Used as a high-speed serial logger. Standard `printf` or `LOG_INFO` output is piped to this port when a USB host is attached.
2. **USB MSC (Mass Storage Class)**: Mounts the internal SD Card directly to the user's PC. Files, assets, and games can be copied over directly without removing the SD card.

---

## 3. Public SDK Engine & API Layer

The SDK interfaces with games via the public API table exposed at fixed memory address `0x0000F800`.

### 3.1 Graphics Module ([surface.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/src/sdk/engine/graphics/surface.c))
Provides software rendering APIs optimized for raw pixel operations:
* **Drawing Primitives**: Optimized algorithms for lines, circles, filled rectangles, and triangles.
* **Alpha Blending**: Supports three blending modes (`BLIT_BLEND_NONE`, `BLIT_BLEND_ALPHA`, `BLIT_BLEND_MASK`).
* **Text & Fonts**: Standard system fonts (`blit_minimal_font`, `blit_outline_font`, `blit_fat_font`) render text using transparency masks.
* **Stretch Blit**: Scaled drawing of spritesheets with horizontal/vertical mirroring.

### 3.2 Synthesizer Mixer ([audio.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/src/sdk/engine/audio/audio.c))
An 8-channel hardware-simulated audio mixer:
* **Waveforms**: SQUARE, SINE, SAW, TRIANGLE, and pseudo-random white NOISE.
* **ADSR Envelopes**: Attack, Decay, Sustain, and Release parameters govern volume contours.
* **Filters**: Supports a low-pass filter with runtime-adjustable cutoff frequency.

### 3.3 Input & Emulation ([input.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/src/platform/bsp/brd/input.c))
Coordinates hardware buttons and the analog joystick:
* **Joystick Calibration**: Persistent bounds loaded from `/save.dat` (or SD card settings).
* **Exponential Moving Average (EMA)**: Dampens ADC signal noise (`filter_alpha = 0.15f`).
* **Hysteresis-Based Emulation**: Simulates DPAD UP/DOWN/LEFT/RIGHT buttons from the analog joystick coordinates. Uses an activation threshold of `0.45f` and a release threshold of `0.35f` to prevent edge jitter.
* **Decoupled Mode**: A setting in the system overlay menu (`Joy/DPAD Link: OFF`) disables this emulation so that games can read raw analog values independently from DPAD inputs.

### 3.4 Services Module
* **Tweening Engines**: Sine, Cosine, Linear, and Exponential interpolations run on delta-time steps.
* **Timers**: One-shot or recurring callbacks executed by the app manager logic loop.
* **Saves API**: Safe read/write interface for persistent state (`blit_save_data` / `blit_load_data`). Handles slots by writing structures to slot-specific paths on the SD card filesystem.
