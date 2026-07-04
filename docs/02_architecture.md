# 02. Hardware & Startup Architecture

This manual describes the high-level hardware architectures, startup sequences, peripheral driver pipelines, and the system execution flows of the `My32Blit_C` firmware.

---

## 1. System Boot & Initialization Flow

When the STM32H750VBT6 microcontroller is powered on or reset, control flows through assembly startup routines, hardware clock configurations, peripheral driver setups, and the app manager before executing the user application.

### 1.1 Complete Boot Sequence
The system initialization flow is visualized below:

```mermaid
graph TD
    %% Styling
    classDef boot fill:#2a4d69,stroke:#4b86b4,stroke-width:2px,color:#fff;
    classDef init fill:#e7eff6,stroke:#93b5c6,stroke-width:2px,color:#000;
    classDef loop fill:#adcbe3,stroke:#639cd9,stroke-width:2px,color:#000;

    %% Nodes
    Reset[1. Hardware Reset Vector]:::boot
    Startup[2. startup_stm32h750xx.s Assembly]:::boot
    SystemInit[3. SystemInit Setup]:::boot
    MainEntry[4. main.c Entry]:::init
    BSP_Init[5. bsp_init Setup]:::init
    Clocks[6. System Clock Tree Config]:::init
    Drivers[7. Peripheral Drivers Init]:::init
    AppMgr[8. App Manager Setup]:::init
    Loop[9. Main Launcher/Game Execution Loop]:::loop

    %% Connections
    Reset --> Startup
    Startup -->|Set SP, copy data, clear BSS| SystemInit
    SystemInit -->|Enable Cache, enable DTCM/ITCM RAM| MainEntry
    MainEntry --> BSP_Init
    BSP_Init --> Clocks
    Clocks -->|Set CPU to 480MHz, Bus to 240MHz| Drivers
    Drivers -->|Init display, audio, SD card, USB| AppMgr
    AppMgr -->|Run game loop callbacks| Loop
```

### 1.2 Startup Phases Explained
1. **Assembly Startup (`startup_stm32h750xx.s`)**: The hardware begins execution at the reset vector. This assembly routine initializes the main stack pointer, copies the compiled initialized data (`.data`) section from Flash memory to AXI SRAM, and zeroes out the uninitialized variable (`.bss`) memory space.
2. **System Setup (`SystemInit()`)**: Activates CPU instruction and data caches (I-Cache and D-Cache) to improve execution speeds. It also configures access to the tightly coupled memories: DTCM RAM (`0x20000000`) for high-speed data access, and ITCM RAM (`0x00000000`) for high-speed instruction access.
3. **BSP Entry (`bsp_init()`)**: The firmware entry point `main()` calls `bsp_init()` to set up the system clock tree and configure GPIO pins for buttons, display control, and status LEDs. It also initializes communication with the accelerometer and power management chips over I2C, and enables the hardware True Random Number Generator (RNG).
4. **App Manager**: Once the driver layer is online, the App Manager configures system hooks, allocates memory regions for application execution, and determines whether to boot directly into the system launcher interface or launch an application from the SD card.

---

## 2. Hardware Driver Subsystems (BSP)

### 2.1 Video & Display Scaling Pipeline
The LCD display pipeline uses the STM32 LTDC (LCD-TFT Display Controller) and the DMA2D graphic accelerator for hardware-assisted blitting and scaling:

```mermaid
graph LR
    %% Nodes
    BackBuf[1. Game Back Buffer]
    DMA2D[2. DMA2D Accelerator]
    FrontBuf[3. LTDC Front Buffer]
    LCD[4. 320x240 LCD Screen]

    %% Connections
    BackBuf -->|Pixel Blitting| DMA2D
    DMA2D -->|Upscale or Format Convert| FrontBuf
    FrontBuf -->|VBlank Refresh| LCD
```

* **LTDC Configuration**: Configured for a native display resolution of 320x240 pixels. The front buffer is placed in dedicated SRAM mapped directly to the LTDC controller's memory scan port.
* **DMA2D Hardware Acceleration**:
  * **Hires Mode (320x240 RGB565)**: The game draws directly to the back buffer. Upon vertical synchronization (VBlank), the DMA2D accelerator copies the pixels from the back buffer to the LTDC front buffer using cache-aligned memory chunks.
  * **Hires Palette Mode (320x240 L8)**: The game draws 8-bit index values instead of full color colors. During the transfer, the DMA2D hardware performs Pixel Format Conversion (PFC) using the Color Look-Up Table (CLUT) to map the index values to 16-bit colors in the front buffer.
  * **Lores Mode (160x120 RGB565)**: To scale Lores up to 320x240, a custom **4-step DMA2D upscale pipeline** runs asynchronously via interrupts to avoid stalling the CPU. Each step processes a quadrant of the screen, expanding a single pixel into a 2x2 grid.

### 2.2 SAI DMA Audio Mixer Pipeline
Audio is processed via the Serial Audio Interface (SAI) peripheral, which drives the external audio DAC:

```mermaid
graph TD
    %% Nodes
    Mixer[1. 8-Channel Software Mixer]
    DoubleBuffer[2. 512-Sample Double Buffer]
    SAI_DMA[3. SAI DMA Controller]
    DAC[4. Audio DAC & Speaker]

    %% Connections
    Mixer -->|Half-Transfer Interrupt: Write 256 samples| DoubleBuffer
    Mixer -->|Complete-Transfer Interrupt: Write 256 samples| DoubleBuffer
    DoubleBuffer -->|Continuous streaming| SAI_DMA
    SAI_DMA -->|I2S digital format| DAC
```

* **Audio Configuration**: Configured for a 16-bit, stereo, 44.1kHz sample rate output.
* **Double-Buffering Sync**: The hardware uses a 512-sample DMA buffer. Playback is divided into two halves to prevent audio crackling:
  * **Half-Transfer Interrupt**: Triggered when the first 256 samples have finished playing. The software mixer immediately generates and writes the next 256 samples into this first half while the second half plays.
  * **Transfer-Complete Interrupt**: Triggered when the second 256 samples have finished playing. The mixer generates and writes the next 256 samples into the second half while the first half plays.

### 2.3 SDMMC & FATFS Storage
* **Interface**: The SD card reader uses an SDMMC1 controller in 4-bit bus mode operating at 25MHz.
* **FatFS middleware**: Handles file access operations.
* **Bridge**: Bridged to the SDK via standard read/write APIs, supporting game listings, asset extraction, and log files.

### 2.4 USB Dual-Mode Stack
The USB OTG High-Speed peripheral operates in one of two modes:
1. **USB CDC (Virtual COM Port)**: Serves as a high-speed serial logger. Standard `printf` or `LOG_INFO` output is piped to this port when a USB host is attached.
2. **USB MSC (Mass Storage Class)**: Mounts the internal SD Card directly to the user's PC. Files, assets, and games can be copied over directly without removing the SD card.

---

## 3. Input Processing & Joystick Emulation

The input driver system handles button debouncing and joystick reading:

```mermaid
graph TD
    %% Nodes
    RawADC[1. Raw Analog Coordinates]
    EMA[2. Noise Filter: Exponential Moving Average]
    Hysteresis[3. Threshold Hysteresis Classifier]
    DpadOut[4. Emulated DPAD Buttons]

    %% Connections
    RawADC --> EMA
    EMA --> Hysteresis
    Hysteresis --> DpadOut
```

* **Analog Noise Filtering**: The raw analog signals from the joystick undergo **Exponential Moving Average (EMA)** filtering (`filter_alpha = 0.15f`) to smooth out signal noise.
* **Hysteresis-Based Emulation**: The system can translate analog joystick movements into DPAD inputs (UP, DOWN, LEFT, RIGHT). To prevent button-pressing jitter at the activation boundaries, it uses two distinct thresholds:
  * **Activation Threshold**: Joystick coordinate must exceed `0.45f` to register a button press.
  * **Release Threshold**: Joystick coordinate must fall below `0.35f` to register a button release.
* **Decoupled Input Mode**: You can disable this mapping in the system menu (`Joy/DPAD Link: OFF`). When disabled, games can read the raw analog coordinates and the physical DPAD buttons independently.
