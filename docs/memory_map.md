# My32Blit_C Memory Architecture

This document details the physical memory partitions, linker configurations, cache maintenance protocols, and data alignment rules for the `My32Blit_C` system.

---

## 1. Physical Memory Map

The STM32H750VBT6 microcontroller contains a heterogeneous memory architecture with multiple memory domains operating at different speeds and bus widths.

| Memory Region | Bus / Domain | Start Address | Length (Bytes) | Relative Speed & Access Rules |
| :--- | :--- | :--- | :--- | :--- |
| **ITCM RAM** | ITCM (64-bit) | `0x00000000` | 64 KB | Zero wait-state, 1-cycle access. Used for bootloader vector table and fast executable code. |
| **DTCM RAM** | DTCM (2x32-bit) | `0x20000000` | 128 KB | Zero wait-state, 1-cycle access. Used for stack and high-speed data (`.dtcm_data`). |
| **AXI SRAM** | AXI (64-bit / D1) | `0x24000000` | 512 KB | Connected to 64-bit AXI bus. Used for standard game data (`.data`, `.bss`, heap). |
| **SRAM D2** | AHB (32-bit / D2) | `0x30000000` | 288 KB | Shared between SRAM1 (128K), SRAM2 (128K), and SRAM3 (32K). Ideal for framebuffers, DMA descriptors. |
| **SRAM D3** | AHB (32-bit / D3) | `0x38000000` | 64 KB | Dedicated D3 domain memory. Kept free for system/diagnostic tasks. |
| **Internal Flash** | AXI | `0x08000000` | 128 KB | High-speed internal Flash. Houses the bootloader/firmware itself. |
| **QSPI Flash** | AXI (External) | `0x90000000` | 32 MB | External QSPI chip configured in memory-mapped mode. Stores game binaries (`.blit` packages) and raw assets. |

---

## 2. Linker Allocation Strategy

The memory layout is controlled by two linker scripts: [STM32H750VBTX_FLASH.ld](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/STM32H750VBTX_FLASH.ld) for the firmware, and [app.ld](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/src/sdk/app.ld) for compiled games.

```
+-------------------------------------------------------------+
| 0x08000000 [Flash: 128KB]                                   |
|   - bootloader, .text, .rodata                              |
+-------------------------------------------------------------+
| 0x20000000 [DTCM RAM: 128KB]                                |
|   - 0x20000000: User Stack & Heap                           |
|   - 0x2000A000: .dtcm_data (frequently used variables)     |
+-------------------------------------------------------------+
| 0x24000000 [AXI SRAM: 512KB]                                |
|   - 0x24000000: Game .data & .bss (362KB)                   |
|   - 0x2405A800: .ltdc (LTDC Front Buffer: 150KB)            |
+-------------------------------------------------------------+
| 0x30000000 [SRAM D2: 288KB]                                 |
|   - 0x30000000: .ram_d2 (Free D2 DMA buffers: 63KB)         |
|   - 0x3000FC00: .fb (Engine Back Buffer: 225KB)             |
+-------------------------------------------------------------+
```

### 2.1 Firmware Memory Sections
* **`.text` / `.rodata`**: Placed inside internal Flash (`0x08000000`).
* **`.data` / `.bss`**: Placed inside AXI SRAM (`0x24000000` to `0x2405A7FF`).
* **`.dtcm_data`**: Allocated starting at `0x2000A000` to keep DTCM free space below it for the system stack. Stores fast arrays such as the math lookups, audio state parameters, and active particles.
* **`.ltdc` (LTDC Front Buffer)**: Allocated in AXI SRAM at address `0x2405A800` (length 150 KB) to store the physical display scan output.
* **`.fb` (Engine Back Buffer)**: Allocated in D2 SRAM at address `0x3000FC00` (length 225 KB) to serve as the rendering canvas.

### 2.2 Relocatable App Linker Script (`app.ld`)
Standalone games compile to relocatable ELF objects.
* **Entry Point**: Mapped to `do_init` (weakly defined in [startup_user.S](file:///h:/ProgrammingWorkspaces/Programming_32Blit/32Blit_Workspace_C/My32Blit_C/standalone/startup_user.S)).
* **Offset 0**: The game header section `.game_header` MUST be at offset `0` of the executable.
* **Symbol Resolving**: Linker places symbol references relative to memory regions `FLASH` (`0x90000000`) and `AXI_RAM_DATA` (`0x24000000`). The runtime loader reads these relocations and dynamically shifts addresses to where the game is actually loaded on the heap.

---

## 3. Cache Management Protocols

The Cortex-M7 features a 32 KB instruction cache (I-Cache) and 32 KB data cache (D-Cache). Cache maintenance is required because hardware DMA controllers (SAI, SDMMC) and the DMA2D graphics accelerator bypass the CPU cache:

```
                  +-----------+
                  |  CPU Core |
                  +-----+-----+
                        |
                  +-----+-----+
                  | L1 Cache  |
                  +-----+-----+
                        |
            +-----------+-----------+
            |                       |
      +-----+-----+           +-----+-----+
      |  DMA2D    |           | AXI RAM / |
      |           |           | SRAM D2   |
      +-----------+           +-----------+
```

### 3.1 D-Cache Maintenance Rules
1. **Writing to Screen (CPU -> DMA2D)**:
   Before triggering a DMA2D flip transfer, the CPU must write-back (flush) dirty cache lines to physical RAM:
   ```c
   SCB_CleanInvalidateDCache_by_Addr((uint32_t *)__fb_start, cache_size);
   ```
   If omitted, DMA2D will transfer stale, un-updated data from physical RAM, leading to visual artifacts.

2. **Reading from SD Card (DMA -> CPU)**:
   Before reading data updated by the SDMMC DMA handler, the CPU must invalidate its local cache to force reloading from physical memory:
   ```c
   SCB_InvalidateDCache_by_Addr((uint32_t *)read_buffer, size);
   ```

### 3.2 I-Cache Maintenance Rules
* **Dynamic Loading**:
  When the firmware loader extracts a `.blit` app from the SD card and relocates it into execution RAM, the instructions are written as data. Before jumping to the app's entry pointer, the instruction cache must be completely invalidated:
  ```c
  SCB_InvalidateICache();
  ```
  If omitted, the CPU may execute stale instructions matching whatever was in the cache at those addresses.

---

## 4. Data Alignment Rules

Due to the ARM Cortex-M7 architecture, correct data alignment is critical:
* **Stack Alignment**: The stack pointer must always be aligned on **8-byte boundaries** (`ALIGN(8)`). Violating this can lead to memory faults during hardware interrupt entries.
* **DMA Alignment**: Any buffers passed to SAI DMA or SDMMC MMC channels must be aligned to **32-byte boundaries** (cache line size). If a buffer is not aligned to cache boundaries, flushing/invalidating it may corrupt neighboring variables sharing the same cache line.
* **Unaligned Access**: While the Cortex-M7 support unaligned access for standard registers, it causes severe performance penalties (up to double the clock cycles) and will cause instant HardFault errors on load-multiple/store-multiple assembly operations (`LDM`/`STM`).
