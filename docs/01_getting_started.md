# 01. Getting Started & Onboarding Guide

This guide walks you through setting up the compiler toolchain, understanding the compilation pipeline, implementing a basic game using the 32Blit C-API, compiling custom assets, and streaming debug logs over a USB serial connection.

---

## 1. Toolchain Configuration & Prerequisites

To develop games for the 32Blit (which runs on an ARM Cortex-M7 microcontroller), you must install cross-compilation binaries and set up the asset packaging Python script environment.

### 1.1 Compiler & Build Tools Installation
1. **GCC ARM Embedded Toolchain**: Install `arm-none-eabi-gcc` (v10.3 or higher). This compiles your C/Assembly code into ARM machine code. Ensure its `bin` directory is added to your environment `PATH`.
2. **CMake (v3.22+)**: Coordinates cross-platform compilation commands.
3. **Ninja / Make**: Generators that execute compile commands. Ninja is recommended for its fast build times.
4. **Python 3**: Runs the asset packaging and metadata binary bundling scripts.

### 1.2 Python Environment Setup
The asset packing tool needs additional Python dependencies to compress images and parse configuration files. Set up a virtual environment inside your workspace:

```powershell
# Navigate to the tools directory
cd My32Blit_C_Tools

# Initialize a virtual environment (.venv)
python -m venv .venv

# Activate the virtual environment
# Windows PowerShell:
.venv\Scripts\Activate.ps1
# Linux/macOS:
source .venv/bin/activate

# Install required parsing and image-processing modules
pip install Pillow PyYAML
```

---

## 2. Anatomy of a 32Blit Game

A 32Blit game consists of three essential components: the game loop code, the metadata config, and the CMake build instruction. Let's create a minimal project named `hello_blit`.

### 2.1 Game Lifecycle Loop (`game.c`)
Every game must define three primary callback functions that the firmware's engine schedules during execution.

```c
#include "engine/engine.h"
#include "logger/logger.h"

// 1. Initialisation Callback
void init(uint32_t time) {
    (void)time;
    // Set screen mode to LORES (160x120 resolution) to save frame-buffer RAM and cycles
    blit_set_screen_mode(BLIT_SCREEN_MODE_LORES);
    LOG_INFO("HELLO", "Game loop initialized successfully!");
}

// 2. Logic Update Tick Callback (Targeted at ~100Hz fixed-step)
int update(uint32_t time) {
    (void)time;
    
    // Read button states. If Menu button is clicked, return 1 to exit to the launcher
    if (blit_buttons_pressed() & BLIT_BUTTON_MENU) {
        return 1;
    }
    
    // Return 0 to continue running the game loop
    return 0; 
}

// 3. Render Drawing Callback (Runs as fast as the LCD refresh rates permit)
void render(uint32_t time) {
    (void)time;

    // A. Clear the framebuffer using a custom background Pen
    // Colors are defined as RGBA (Red, Green, Blue, Alpha) values from 0-255
    blit_fb.pen = blit_pen_init(20, 24, 35, 255);
    blit_surface_clear(&blit_fb);

    // B. Draw text elements onto the framebuffer
    blit_fb.pen = blit_pen_init(255, 255, 255, 255); // White color
    
    // Render text using the built-in outline font at the screen center (80, 55)
    blit_surface_text(
        &blit_fb, 
        "HELLO WORLD", 
        &blit_outline_font, 
        blit_point_init(80, 55), 
        true, 
        BLIT_ALIGN_CENTER_H
    );
}
```

### 2.2 Compilation Mechanics and Lifecycle Flow

The interaction between the user game callbacks and the system-level loop is structured as follows:

```mermaid
sequenceDiagram
    participant HW as ARM Microcontroller
    participant SDK as SDK Engine & BSP
    participant Game as User game.c

    HW->>SDK: Boot & Hardware Init (Clocks, Drivers)
    SDK->>Game: init(time)
    Note over Game: Configures screen mode &<br/>loads game assets
    
    loop Fixed-step Game Logic (~100Hz)
        SDK->>Game: update(time)
        Note over Game: Polls input buttons,<br/>updates physics/game state
        Game-->>SDK: Return 0 (Continue) or 1 (Exit to menu)
    end

    loop Screen Refresh Callback
        SDK->>Game: render(time)
        Note over Game: Clears frame buffer,<br/>draws graphics and text
        SDK->>HW: Flips Framebuffer & Updates LCD via DMA
    end
```

- **`init(time)`**: Invoked exactly once when the binary launches. This is where you configure video display modes, pre-load game assets from files/C-arrays, and set initial positions of entities.
- **`update(time)`**: Polled by the engine system timer at 10ms intervals. This separation ensures that game logic, physics updates, and velocity calculations remain constant regardless of the display frame rendering speed.
- **`render(time)`**: Called by the display update pipeline. This clears the graphics framebuffer (`blit_fb`) and re-draws the visual state of the game world.

---

## 3. Metadata Configuration (`metadata.yml`)

The metadata configuration describes your game's identity to the launcher interface:

```yaml
title: Hello Blit
description: A clean standalone 32Blit game written in C.
author: Developer
version: 1.0.0
```

This configuration compiles directly into a specialized binary section in your executable, allowing the launcher bootloader to extract it and display information (like title, description, and authorship) on the console dashboard before loading the application.

---

## 4. Build Configuration (`CMakeLists.txt`)

CMake parses this instruction file to generate compiler rules:

```cmake
cmake_minimum_required(VERSION 3.22)
project(hello_blit C ASM)

# 1. Include the My32Blit_C SDK helper script
include("${CMAKE_CURRENT_SOURCE_DIR}/../My32Blit_C/My32Blit_C.cmake")

# 2. Build the relocatable binary package
blit_executable(${PROJECT_NAME} 
    "game.c" 
    "${CMAKE_CURRENT_SOURCE_DIR}/metadata.yml"
)
```

- **`include(...)`**: Loads the SDK build variables, toolchain targets, and asset building utilities.
- **`blit_executable(...)`**: Bundles the code files, appends the relocatable symbol offsets, compiles the configuration parameters, and produces the finalized `.blit` binary file.

---

## 5. Compiling Assets

The SDK includes a Python asset pipeline (`blit_assets.py`) that converts standard asset types (such as raw images, audio files, and tiled maps) into binaries that can be embedded directly in code or saved to an SD card.

### 5.1 Asset Manifest Configuration (`assets.yml`)
Create a manifest file that lists the files you want to compile:

```yaml
# Assets manifest
spritesheet:
  # Load PNG and compile it to a C-accessible binary surface array
  asset_icon: assets/icon.png
```

### 5.2 Compiling via CMake
To build this manifest automatically during compilation, update your `CMakeLists.txt` file:

```cmake
# Add to the end of your CMakeLists.txt
blit_assets_yaml(${PROJECT_NAME} "${CMAKE_CURRENT_SOURCE_DIR}/assets.yml")
```

When building, the pipeline generates `assets.h` containing reference declarations:

```c
extern const uint8_t asset_icon[];
```

You can then load this sprite data into a renderable surface inside your code:

```c
#include "assets.h"

blit_surface_t icon_surf;

void init(uint32_t time) {
    // Convert raw binary C-array data into a draw-ready surface structure
    blit_surface_load(&icon_surf, asset_icon);
}

void render(uint32_t time) {
    // Draw the icon surface to coordinate (10, 10) on the screen
    blit_surface_blit(&blit_fb, &icon_surf, blit_rect_init(0, 0, 16, 16), blit_point_init(10, 10), 0);
}
```

---

## 6. Compilation Commands

To build the executable and output the `.blit` package, configure CMake using the ARM toolchain:

```powershell
# Create build directory
mkdir build
cd build

# Generate build rules using ARM GCC and Ninja
cmake .. -G Ninja -DCMAKE_TOOLCHAIN_FILE="../My32Blit_C/cmake/toolchains/gcc-arm-none-eabi.cmake"

# Compile and build the project
ninja
```

This compiles your binaries, processes relocations, and outputs `hello_blit.blit`. Copy this file to the `/games` directory on your console's SD card.

---

## 7. Real-Time Logging

The virtual serial console enables real-time logging over USB.

### 7.1 Writing Log Statements
You can print messages to the log from anywhere in your game code:

```c
#include "logger/logger.h"

void init(uint32_t time) {
    // Arguments: Log Tag, Format String, formatted parameters
    LOG_INFO("SYS", "Initialisation started at: %lu ms", time);
}
```

### 7.2 Viewing the Log
1. Connect your 32Blit console to your computer using a USB cable.
2. Open a serial communication terminal (such as PuTTY, Tera Term, or screen).
3. Connect to the virtual COM port (listed as a USB CDC Device) at a baud rate of `115200`.
4. Your print statements will stream live to the terminal:
   `[INFO] [SYS] Initialisation started at: 1024 ms`
