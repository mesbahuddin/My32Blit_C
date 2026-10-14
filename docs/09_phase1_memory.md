# Phase 1: RAM ownership and startup

Updated 14 October 2026. Implementation and CPU/build validation complete. Firmware boot/display/controls and standalone diagnostic launch/warm-reset relaunch are verified on hardware. Game working-set and remaining metadata/ADC integrity checks are pending; the release gate is not complete.

## Corrected ownership

| Region | Address interval (end exclusive) | Owner |
|---|---|---|
| Firmware data/BSS | `0x20000000..0x2000A000` | Firmware, maximum 40 KiB |
| App HOT_DATA / HOT_BSS | `0x2000A000..0x20018000` | App, maximum 56 KiB |
| Retained crash data / reserved gap | `0x20018000..0x2001A000` | Firmware; first 36 bytes are the crash record |
| Active call/interrupt stack | `0x2001A000..0x20020000` | Firmware and app calls, 24 KiB |
| App data/BSS/heap | `0x24000000..0x2405A800` | App, 362 KiB |
| LTDC front buffer | `0x2405A800..0x24080000` | Display, 150 KiB |
| Firmware D2 buffers/heap | `0x30000000..0x3000C000` | Firmware, 48 KiB |
| App D2_DATA / D2_BSS | `0x3000C000..0x3000FC00` | App, 15 KiB |
| Back-buffer region | `0x3000FC00..0x30048000` | Display, 225 KiB region; RGB565 uses 150 KiB, indexed uses 75 KiB |

Application startup uses the firmware call stack; it does not replace SP. The app linker retains its minimum working-space check but the live stack belongs to the dedicated firmware stack region. Linker assertions constrain the firmware heap minimum, data/stack separation, framebuffer boundaries, and custom app sections. Resident `.lcd_buf` allocations into the application AXI region are rejected.

The current linked firmware heap is `0x300074C0..0x3000C000`: 19,264 bytes. System buffers and ADC storage precede it. Increasing static storage reduces available heap and fails the link if the guaranteed 16 KiB minimum is lost.

## Heap and allocation changes

Firmware and boilerplate `_sbrk` use the same SDK bounds helper and explicit `__heap_start`/`__heap_end` linker symbols. Growth beyond the heap, shrinking below its beginning, and extreme signed requests return failure with ENOMEM without changing the break. No arithmetic crosses a reserved RAM region.

Installer peak allocations are bounded: at most 2,048 relocation entries (8 KiB) and a 4 KiB copy buffer. The count is checked against available file bytes before allocation. The copy buffer is acquired before erasing. Current Doom packages use 1,468 entries and Prince packages use 315. Packages above the cap fail rather than exceeding the firmware budget; scalable streamed relocation processing is a later improvement.

P2 supersedes that table allocation with 64-entry streaming and a 4 KiB heap
copy buffer. Corrected package tables are larger (Doom 2500, Prince 2564); the
streamed installer accepts up to 65536 entries without growing heap use. See
[P2 contracts](11_phase2_contracts.md) for validation and acceptance limits.

Launcher asset-cache and generic cache copy buffers are also reduced to 4 KiB. Full installer relocation validation, flash partition checks, and cache content verification remain P3 work; the whole installer is not yet certified for corrupt packages.

## Custom-section initialization

- `HOT_DATA` / `.dtcm_data`: initialized bytes included in FLASH and copied at launch.
- `HOT_BSS` / `.dtcm_bss`: cleared at launch.
- `D2_DATA` / `.ram_d2`: initialized bytes included in FLASH and copied at launch.
- `D2_BSS` / `.ram_d2_bss`: cleared at launch.

FLASH load pointers add the installation offset once. `_flash_end` now includes custom initialized payloads so they are packaged and installed. Firmware reset additionally clears `.sys_buf` and `.dma_data` without clearing the retained crash record. The boilerplate's existing HOT_DATA initializers are now applied on launch.

## Validation

Full verification produced fresh firmware ELF/BIN/HEX and boilerplate ELF/BIN/BLIT. All 18 tests ran: 14 passed, four existing P2 regressions remained expected failures, none skipped. Two additional fixtures intentionally exceeded HOT_DATA and D2 budgets and were rejected with the expected region-overflow diagnostics.

CPU tests execute the actual ARM-compiled firmware/template `_sbrk` implementations and production startup assembly through pinned [Unicorn 2.1.4](https://pypi.org/project/unicorn/2.1.4/), following its [official API examples](https://www.unicorn-engine.org/docs/tutorial.html). It is a test-only dependency, not linked into firmware.

Coverage includes exact heap exhaustion, failed growth preserving the break, full shrink, failed underflow, INT32_MIN/MAX requests, reuse after shrink, all six normal/custom initialized/zeroed variables, two launches with dirty RAM at offsets zero and 64 KiB, and retained crash-log preservation. The firmware reset test executes actual initialization loops while bypassing peripheral setup/constructors and stopping before main. It verifies that firmware D2 clearing does not touch app D2.

The memory checker inspects real linked firmware/template symbols and sections. Report: workspace `.audit-20261012/p1-final/20261012T192356056216Z/verification.json`, with adjacent compile, test, and memory-layout logs. Failed intermediate runs were retained for diagnosis.

Doom and Prince were also freshly compiled into `.audit-20261012/p1-consumers/` without changing their sources. Both link/package successfully; this does not establish runtime memory compatibility.

CPU emulation does not model peripheral timing, cache/DMA coherency, or a physical display. Emulated startup at a nonzero offset does not fix the separately known package relocation defect. Device validation is required for P1 hardware acceptance.

## Compatibility limits and remaining acceptance checks

### Device checks, 14 October 2026

The P1 firmware from `verification.json` above was programmed at `0x08000000`
through ST-LINK probe `0026002B3133510637363734` on the connected STM32H7
(device ID `0x450`, revision V, 128 KiB internal flash). CubeProgrammer 2.23.0
reported successful download verification. Binary SHA256:
`B1EE78B9DC6C46D639F835F3E210AA626F69A2D075901738C5DCB26BFC13E228`.

Before programming, the complete 128 KiB internal flash was backed up to
workspace `.audit-20261014/device-p1/internal-flash-before.bin` (SHA256
`9DECD53B7000F18D6EBD6CC39A44F3E3CBB6E12CF906546CD15E6374327E36FC`).
Programming targeted internal flash; SD and QSPI game storage were not programmed.

Live SWD inspection confirmed a running core, advancing HAL tick, and zero
CFSR/HFSR. The firmware heap break stayed at `0x300074E0`, within its reserved
`0x300074C0..0x3000C000` interval. Framebuffer readback showed the launcher and
SD game entries (`POP.BLIT`, `DOOM.BLIT`). A subsequent software reset and run
returned to the same launcher, with the same heap break and clear fault status
after 20 seconds. Framebuffer PNGs and runtime logs are in the same audit folder.

COM3 (ST-LINK Virtual COM Port) captures were empty both after programming
(25 seconds) and after reset (20 seconds). This does not establish UART wiring
or logging functionality. No device USB CDC port was enumerated. The user
confirmed that the launcher is visible on the physical screen and responds to
directional controls. Game launch/relaunch, metadata assets, save/load,
and ADC integrity remain unverified. Neither installed game was launched;
the original Prince allocator conflict had not yet been corrected at that check.

### Compatibility follow-up, 14 October 2026

Prince's previously unversioned source was saved as baseline `f75ec18`, then
updated on its own `codex/32blit-hardening` branch in commit `d22ab78`. Its D2
zone now uses the remaining linker-owned app slice after `_eram_d2_bss`;
its `_sbrk` uses the SDK bounds helper. Real ARM allocator initialization and
four stress rounds preserved guarded firmware/display SRAM. The measured
initial pool is 527,360 bytes (527,220 free), 47,104 bytes smaller than the
unsafe original. This is a CPU allocator measurement, not the game's device
working set. Full results: adjacent port `docs/05_p1_memory_compatibility.md`.

Boilerplate commit `fb807fd` adds an opt-in `p1_memory` diagnostic target.
It checks all six ordinary/custom startup values and heap boundaries, dirties
the values, and displays input telemetry. The actual linked diagnostic passed
two emulated launches at offsets zero and 64 KiB; constructors and peripheral
calls were not modeled. These ELF checks do not certify package relocations.
Fresh full workspace verification also passed all 14 applicable checks with
the same four expected P2 failures and both negative linker fixtures.
Report: `.audit-20261014/p1-continuation-verification/20261014T172143047660Z/verification.json`.

After the handheld's own USB data cable was connected, Windows enumerated
the `STM 32Blit SD` volume at K: in MSC mode (VID `0483`, PID `572A`). The
previously missing host USB connection was resolved without a firmware change.
The old `/games/pop.blit` was backed up to `device-p1/pop-before.blit` under the
audit folder, then replaced with the rebuilt package. The diagnostic was copied
to `/games/p1_memory.blit`. Both copies were verified by SHA256; paths, sizes
and hashes are in `.audit-20261014/device-p1/deployment.json`. Safe ejection was
requested before the device launch checks. Game assets and saves were retained.

The user confirmed that the diagnostic showed PASS/7F with advancing frames,
then passed again after exiting and relaunching. SWD readback recorded mask
`0x7F` on both runs, frame counts 1,040 and 935 respectively, and clear CFSR/HFSR.
Between runs, all six initialized/zeroed normal/HOT/D2 values were independently
read as the intended dirty pattern `0xA5A5A5A5`. Firmware heap break was
`0x30007704`, inside its partition. Runtime and dirty-section logs are in the
device audit folder. Framebuffer captures after the replies show the launcher:
the user had already exited, so those images are not diagnostic screen evidence.

HOME long-press, the menu's Exit action, and the firmware exit API currently
call `NVIC_SystemReset`. The observed relaunch therefore uses a warm reset,
with retained application SRAM, rather than a same-boot app switch. The startup
test passed for this supported exit path; same-boot lifecycle cleanup is not
certified. USB CDC now enumerates as COM7 and boot logging was captured there;
COM3 is the separate ST-LINK port.

The user subsequently confirmed a working Prince title screen and first room.
Retained post-exit allocator records show the corrected D2 base `0x3000C000`
and peak used bytes 505,396 from the 527,360-byte pool: 21,964 bytes of capacity
remaining at that observed peak. This measures the short smoke test only;
later rooms and long-session working sets remain unverified. Intro music was
missing because the deployed blob had no pre-rendered MIDI caches.

Five intro/story music caches were converted from the provided reference
archive and added without changing existing asset bytes. Blob size is
5,094,773 bytes, within the 16 MiB asset partition. Firmware now reloads the
watchdog after each Prince blob erase sector and 4 KiB copy, so this longer
cache refresh can run outside the app-manager loop. This is a targeted cache
follow-up; P3's complete validation is still pending. Fresh verification ran
all 18 tests (14 passes, four expected P2 failures) and both negative linker
checks. The firmware flashed with successful download verification; SHA256:
`4AAA4510525BAB65B773A1D5C2F61CD2F27534B69F6954945C6DA306009DE54F`.
Report: `.audit-20261014/music-firmware-verification/20261014T184902037726Z/verification.json`.
Music resource/deployment details are in the Prince port's `docs/06_music_deployment.md`.

The user confirmed audible intro music and a running game after the deployment.
Live SWD inspection showed `_current_app` at the QSPI proxy `0x20005184`, the
corrected D2 zone at `0x3000C000`, and zero CFSR/HFSR. The new observed pool
high-water mark was 510,792 bytes, leaving 16,568 bytes of capacity from the
527,360-byte pool. This is a short test measurement, not a worst-case guarantee.
Runtime log and framebuffer snapshot: `.audit-20261014/device-p1/prince-music-confirmed.*`.
Individual story tracks and later-room/long-session usage remain unverified.

A subsequent physical RIGHT-release test exposed a separate input hysteresis
latch: the firmware used combined physical/synthetic D-pad state to select the
stick release threshold. A targeted fix now tracks stick-generated directions
independently. Fresh builds and three new ARM input regressions passed; the
firmware was flashed with successful verification. Details and remaining
calibration issues are recorded in [10_input_latch_fix.md](10_input_latch_fix.md).

Rebuild applications against linker version 5 to adopt the safe custom-memory ranges. Legacy binaries with custom sections extending into firmware/retained areas cannot be certified by these host checks. API major-version negotiation is unchanged; comprehensive compatibility negotiation is P4 work.

Prince's original `src/z_zone.c` manually started its extra zone at `0x30000800`, overlapping resident firmware D2. The corrected package uses the app-owned interval, but its reduced pool still requires actual game working-set checks. Older copies remain incompatible. Doom's D3/framebuffer zones also need device smoke checks, although those addresses were preserved.

- [x] Correct heap bounds and explicit RAM partitions.
- [x] Bound installer/cache allocations to fit the verified heap.
- [x] Initialize/clear custom app and firmware sections.
- [x] Compile firmware, boilerplate, Doom, and Prince.
- [x] Execute CPU boundary/startup checks and negative linker checks.
- [x] Diagnostic device launch and warm-reset relaunch pass all startup/heap checks.
- [ ] Complete metadata/display/ADC integrity checks and same-boot lifecycle validation.
- [x] Adapt Prince's D2 zone and measure the corrected pool through ARM execution.
- [x] Record Prince's title/first-room smoke test and retained pool high-water mark.
- [ ] Measure later-room/long-session Prince working sets.
- [x] Prince intro music listening confirmation with a live game memory/fault check.
- [ ] Doom device smoke check.
