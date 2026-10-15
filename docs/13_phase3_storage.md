# P3 installation and asset-cache integrity

15 October 2026. Implementation, strict host/ARM checks, device acceptance and
final SD cleanup are complete. This phase preserves the existing QSPI regions:

| Region | Offset | Capacity |
|---|---:|---:|
| App code | 0 | 8 MiB |
| Doom WAD | 8 MiB | 8 MiB |
| Prince blob | 16 MiB | 16 MiB |

## Package installation

The launcher performs read-only package preflight before preparing game assets,
so an invalid package cannot cause an asset erase. The installer repeats that
validation immediately before writing. In addition to P2 relocation/header/range
checks, it requires an exact-length BLITMETA trailer and its CRC32 over the
unrelocated game image. Missing, corrupt, or legacy metadata-only checksums fail
before erasure. Rebuild old packages with the current Tools; no unsafe legacy
fallback is used by firmware. The host inspector still identifies old formats
with warnings for diagnostic purposes, so a legacy host warning must not be
treated as P3 installation acceptance.

Installation uses the existing 4 KiB heap buffer and 64-entry relocation window.
It recalculates source and relocation-table CRCs during the copy to detect a
changed source, then verifies the entire relocated image through indirect QSPI
readback. The first four bytes remain erased during copying. Only after readback
and source-handle close succeed does the installer program the `BLIT` magic and
read it back. An interrupted new install therefore lacks a launchable header.
This is safe retry/invalidation, not a multi-slot rollback of the previous app.
The launcher also bounds installed header/callback addresses and handles mapping
failures. It invalidates only QSPI data-cache lines, preserving dirty RAM.

## Shared asset cache

Launcher Doom/Prince preparation and the cache API now use one implementation.
Only the two asset-region starts are accepted; zero, oversized, overlapping and
arbitrary-offset writes fail. Filename matching is exact and case-insensitive.
An asset preparation failure stops game launch with an error overlay.

Each operation reads the full SD source before erasing. Validity records are
board-owned SD files `/settings/qspi08.dat` and `/settings/qspi16.dat`. Their
20-byte little-endian layout is magic/version `0x33484351` (QCH3), offset, file
size, full-file CRC32, and CRC32 of the preceding 16 bytes. Missing, malformed,
old-version or mismatched records force a safe recache. No partition space or
asset payload layout changes are needed.

Even a matching record requires full flash CRC verification before a cache hit.
The record is removed before any erase; failures to invalidate it abort the
operation. Copying checks exact reads and every erase/program result, recomputes
the source CRC, and verifies full flash readback. Only then, after the source
closes successfully, is a new record written, closed and reread. Interrupted or
failed writes leave no usable new record; retry refreshes the cache. CRC32 is an
integrity check, not an authenticity signature. FAT metadata is not universally
power-loss atomic; records are always checked against actual flash contents.

Flash mutation is restricted to the firmware's idle/launcher context. Active
games, interrupt handlers, reentrant calls and registered audio callbacks are
rejected. Thus a standalone XIP app cannot disable mapping underneath its own
code or callback: prepare assets in the launcher before launch. The original API
table layout and zero/nonzero return convention are preserved. Prior mapping
state is restored on completed/error paths when the hardware permits it.

## QSPI driver

Erase/program commands, write-enable/status polling, indirect reads, mapping and
abort/reinitialization now propagate errors to callers. Program operations stop
on the first failed page instead of allowing a later success to hide it. Chunks
respect the remaining bytes of a 256-byte page even at an unaligned offset.
Driver reads/writes and sector erases validate device bounds/alignment. The
boot-only bulk-erase helper is outside the install/cache path.

## Evidence and remaining device gate

Fresh firmware/template builds and all 52 strict tests passed, with no expected
failures or skips. The two linker-overflow and unsupported-relocation fixtures
also passed their intended rejection checks. Report:
`.audit-20261015/p3-release/20261015T045133109313Z/verification.json`.

Production ARM installer/cache fixtures exercise large relocation tables,
read-only validation, corrupt/missing checksums, short/error reads, allocation,
erase/program/readback/close/marker failures, withheld magic, retry recovery,
unchanged cache hits, changed bytes after unchanged headers, changed sizes,
corrupt flash/legacy records, multi-sector copies and short final chunks.
The production context guard is executed separately. The real driver is compiled
with its actual HAL headers and simulated HAL responses to verify page boundaries,
range checks and command/transfer/poll/read/map error propagation.

The memory diagnostic was rebuilt with a current image checksum. Host validation
accepts it and rejects a deliberately corrupted playground package
(`.audit-20261015/p3-consumers/p3_bad_crc.blit`).

The planned hardware gate was: reject that package without leaving the launcher;
install the diagnostic; first and repeat Doom/Prince launches with verified cache
records; changes beyond an unchanged header; controlled I/O/interruption recovery.
Physical SD removal/power-loss behavior must not be inferred from simulated
failures. Keep those tests visibly pending until measured.

## Device deployment and initial rejection check

P3 standard firmware was flashed with successful verification, SHA-256
`6751EB5732E87FB04D1039BED0E52C0AD65CF5F7172545808F7897259FD4994A`.
Before deployment, all SD `/games` files and `/settings` were backed up in
workspace `.audit-20261015/device-p3/`, with SHA-256 manifests. The saved joystick
calibration was preserved. The rebuilt `p1_memory.blit` and intentional
`p3_bad_crc.blit` fixture were copied with matching hashes (`deployment.json`).

CDC confirmed the board calibration loaded, followed by selecting the bad
package and reporting an image checksum mismatch/installation failure. SWD then
showed the launcher still active and CFSR/HFSR zero. Evidence:
`corrupt-package-serial.log` and `launcher-state.log` in that audit directory.
The user confirmed the visible rejection-screen check. The rebuilt memory
diagnostic subsequently passed: user confirmation plus SWD mask `0x7F`, frame
count 1015, active app header at `0x90000000`, and zero CFSR/HFSR. Evidence:
`diagnostic-pass-state.log`. The earlier reported failure was not reproduced;
the captured attempts at that point still selected the intentional corrupt
fixture, and selecting the diagnostic produced PASS.
Cache/recovery checks continued as recorded below.
These observations are not a power-loss recovery test.

The first Doom launch refreshed and verified its 4196020-byte WAD at offset
`0x00800000`, CRC32 `162B696A`, then installed the 475404-byte game image with
2500 relocations. The cache refresh/verification took about 13.6 seconds after
source preflight. The user reported the game running; SWD showed active Doom
callbacks, gameplay counters, neutral released input and zero CFSR/HFSR.
Evidence: `doom-first-cache-serial.log` and `doom-first-gameplay-state.log`.
The remaining checks continued below.

The second Doom launch reported `Verified cache hit` for all 4196020 bytes;
source/flash verification took about 2.6 seconds after package preflight, with
no cache-refresh log. The user confirmed movement, firing and sound all work.
SWD again showed active gameplay, neutral released input and zero CFSR/HFSR.
Evidence: `doom-repeat-cache-serial.log` and `doom-repeat-gameplay-state.log`.
Doom first/repeat launch acceptance is complete; Prince/recovery results follow.

Prince's first launch refreshed and verified its 5094773-byte blob at
`0x01000000`, CRC32 `3AB7B279`, in about 15.8 seconds after source preflight.
The repeat launch reported a full verified cache hit in about 2.9 seconds after
package preflight. The user confirmed intro music and gameplay/movement on both
launches. SWD showed the correct D2 zone base `0x3000C000`, released input zero
and zero CFSR/HFSR. The observed repeat-session allocation peak was 510792 bytes
of 527360; this is not a later-level budget guarantee. Evidence:
`prince-first-cache-serial.log`, `prince-repeat-cache-serial.log`, and the matching
`prince-*-gameplay-state.log` files.

## Controlled recovery on real hardware

The opt-in `BLIT_STORAGE_SELF_TEST=ON` build runs
`src/test/hw/test_storage.c` before the launcher. It uses the spare app cache at
6 MiB and a generated 256-byte SD fixture in Doom's asset region, then restores
the real SD WAD cache. Prerequisites are the deployed valid diagnostic, corrupt
package fixture, a real WAD and no existing `/settings/p3_20261015.tmp`. It never
modifies the source WAD or Prince blob. Fault hooks and erase counters are absent
from normal builds. Always restore standard firmware afterward: the test build
otherwise repeats its destructive cache exercise on every boot.

All nine real-device checks passed (`1FF`): corrupt preflight without erase;
partial app copy at 6 MiB with erased magic; successful retry/commit; first
fixture cache; verified hit without erase; a byte-128 change with identical first
12 bytes causing refresh; interrupted copy with no validity record; successful
retry; and restoration of the full real Doom WAD (CRC `162B696A`). SWD confirmed
mask `1FF`, 71 erase calls, launcher active and zero CFSR/HFSR. The fixture was
removed successfully. Evidence: `hardware-selftest-serial.log` and
`hardware-selftest-state.log` under `.audit-20261015/device-p3/`.

Standard firmware was restored with successful flash verification. A fresh
standard build after adding the opt-in hooks passes all 52 strict tests and has
the identical `6751EB57...FD4994A` binary hash quoted above. Report:
`.audit-20261015/p3-selftest-final/20261015T050724137891Z/verification.json`.
These are controlled copy aborts on actual hardware, not physical power cuts.
The user subsequently confirmed physical SD removal while the launcher was idle
caused launch rejection, and reinsertion allowed recovery. The later SWD check
found the device back in the launcher with zero CFSR/HFSR; QSPI was unmapped, so
that check does not establish a running Doom instance. The serial capture ended
before the physical action and a later capture was empty; physical rejection and
recovery acceptance therefore relies on the user's confirmation. Evidence for
the later state: `sd-recovery-current-state.log`. Physical power interruption
during erase/program has not been tested.

## Final cleanup and handoff

The SD card was identified again by device serial before cleanup. Both 20-byte
cache records have valid record CRCs and match the complete SD assets: Doom
4196020 bytes / `162B696A`, Prince 5094773 bytes / `3AB7B279`. The Prince blob's
SHA-256 remains `4B246E37E96D4D85F1361701607E106162CCEF4885DE9410FDF127E1364ABE3C`.
The joystick calibration is byte-identical to its pre-P3 backup. Settings were
backed up again, and `/settings/p3_20261015.tmp` is absent. The intentionally
corrupt `/games/p3_bad_crc.blit` was hash-identified and removed; normal game
packages and screenshots remain. Evidence:
`.audit-20261015/device-p3/final-sd-verification.json` and `settings-after/`.

The SD volume was safely ejected and the handheld reset into standard P3
firmware. P3 core acceptance is complete; P4 API/save/output work is next.
Physical power-cut testing and later-level/long-session game budgets remain
explicit limitations, not results inferred from the controlled recovery checks.
