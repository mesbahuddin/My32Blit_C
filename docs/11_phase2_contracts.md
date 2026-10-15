# Phase 2: assets and package contracts

15 October 2026. Code and host/ARM validation are complete. Physical device
offset/render checks are pending; P2 hardware acceptance is not complete.

## SPRITE bytes and ownership

The wire prefix is `SPRITE` (6 bytes), encoding `RW`/`PK`/`RL` (2), then a
little-endian 32-bit **total sprite length**, including that 12-byte prefix.
The body is width/height (two little-endian 16-bit values), format 2, palette
count (one byte, zero means 256), RGBA palette entries, then indexed pixels.
Dimensions are positive and at most 32767 each. Palette indices must be in range.

RW stores one byte per pixel. PK uses MSB-first indices with
`max(1, ceil(log2(palette_count)))` bits each. RL stores a flag bit: zero means
one pixel, one means an eight-bit count-minus-one followed by the index bits.
Runs must fit the remaining pixel count. Only the final byte may contain zero
padding; extra encoded bytes, truncated streams, unknown encodings, invalid
dimensions and out-of-range indices fail validation.

`blit_surface_load_sized(surface, bytes, length)` validates before allocating.
RW pixels and palettes are borrowed from the asset. PK/RL pixels are decoded
into an owned allocation. `blit_surface_unload` frees only that decoded storage
and clears the surface; unload before reloading. Failure leaves an empty surface.
Keep the original asset alive while its palette/RW pixels are in use. The legacy
lengthless loader remains for trusted embedded assets; it cannot establish the
actual memory extent from a pointer alone.

`owned_data` is appended to the public surface structure. Rebuild SDK consumers
to use the new layout and loader; existing binaries retain their own embedded
SDK code and do not gain the decoding fix. The firmware API table prefix is
unchanged. Palette-to-palette blits use source palette alpha zero for transparency;
opaque index zero is rendered. Nonzero alpha copies indices in P-to-P blits;
RGBA/RGB565 targets use the existing alpha blender.

Metadata readers honor total sprite lengths and the file-type list. The browser
finds metadata from the RELO/BLIT image lengths and reads its beginning into the
existing 4 KiB buffer, so large splash images no longer hide the title/author.
Images outside that prefix are omitted. Metadata image pointers are borrowed
from the shared buffer and expire when another browser read reuses it. Invalid
legacy images can be omitted while bounded text fields remain readable.

## Relocation packages

The packager processes ABS32/TARGET1 fields in all allocated, file-backed
sections, translating VMA fields to their FLASH LMA through ELF load segments.
Only values referring to this app image (including its one-past-end marker) are
relocated. RAM/peripheral pointers and pointers into separate QSPI asset regions
are unchanged. Header pointers, const tables, constructors, and initialized
HOT/D2 pointers are included; relocation entries are unique and sorted.

Startup's `_sidata`, `_sidtcm_data`, `_siram_d2`, and `_siitcm_text` load bases are
excluded because production assembly already adds the installation offset.
References using those symbols must follow that same relative-load convention.
Unsupported flash MOVW/MOVT fields and relative RAM-to-flash references fail
packaging rather than silently producing an invalid image. Stale GNU ld unwind
records outside their linked output section are ignored.

BLITMETA checksums now cover the unrelocated game image, matching the Construct
game schema. The host validator recognizes the prior metadata-only checksum
with an explicit warning; that legacy checksum does not verify game code.

Corrected Doom and Prince packages have 2500 and 2564 relocations, respectively.
The installer therefore streams 64 entries at a time with a 4 KiB heap copy
buffer, rather than allocating the table. Its cap is 65536 entries. It preflights
table reads, sorting, alignment, field/value ranges, required nonzero-offset
header relocations, image bounds and the 8 MiB app partition before erasure.
Allocation, read, seek, erase and write failures report failure. Watchdog service
continues during preflight and writes. This prerequisite does not complete P3:
full checksum/cache identity, partial-install invalidation and broader recovery
checks remain pending.

## Verification and device workflow

Strict fresh verification passed 37 tests, with no expected failures or skips.
ARM execution checks include RW/PK/RL round trips with varied palettes/padding,
malformed streams, allocation failure, cleanup, palette alpha, metadata bounds,
actual installed-package startup/constructors/custom pointers at 0/64/128 KiB,
dirty relaunch, and the actual installer processing 3000 relocations with only
4 KiB allocated. Invalid tables/allocation failures caused no erases; injected
read/erase/write failures did not return success. Two linker-overflow fixtures
and an unsupported MOVW/MOVT package were rejected as expected.

Latest report: workspace
`.audit-20261014/p2-final/20261014T202443511794Z/verification.json`.
Doom/Prince were rebuilt and both validate at nonzero offsets; their output is
in `.audit-20261014/p2-consumers/`. Assets remain byte-format compatible.

The firmware has an opt-in hardware-test configuration:
`BLIT_TEST_APP_PATH=/games/my_game.blit` with `BLIT_TEST_APP_OFFSET=65536` or
`131072`. It installs/launches that file automatically at boot. Default builds
leave the path empty and use the normal launcher. The test overwrites selected
app-cache sectors; SD packages and QSPI asset regions at 8/16 MiB are preserved.
Restore standard firmware after testing. Hardware test builds are in
`.audit-20261014/p2-device/`.

Hardware checks on 2026-10-15 installed the fresh playground from SD at both
64 KiB and 128 KiB. SWD confirmed active headers at `0x90010000` and
`0x90020000`, relocated callback and sprite palette/function pointers, decoded
owned pixel buffers in app AXI RAM, advancing ticks/frame counters, about
58 FPS, and zero CFSR/HFSR. Framebuffer captures show the vector and audio tabs.
The vector tab has overlapping text; layout across both resolutions remains
a separate visual check, not a clean visual acceptance result.

Standard launcher firmware was then restored with successful flash verification;
its SHA-256 is
`E0D512349C9CA26551A137FB36E842E7DE3E518F258C44914F74C9426E8525A5`.
The launcher framebuffer and clear fault registers were checked after restoration.
Fresh playground, Doom, and Prince packages were copied to `/games` with matching
SHA-256 hashes. Prior Doom/Prince packages were backed up; game assets and saves
were preserved. Evidence, captures, flash logs and package hashes are in workspace
`.audit-20261015/device-p2/` (`deployment.json`). CDC logs also confirm normal
launcher installation of the 57392-byte playground image with 226 streamed
relocations at offset zero, successful init/render, and switching to 320x240.
SWD confirmed the active app header at `0x90000000` and clear fault registers.
The user confirmed the playground sprite/control, tab navigation, resolution
toggle, exit and second-launch checks. Follow-up SWD showed the app active at
offset zero, about 58 FPS and zero CFSR/HFSR
(`playground-relaunch-state.log`). Exit/relaunch uses the firmware's reset-based
lifecycle. This smoke check does not resolve the captured vector-tab text overlap.
Rebuilt Doom installed successfully with 2500 streamed relocations and entered
gameplay. Its smoke check exposed analog-center drift, fixed in the firmware
as described in [12_board_joystick_calibration.md](12_board_joystick_calibration.md).
The user confirmed joystick/D-pad movement and release work after calibration;
live SWD showed neutral input and zero CFSR/HFSR. Calibration subsequently
reloaded across reset and Prince installed with 2564 streamed relocations;
SWD confirmed active Prince callbacks, neutral input and zero CFSR/HFSR.
The user confirmed rebuilt Prince intro music, gameplay and normal LEFT/RIGHT
release. Final SWD again showed neutral input, correct D2 zone base
`0x3000C000` and zero CFSR/HFSR (`prince-gameplay-confirmed.log`).

P2 asset/package and nonzero-offset execution acceptance is complete. The device
is left running Prince on normal launcher firmware with the board-calibration
follow-up (SHA-256 and tests in docs/12). Remaining observations for later
validation are the playground vector-tab text overlap, explicit Doom sound
confirmation, and long-session/later-level game budgets. P3 cache/checksum
integrity, P4 saves/outputs and P5 broader release validation remain open.

The Tools `blit.py inspect`/`validate` commands inspect lengths, pointers,
relocations, metadata, sprite streams, checksum and a requested install offset
without flashing. A successful host report is not proof of peripheral timing,
cache/DMA behavior, or every game's later-level runtime budget.
