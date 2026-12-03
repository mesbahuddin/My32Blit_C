> **RETIRED / ARCHIVED (3 December 2026):** This legacy superloop firmware & C SDK repository has been superseded by **`My32Blit_AtlasOs`** (Event-Driven Console Kernel ABI v2.1, zero-reset instant return, HIL-verified audio driver, 3D boot splash, crisp `1:1` status bar, smooth-alpha launcher icons, and OS app suite). This repository is frozen at tag `v-final-legacy-archive` for historical reference only.

# My32Blit_C firmware and C SDK

Firmware, resident launcher and C application SDK for the STM32H750 32Blit handheld. The SDK includes graphics, input, synth/PCM audio, files, per-app saves and negotiated hardware outputs. Standalone apps execute from QSPI through the resident API bridge.

Start with the [developer manual index](docs/00_index.md), [build setup](docs/01_getting_started.md) and [P5 release status](docs/15_phase5_release.md). The [hardening plan](docs/06_hardening_plan.md) records the audit phases and proposed future features.

The verified Windows workflow uses adjacent SDK/Tools/Boilerplate folders, pinned Python dependencies and CMake/Ninja/ARM GCC. Configure/build presets are provided; CTest runs the strict workspace verification. [Commands and coverage](../My32Blit_C_Tools/docs/verification.md).

The board uses SPI1 SD/FatFS, SPI4 LCD control with LTDC/DMA2D display support, and TIM6 interrupt-driven DAC audio. RAM and QSPI partitions are explicit; consult the [memory map](docs/03_memory_map.md) before changing allocators or flash placement. Use the firmware installer/cache services for QSPI writes.

Source lives under `src/platform` (BSP/HAL integration), `src/sdk/engine` (SDK/resident services), `src/apps/launcher` (browser/installer), `standalone` (app startup/bridge), and `src/test` (fixtures/diagnostics). Public CMake entry: `My32Blit_C.cmake`. No binary or package is published automatically by the local verification workflow.
