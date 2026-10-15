# Firmware and standalone architecture

`src/platform/main.c` calls `bsp_init()`, delays two seconds, consumes a retained crash report, initializes the app manager, scans the SD game browser and runs the launcher. Test-only boot-install/storage options are OFF in normal builds.

In `src/platform/bsp/bsp.c`, stage 0 configures MPU, caches, HAL and clocks. Stage 1 initializes peripheral clocks/GPIO, timers/DMA controller, logging UART, display, inputs/ADC, I2C sensors, SPI SD/FatFS, persisted joystick calibration, audio, QSPI, USB CDC and the watchdog. SD initialization precedes calibration loading. Do not infer a DMA audio implementation from the generic DMA-controller initialization.

The display uses SPI4 for LCD controller commands and LTDC for scanout, with DMA2D support. Screen modes include RGB565 160x120/320x240 and indexed 320x240. The front buffer is reserved in AXI RAM and the application rendering buffer in D2 RAM. Treat buffer formats, strides and palette state as mode-dependent.

Audio is **TIM6 interrupt-driven DAC1 channel 2**, on PA5, around 22.05 kHz. `src/platform/bsp/brd/audio.c` writes `DHR12R2` directly from `blit_get_audio_frame()`; this is not SAI or DMA audio. The mixer supports synth channels and PCM ring input. Streaming/refill work must remain bounded; the DAC interrupt can consume app callbacks until lifecycle cleanup stops them. The amplifier is controlled through PC13. File formats do not change the physical output backend.

The SD card uses **SPI1**, not SDMMC. FatFS provides the resident file service. USB starts as CDC logging and the launcher can expose the SD through MSC. Files must not be independently modified by both host and app while the host owns the volume. Current outputs and handles are cleaned up when leaving an app.

The installer runs from resident firmware with QSPI users quiesced. It validates packages before erasing and checks copy/relocation results. The game code executes from mapped QSPI while its data and custom sections occupy assigned RAM. The startup loads initialized RAM and zeros BSS/custom BSS each launch, then establishes the bridge and calls application `init`.

The API table at ITCM `0xF800` and mutable data at `0xF900` are shared through `engine/api_abi.h`. The 1.0 prefix remains available; the P4 1.1 extension requires a recognized magic, table length and capability bits. Newly built bridges fail closed for unavailable appended services. Older Doom/Prince embedded bridges were smoke-tested on P4 firmware; rebuilding those games uses the current bridge and requires its own device check.

The main loop polls input, updates app state, renders and services firmware work. HOME hold exits through cleanup/reset. Blocking ports must use the offered input/flip/watchdog/PCM functions so firmware UI and watchdog continue to run. A hardware fault records retained diagnostic state and resets; this is not an orderly save/close path. See [P4 lifecycle details](14_phase4_api_saves_outputs.md).
