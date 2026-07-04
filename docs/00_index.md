# 00. Master Index & System Context Graph

Welcome to the **My32Blit_C** Developer Documentation Manual. This documentation serves as a comprehensive study guide, learning resource, and onboarding manual for both game developers and SDK engineers.

---

## System Context Graph

The diagram below illustrates the structural boundaries, data flows, and control paths across the software layers and physical hardware of the My32Blit system:

```mermaid
graph TD
    %% Styling
    classDef game fill:#2a4d69,stroke:#4b86b4,stroke-width:2px,color:#fff;
    classDef engine fill:#adcbe3,stroke:#639cd9,stroke-width:2px,color:#000;
    classDef hal fill:#e7eff6,stroke:#93b5c6,stroke-width:2px,color:#000;
    classDef hw fill:#f0eedb,stroke:#a69f7c,stroke-width:2px,color:#000;

    %% Nodes
    subgraph User Game Layer
        Game["User Game Application<br/>(Callbacks: init, update, render)"]:::game
    end

    subgraph SDK Engine Layer
        Canvas["Graphics Engine & Canvas<br/>(Render, Sprites, Fonts)"]:::engine
        Synth["Audio Synthesizer<br/>(Channels, Waveforms, OPL2)"]:::engine
        FS["Filesystem API<br/>(FAT32 Directory & File wrapper)"]:::engine
        InputPoller["Input Debouncer<br/>(Buttons, Joystick, Calibration)"]:::engine
        Services["Utility Services<br/>(High-res Timers, Tweens, Math)"]:::engine
    end

    subgraph Platform BSP & HAL Layer
        HAL_Core["STM32H7 HAL & System Clock Configuration"]:::hal
        LTDC["Display Driver<br/>(LTDC Controller & DMA2D)"]:::hal
        I2S["Audio Driver<br/>(I2S DMA Audio out)"]:::hal
        SDMMC["Storage Driver<br/>(SDMMC controller & FatFS)"]:::hal
        USB["USB CDC Device Driver<br/>(Virtual Serial COM Port)"]:::hal
    end

    subgraph Hardware Layer
        MCU["STM32H750VBT6 MCU<br/>(480MHz ARM Cortex-M7)"]:::hw
        LCD["LCD Screen Panel<br/>(320x240 RGB display)"]:::hw
        DAC["Audio DAC & Speaker"]:::hw
        SDCard["Micro SD Card"]:::hw
        Controls["D-pad, Buttons, Joystick"]:::hw
        USBPort["USB Interface"]:::hw
    end

    %% Flow Relationships
    Game -->|Draw calls| Canvas
    Game -->|Play tone/SFX| Synth
    Game -->|Read/Write state| FS
    Game -->|Poll state| InputPoller
    Game -->|Create| Services

    Canvas -->|Render pixels| LTDC
    Synth -->|Synthesized buffer| I2S
    FS -->|Block requests| SDMMC
    InputPoller -->|Debounce ADC/GPIO| HAL_Core

    LTDC -->|RGB frames| LCD
    I2S -->|PCM Audio| DAC
    SDMMC -->|SPI/SDIO| SDCard
    HAL_Core -->|GPIO/ADC reads| Controls
    USB -->|Serial communication| USBPort
    
    MCU -.->|Executes| HAL_Core
```

---

## Manual Directory Index

The developer manuals are split into three thematic sections designed for sequential reading:

### Part I: Learning & Onboarding Guides
1. **[01. Getting Started & Compilation](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/docs/01_getting_started.md)**: Steps to configure your development toolchain, understand the CMake build configuration, and implement your first application.
2. **[04. Relocatable .blit Binaries](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/docs/04_blit_format_and_loader.md)**: Explanation of the custom relocatable executable format, compile-time metadata generation, and how the bootloader loads and runs binaries dynamically.

### Part II: Architecture & Systems Deep Dives
3. **[02. Hardware & Startup Architecture](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/docs/02_architecture.md)**: Analysis of the system startup cycle, clock tree configuration, driver integration, and bootloader launcher interfaces.
4. **[03. Memory Subsystems & Layout](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/docs/03_memory_map.md)**: Deep dive into the Cortex-M7 memory block layout, cache coherency policies, MPU partition tables, and alignment rules.

### Part III: Complete API Reference Manual
5. **[05. SDK API Reference Manual](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/docs/05_api_reference.md)**: Exhaustive reference documenting the structural declarations and function interfaces for Graphics, Audio, Filesystem, Input, Timers, Tweens, and Vector math helper subsystems.
