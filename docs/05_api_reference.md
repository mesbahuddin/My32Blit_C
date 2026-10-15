# API and lifecycle reference

Use `#include "engine/engine.h"`. This is a source-linked guide to the supported contracts, not a generated exhaustive symbol list. Declarations in headers and `engine/api_abi.h` are authoritative.

## Entry points

Standalone `engine.h` includes `app_callbacks.h` so incompatible callback definitions fail compilation. Legacy source declaring `void update` must migrate to `int update` and explicitly return zero to continue. Standalone user code supplies `void init(uint32_t time)`, `int update(uint32_t time)` and `void render(uint32_t time)`. `update` returns zero to continue; a nonzero result requests exit. The game header's init pointer is the **bool-returning bridge** `c_do_init`, not the user `void init`. The firmware honors a false bridge initialization result. Built-in resident apps use `blit_app_t` conventions, which must not be confused with the standalone user interface.

Startup initializes ordinary/custom RAM, then the bridge checks API compatibility, creates `blit_fb`, synchronizes input and calls user init. `blit_now()` returns milliseconds; normal callbacks receive time. Blocking ports must poll/flip and service the watchdog through recognized API functions rather than bypassing lifecycle ownership.

| Area | Interface/source | Contract |
|---|---|---|
| Screen | `engine.h`, `graphics/surface.h` | `blit_set_screen_mode(mode)` updates framebuffer mode/shape; drawing uses `blit_fb` |
| Input | `engine/input.h`, `core/input.c` | state is held input, pressed/released are edges; joystick is calibrated/deadzoned |
| Sprites | `graphics/surface.h` | `bool blit_surface_load_sized(blit_surface_t *, const uint8_t *, size_t)`; unload owned decoded pixels |
| Audio | `audio/audio.h` | channel synthesis and bounded PCM input; TIM6/DAC is the hardware backend |
| Timing | `timer.h`, `tween.h` | timers/tweens are advanced by the bridge's normal tick path |
| Files | `file.h` | open returns `blit_file_t`; read/write return byte count or error; close handles on exit |
| Persistence | `save.h` | firmware-mediated identity/slots; bool success and exact payload size |
| Outputs | `input.h`, `api_abi.h` | `blit_LED`, `blit_vibration`, `blit_backlight` published through negotiated capability |

## Files and saves

```c
bool blit_set_save_identity(const char *identity);
bool blit_save_data(const void *data, uint32_t size, int slot);
bool blit_load_data(void *data, uint32_t size, int slot);
bool blit_remove_save(int slot);
bool blit_get_save_path(char *out_path, uint32_t max_len);
blit_file_t blit_file_open(const char *filename, int mode);
int32_t blit_file_read(blit_file_t *file, uint32_t offset, uint32_t length, void *buffer);
int32_t blit_file_write(blit_file_t *file, uint32_t offset, uint32_t length, const void *buffer);
bool blit_file_close_checked(blit_file_t *file);
void blit_file_close(blit_file_t *file);
```

Choose a stable 1-48 character ASCII alphanumeric/underscore/hyphen ID before any save operation. Firmware lowercases it and locks identity after first use. Without an explicit ID, normalized SD launch path hashing supplies a legacy identity; moving/renaming such a package can change its save context. New apps should set their ID. Direct-flash launches without valid context cannot save.

Slots are -1 (default) or 0..9, with a 65,536-byte payload maximum. Files live under `/save/<identity>/{default,slotN}.bsv`. The 20-byte `<IHhIII>` envelope contains magic `0x31565342`, version 1, slot, payload size, payload CRC32, and CRC32 of the first 16 header bytes. Loading requires exact size and validates CRCs before copying; a late I/O error may leave a partially copied destination. Stage/verify and valid `.bak` recovery protect previous data, but do not make FAT power-loss atomic. Legacy global `save.dat` is not silently imported.

`BLIT_FILE_APPEND` takes precedence over `BLIT_FILE_WRITE`; append writes seek the actual EOF even when offset zero is supplied. Check byte counts and checked close. Arbitrary file paths are not automatically restricted to the app save directory; use `blit_get_save_path` to construct app-owned log paths. Consult [P4](14_phase4_api_saves_outputs.md) for limits of bridge versus resident services.

## Negotiation and outputs

The firmware now advertises API 1.2 while ordinary packages retain a 1.0 minimum header. The original save/output extension remains compatible with 1.1 firmware. Append-only services require major/minor compatibility, magic `0x31495041`, core table byte length 192..256 and capability bits (saves 1, outputs 2). Diagnostics adds capability 4, minor >=2 and a 196-byte table, with a bounded 72-byte snapshot. See [memory/audio diagnostic contracts](16_optional_memory_audio_diagnostics.md). Both sides use shared layout assertions. Never call a historical table tail solely because a pointer appears nonzero.

The bridge owns app output requests independently of firmware input copies and publishes them after init/update and before blocking poll/flip. LED uses RGB; vibration/backlight are clamped to 0..1; nonfinite values fail safely. Requested brightness multiplies the user's brightness limit. The system menu suppresses rumble and restores menu brightness. App exit resets LED/rumble/brightness, closes pooled handles and resets audio callbacks/PCM under an interrupt mask while preserving user volume. Fault-reset recovery does not promise successful file closure.
