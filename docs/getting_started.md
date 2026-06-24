# Getting Started & Developer Guide

This guide walks you through setting up the compiler toolchain, writing a simple "Hello World" game, compiling assets, and debugging via the USB CDC serial terminal.

---

## 1. Toolchain Setup

To compile code for the ARM Cortex-M7 microcontroller, you need to install the cross-compiler and build utilities:

### 1.1 Prerequisites
1. **GCC ARM Embedded Toolchain**: Install `arm-none-eabi-gcc` (v10.3 or higher recommended). Add the `bin` directory to your system's environment `PATH`.
2. **CMake & Ninja**: Install CMake (v3.22+) and Ninja. Ensure both are added to your `PATH`.
3. **Python 3**: Ensure Python 3 is installed.

### 1.2 Python Environment
The asset pipeline and relocations generator require Python packages (Pillow, PyYAML). Set up a virtual environment in your workspace:
```bash
# Navigate to the tools directory
cd My32Blit_C_Tools

# Create a virtual environment
python -m venv .venv

# Activate it (Windows PowerShell)
.venv\Scripts\Activate.ps1

# Activate it (Linux/macOS)
source .venv/bin/activate

# Install dependencies
pip install Pillow PyYAML
```

---

## 2. Writing a "Hello World" Game

Let's create a minimal standalone game called `hello_blit`.

### 2.1 The Project Files
Create a new directory alongside `My32Blit_C` called `hello_blit` containing three files:

#### 1. `game.c`
This contains the required entry points for the 32blit lifecycle loop.
```c
#include "engine/engine.h"

// Called once when the game starts
void init(uint32_t time) {
    (void)time;
    // Set screen mode to LORES (160x120 resolution)
    blit_set_screen_mode(BLIT_SCREEN_MODE_LORES);
}

// Fixed-step logic update (called at ~100Hz)
int update(uint32_t time) {
    (void)time;
    // Return 0 to keep looping, non-zero exits game
    return 0; 
}

// Drawing logic (called as fast as display flips)
void render(uint32_t time) {
    (void)time;

    // Clear screen to dark slate blue
    blit_fb.pen = blit_pen_init(20, 24, 35, 255);
    blit_surface_clear(&blit_fb);

    // Render "Hello World" text in white using outline font
    blit_fb.pen = blit_pen_init(255, 255, 255, 255);
    blit_surface_text(&blit_fb, "HELLO WORLD", &blit_outline_font, blit_point_init(80, 55), true, BLIT_ALIGN_CENTER_H);
}
```

#### 2. `metadata.yml`
This dictates how the firmware launcher lists the game on the dashboard.
```yaml
title: Hello Blit
description: My first C-API 32Blit game.
author: Developer
version: 1.0.0
```

#### 3. `CMakeLists.txt`
This configures the build system, including the master SDK helper script.
```cmake
cmake_minimum_required(VERSION 3.22)
project(hello_blit C ASM)

# 1. Include the My32Blit_C SDK cmake helper
include("${CMAKE_CURRENT_SOURCE_DIR}/../My32Blit_C/My32Blit_C.cmake")

# 2. Define the game executable
blit_executable(${PROJECT_NAME} 
    "game.c" 
    "${CMAKE_CURRENT_SOURCE_DIR}/metadata.yml"
)
```

---

## 3. Compiling Assets

The SDK provides a custom python pipeline (`blit_assets.py`) to pack raw images (PNG), fonts, and audio into C-arrays.

### 3.1 Configuring `assets.yml`
Create an `assets.yml` file in your game directory:
```yaml
# Assets manifest
spritesheet:
  # Load PNG asset and convert it into a C-accessible binary surface array
  asset_icon: assets/icon.png
```

### 3.2 Compiling Assets via CMake
Update your `CMakeLists.txt` to compile this YAML manifest:
```cmake
# Add at the end of CMakeLists.txt
blit_assets_yaml(${PROJECT_NAME} "${CMAKE_CURRENT_SOURCE_DIR}/assets.yml")
```
When building, the build system automatically compiles `assets.yml` and outputs `assets.h` containing:
```c
extern const uint8_t asset_icon[];
```
You can load this into a rendering surface inside your code:
```c
#include "assets.h"

blit_surface_t icon_surf;

void init(uint32_t time) {
    blit_surface_load(&icon_surf, asset_icon);
}
```

---

## 4. Building the Project

Configure and build the game binary using the ARM Toolchain:

```powershell
# Create build folder
mkdir build
cd build

# Configure CMake using ARM toolchain and Ninja generator
cmake .. -G Ninja -DCMAKE_TOOLCHAIN_FILE="../My32Blit_C/cmake/toolchains/gcc-arm-none-eabi.cmake"

# Build executable
ninja
```

This compiles your binary, applies the relocation offset table, and outputs `hello_blit.blit`. Copy this file onto your SD card in the `/games` directory.

---

## 5. Serial Debugging & CDC Logger

The SDK includes a real-time virtual logging system. When your device is connected via USB:

### 5.1 Writing Log Outputs
In your game, invoke the macro `LOG_INFO` or `LOG_ERROR`:
```c
#include "logger/logger.h"

void init(uint32_t time) {
    LOG_INFO("MY_GAME", "Game booted successfully at %lu ms!", time);
}
```

### 5.2 Reading Log Outputs
1. Connect the 32Blit console to your PC via a USB cable.
2. Open a serial terminal client (e.g. Putty, Tera Term, or screen).
3. Connect to the virtual COM port (CDC device) at speed `115200` baud.
4. Live output will stream to the console in the format:
   `[INFO] [MY_GAME] Game booted successfully at 1000 ms!`
