# The `.blit` Executable Format, Loader & Runner

This document explains how standalone game binaries are packaged, the structure of the `.blit` format, how dynamic relocations are generated, and the step-by-step loading and execution process on the `My32Blit_C` firmware.

---

## 1. Standalone Application Wrapper

To ensure games do not need to be recompiled for specific hardware revisions, the SDK decouples application code from the firmware using an API bridge layer.

### 1.1 `startup_user.S`
Located in [startup_user.S](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/standalone/startup_user.S), this assembly file acts as the game's initialization stub:
1. Defines the `.game_header` section containing the game's initial vector table.
2. The reset handler triggers `do_init`, which sets up a local stack pointer.
3. Invokes the C-level entry function `c_do_init()`.

### 1.2 `api_bridge.c`
Located in [api_bridge.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/standalone/api_bridge.c), this file bridges public engine calls to the firmware:
* **API Redirection**: Functions like `blit_now()`, `blit_save_data()`, or `blit_file_open()` check the firmware API table at `0x0000f800` and call the corresponding firmware-exposed callbacks.
* **Input Synchronization**: Every tick, the firmware copies inputs to `api_data`. The bridge's `tick_wrapper()` copies these button/tilt values into the local `blit_input` structure before running the game's `update()` tick.
* **Volume/Audio Mapping**: Binds the game's local `blit_channels` pointer directly to the firmware's audio synthesis buffer.

---

## 2. The `.blit` Binary File Layout

The `.blit` file contains metadata, the executable binary code, and relocation tables merged into a single package.

```
+---------------------------------------------------------+
| GAME HEADER (Offset 0)                                  |
|   - Reset Handler Vector / Entry Pointer                |
|   - Magic Word: '32BL' (0x4C423233)                     |
|   - API Version (Major, Minor)                          |
|   - Game Title, Description, Author                     |
|   - Compressed Icon Sprite (16x16 pixels)               |
+---------------------------------------------------------+
| EXECUTABLE BINARY PAYLOAD                               |
|   - .text (Executable instructions)                     |
|   - .rodata (Read-only data / assets)                   |
|   - .data (Initialized data templates)                  |
+---------------------------------------------------------+
| RELOCATION TABLE (Appended at End)                      |
|   - Count of relocations                                |
|   - Array of 32-bit offset addresses to patch           |
+---------------------------------------------------------+
```

### The Header Structure
The beginning of every `.blit` file matches the `blit_game_header_t` struct:
```c
typedef struct {
    uint32_t entry_point;    // Pointer to reset handler (do_init)
    uint32_t magic;          // '32BL' signature
    uint8_t  api_major;
    uint8_t  api_minor;
    uint16_t pad;
    char     title[32];
    char     description[64];
    char     author[16];
    char     version[8];
    uint8_t  icon[256];      // 16x16 icon payload
} blit_game_header_t;
```

---

## 3. Dynamic Relocations

Since the STM32H750 lacks a Memory Management Unit (MMU) to map virtual addresses, game binaries must execute at whichever physical RAM address the firmware allocates for them at runtime.

### 3.1 Relocation Generation
1. During game compilation, the linker is instructed to emit relocation debug data (`-Wl,--emit-relocs`).
2. The python build script `blit_build.py` parses the output ELF file's relocation sections (such as `.rel.text`, `.rel.rodata`, and `.rel.data`).
3. It filters out all symbol offsets that refer to absolute addresses.
4. It appends these offset addresses as a flat array of 32-bit values to the end of the `.blit` file, preceded by a 32-bit count of relocations.

---

## 4. The App Loader & Execution Process

When a user selects a game from the Launcher menu, the firmware loads and executes the binary using the following sequence:

```
[Launcher Selects Game]
          |
[1. Parse Game Header] ---> (Validates magic word & API compatibility)
          |
[2. Allocate Memory]   ---> (Allocates contiguous memory chunk on heap)
          |
[3. Copy Payload]      ---> (Copies executable payload into allocated RAM)
          |
[4. Perform Relocs]    ---> (Loops through offset table and patches addresses)
          |
[5. Set API Table]     ---> (Writes firmware function pointers to 0x0000F800)
          |
[6. Invalidate Cache]  ---> (Invalidates I-Cache & cleans D-Cache for safety)
          |
[7. Jump to do_init]   ---> (Jumps to entry_point vector in RAM)
```

### Step 1: Validation
The launcher opens the `.blit` file from the SD card using FatFS, reads the first 128 bytes, and validates:
* The magic word is `0x4C423233` ('32BL').
* The `api_major` matches the firmware's `BLIT_API_VERSION_MAJOR`.

### Step 2: Memory Allocation
The loader reads the payload size and allocates a contiguous chunk of memory on the AXI SRAM heap (or external QSPI if configured).

### Step 3: Copying Payload
The loader copies the `.text`, `.rodata`, and `.data` payload from the SD card directly into the allocated memory.

### Step 4: Applying Relocations
The loader seeks to the end of the file to locate the relocation table. It loops through the offsets:
```c
uint32_t *relocs = ...; // Relocation offsets array loaded from file
uint32_t load_base = (uint32_t)allocated_mem;

for (uint32_t i = 0; i < reloc_count; i++) {
    // Locate the target pointer inside the loaded binary
    uint32_t *patch_target = (uint32_t *)(load_base + relocs[i]);
    
    // Add the load base address to the relative offset pointer
    *patch_target += load_base;
}
```
This patches all relative jump targets and static data pointers to point to their actual loaded memory addresses.

### Step 5: Setting the API Table
The firmware populates the API table structure at memory address `0x0000f800` in ITCM RAM:
* Copies function pointers for screen mode setting, files read/write, random number generator, and exit callbacks.
* Sets the `channels_ptr` to point to the system mixer channel buffers.

### Step 6: Cache Invalidation
To ensure the CPU executes the new code correctly without pipeline issues:
1. Flushes dirty data cache lines: `SCB_CleanInvalidateDCache();`
2. Invalidates the instruction cache: `SCB_InvalidateICache();`
3. Executes a Data Synchronization Barrier (`__DSB()`) and Instruction Synchronization Barrier (`__ISB()`).

### Step 7: Execution Jump
The firmware jumps to the `entry_point` address specified in the game's header:
```c
void (*game_entry)(void) = (void (*)(void))header.entry_point;
game_entry();
```
The game starts running in user context, Handing control over to `do_init` and then `init()` / `update()` / `render()` callbacks.
