# 04. Relocatable .blit Binaries

This manual explains how standalone game binaries are packaged, the structure of the `.blit` format, how dynamic relocations are generated at compile time, and the loading and execution sequence on the My32Blit firmware.

---

## 1. Decoupling and the API Bridge Layer

To ensure that compiled games run on any hardware revision of the 32Blit console, the SDK decouples the application code from the firmware through an assembly stub and a C bridge layer.

```mermaid
graph LR
    %% Nodes
    Game[User Game Code]
    Bridge[api_bridge.c]
    APITable[API Function Table at 0x0000F800]
    Firmware[Firmware Services]

    %% Connections
    Game -->|1. Calls blit_now / blit_file_open| Bridge
    Bridge -->|2. Looks up| APITable
    APITable -->|3. Redirects execution| Firmware
```

### 1.1 Assembly Startup Stub (`startup_user.S`)
Located in [startup_user.S](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/standalone/startup_user.S), this file acts as the boot entry point for the game binary:
1. It defines the `.game_header` section containing the game's initial vector table.
2. The reset handler triggers `do_init`, which configures a local stack pointer for the game.
3. It calls the C entry initialization function `c_do_init()`.

### 1.2 C API Bridge (`api_bridge.c`)
Located in [api_bridge.c](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/standalone/api_bridge.c), this code routes calls from the game to the firmware services:
- **API Redirection**: Functions like `blit_now()`, `blit_save_data()`, or `blit_file_open()` check the firmware API table at memory address `0x0000f800` and call the corresponding firmware-exposed callbacks.
- **Input Synchronization**: Every frame, the firmware writes input values to a shared structure. The bridge's `tick_wrapper()` copies these button and joystick values into the local `blit_input` structure before running the game's `update()` tick.
- **Volume/Audio Mapping**: Binds the game's local `blit_channels` pointer directly to the firmware's audio synthesis buffer.

---

## 2. The `.blit` Binary File Layout

A `.blit` file contains metadata, the executable binary payload, and relocation tables merged into a single package:

| File Offset | Section | Contents |
| :--- | :--- | :--- |
| **`0x0000`** | **GAME HEADER** | Magic signature (`32BL`), API versions, title, description, and compressed 16x16 icon. |
| **`0x0200`** | **EXECUTABLE PAYLOAD**| The compiled binary containing code (`.text`), read-only assets (`.rodata`), and initial variables (`.data`). |
| **`End of Payload`** | **RELOCATION TABLE** | The count of relocation targets followed by a flat list of 32-bit offsets to patch. |

### Header Definition
The beginning of every `.blit` file matches the `blit_game_header_t` struct:
```c
typedef struct {
    uint32_t entry_point;    // Pointer to reset handler (do_init)
    uint32_t magic;          // '32BL' signature (0x4C423233)
    uint8_t  api_major;
    uint8_t  api_minor;
    uint16_t pad;
    char     title[32];
    char     description[64];
    char     author[16];
    char     version[8];
    uint8_t  icon[256];      // 16x16 pixel icon payload (8-bit color index)
} blit_game_header_t;
```

---

## 3. Dynamic Relocations

Because the STM32H750 lacks a Memory Management Unit (MMU) to map virtual addresses, game binaries must execute at whichever physical RAM address the firmware allocates for them at runtime.

### Relocation Table Generation
1. During game compilation, the linker is instructed to emit relocation debug data (`-Wl,--emit-relocs`).
2. The python build script `blit_build.py` parses the output ELF file's relocation sections (such as `.rel.text`, `.rel.rodata`, and `.rel.data`).
3. It filters out all symbol offsets that refer to absolute addresses.
4. It appends these offset addresses as a flat array of 32-bit values to the end of the `.blit` file, preceded by a 32-bit count of relocations.

---

## 4. The App Loader & Execution Sequence

When a user selects a game from the Launcher menu, the firmware loads and executes the binary using the following sequence:

```mermaid
sequenceDiagram
    participant Launch as System Launcher
    participant Loader as Firmware Loader
    participant RAM as AXI SRAM Heap
    participant Cache as CPU Cache
    participant Game as game.c (do_init)

    Launch->>Loader: Select Game & Load File
    Loader->>Loader: Verify Magic Signature ('32BL') & API Version
    Loader->>RAM: Allocate Contiguous Memory Block
    Loader->>RAM: Copy Executable Payload (.text, .rodata, .data)
    Loader->>RAM: Parse Relocation Table & Patch Relative Addresses
    Loader->>Loader: Populate API Table at 0x0000F800
    Loader->>Cache: Clean D-Cache & Invalidate I-Cache
    Loader->>Game: Jump to entry_point (Reset Handler)
```

### Step 1: Validation
The loader reads the first 128 bytes of the `.blit` file and verifies:
- The magic word matches `0x4C423233` ('32BL').
- The `api_major` matches the firmware's major API version.

### Step 2: Memory Allocation
The loader reads the payload size from the header and allocates a contiguous chunk of memory on the AXI SRAM heap.

### Step 3: Copying Payload
The loader copies the `.text`, `.rodata`, and `.data` payload from the SD card directly into the allocated memory block.

### Step 4: Applying Relocations
The loader seeks to the end of the file to locate the relocation table. It loops through the offsets and patches the target addresses:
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
This patches all relative jump targets and static data pointers to point to their actual loaded memory addresses in AXI SRAM.

### Step 5: Setting the API Table
The firmware populates the API table structure at memory address `0x0000f800` in ITCM RAM with function pointers for screen mode setting, files read/write, random number generator, and exit callbacks.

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
The game starts running in user context, handing control over to `do_init` and then `init()` / `update()` / `render()` callbacks.
