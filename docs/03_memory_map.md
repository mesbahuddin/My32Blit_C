# RAM and flash ownership

The linker scripts and emitted ELF/map files are authoritative. These are reserved regions, not all freely allocatable heap. Ranges below are half-open.

| Region | Range | Owner/use |
|---|---|---|
| ITCM reservation | `0x00000000..0x0000F800` | Linker region available in principle; current app `.itcm*` is emitted in QSPI |
| ITCM API | `0x0000F800..0x00010000` | Resident API table/data; app must not overwrite |
| DTCM firmware | `0x20000000..0x2000A000` | Resident firmware data |
| DTCM application | `0x2000A000..0x20018000` | 56 KiB custom initialized/BSS data |
| Retained crash/gap | `0x20018000..0x2001A000` | Retained crash record and separation |
| Shared call stack | `0x2001A000..0x20020000` | 24 KiB firmware/application stack |
| AXI application | `0x24000000..0x2405A800` | 362 KiB data/BSS/bounded heap |
| AXI front buffer | `0x2405A800..0x24080000` | 150 KiB LTDC buffer |
| D2 firmware | `0x30000000..0x3000C000` | Resident buffers, ADC DMA, bounded firmware heap |
| D2 application | `0x3000C000..0x3000FC00` | 15 KiB custom sections |
| D2 render buffer | `0x3000FC00..0x30048000` | 225 KiB rendering buffer reservation |

Firmware `_sbrk` uses `__heap_start/__heap_end`; the template uses the app heap boundaries. Growth/shrink/overflow checks return `ENOMEM`. Actual remaining heap depends on linked data/BSS, and cannot be increased by consuming framebuffers or resident buffers. The measured P4 firmware heap was 19,264 bytes; consult the current map after every firmware change.

`HOT_DATA` / `HOT_BSS` and `D2_DATA` / `D2_BSS` distinguish initialized custom data from zeroed custom data. Startup copies initialized load images from the installed QSPI location and clears each BSS range. It preserves retained firmware crash data and uses the firmware stack; it does not install a private stack. `FAST_CODE` uses `.itcm_text` and `HOT_CODE` uses `.itcm`; the current linker collects both into a FLASH output section. Its ITCM copy range is empty, so these annotations do not currently place app code in ITCM. Re-enabling copied ITCM code would require relocation/startup evidence and is deferred. Review linker coverage before inventing another section.

QSPI is physically 32 MiB at `0x90000000`. The approved partitions are:

| Offset | Capacity | Purpose |
|---|---|---|
| 0 MiB | 8 MiB | Application image; 64 KiB aligned install offset |
| 8 MiB | 8 MiB | Doom WAD cache |
| 16 MiB | 16 MiB | Prince asset/music blob cache |

The app linker describes the physical flash window; installer/package checks enforce the smaller app partition. RAM does not relocate when the app install offset changes. Only validated QSPI image references relocate.

Fresh strict verification checks ownership/alignment, runs compiled heap/startup fixtures including dirty-memory relaunch, and requires oversized custom sections to fail linking. Cache maintenance is peripheral-specific: buffers shared with DMA/LTDC need the operations implemented by their drivers; do not apply blanket assumptions based on the CPU's D-cache setting.

Prince's P4 observed peak was 510,792 bytes in its 527,360-byte multi-zone pool. This measured smoke test leaves limited headroom and does not establish a later-level full-game budget.
