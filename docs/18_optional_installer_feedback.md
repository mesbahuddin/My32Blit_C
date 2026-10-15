# Optional installer progress and failure screens

15 October 2026. Implemented, host accepted and device accepted on
`codex/32blit-hardening`.

## User behavior

Selecting a game immediately shows its filename and the current operation:
installing the game package or preparing game data. The progress bar and
percentage apply to the **current stage**, restarting at each stage. They are
not an overall percentage or a time estimate.

- Package: opening SD file, checking relocations, verifying SD data, erasing,
  writing, verifying flash, committing, ready. Read-only launcher preflight
  precedes asset work; installation verifies the package again afterward.
- Game data: opening SD file, verifying SD data, checking an existing cache
  when its record matches, or erasing/writing/verifying/committing a refresh.
  A checked cache hit proceeds directly to ready without erase/write.
- Relocation progress counts entries. SD/write/readback progress counts bytes.
  Erase progress counts full sector bytes, including the final rounded sector.
  Open has no known total; commit/ready are single operations.

Progress redraws are throttled to 100 ms within a stage; stage changes and
completion are drawn immediately. Progress runs synchronously in foreground
storage loops, using resident text/graphics and the framebuffer. The observer
does not allocate memory, access files or QSPI, log each chunk, or pump input.
The watchdog is serviced around progress/display work. The display flip retains
its existing bounded timeout. USB storage switching is disabled during the
operation and restored on error or before handing off to the game. There is no
cancel action during flash writes.

On failure the launcher shows a persistent screen with filename, operation,
failed stage, cause and recovery hint. B returns to the launcher. A does not
silently retry or dismiss the error. Causes distinguish SD open/read/seek/close,
format/API/partition/relocation checks, memory allocation, source CRC, source
changes during copy, erase/write/readback, mapping and cache-record failure.
Missing game data is reported separately from an unavailable SD file. The first
failure is preserved if cleanup subsequently fails.

If any erase was attempted in that operation, the screen says flash may be
partial and asks for a retry. Otherwise it reports no erase started. This refers
to the displayed operation, not earlier successful cache/package operations.

## Safety contract

The storage guard, partition boundaries, streamed 4 KiB buffer and relocation
window, full source/cache CRC checks, readback checks and mapping restoration
remain in effect. The app magic is still committed only after readback and
successful source closes. Cache records are still invalidated before erase and
verified after writing. No unchanged-app shortcut, flash partition change,
package/ABI change or automatic reset on failure is added.

`flash_status.h` is a resident internal interface, not part of the app API table.
Its observer is synchronous and must not allocate, call storage, execute QSPI
code or start another operation. Stage totals and errors can be observed by the
ARM fixture without depending on the graphical presentation.

## Acceptance

The 21 installer/cache ARM tests pass. Five added tests cover stage
ordering/bounds, specific error
causes and first-error retention, checksum rejection without erase and retry,
cache-hit versus refresh stages, and cache write/record failures.

The final strict gate passes **90 tests**, with zero skips/expected failures.
Report: workspace `.audit-20261015/optional-installer-release/20261015T171653036265Z/verification.json`.
The final firmware also uses 88,824 flash bytes and retains the 19,264-byte
resident heap budget. The app API remains 1.2. This feature changes resident
storage/UI code; existing SD packages are retained for the device smoke checks.

Implementation commits: SDK `f9c3a8d`, Tools `243eb73`.

## Device results

The final firmware was programmed at 0x08000000 and passed readback verification.
SHA256: `56f1583c2c16fa3490a50de28f05dca4c0df0f3f8111229d2d587034efa0430d`.
The SD's 27 tracked files were backed up before copying `install_bad_crc.blit`;
existing game packages were retained.

The persistent failure screen was captured with the correct filename, GAME
PACKAGE operation, VERIFYING SD DATA stage, PACKAGE CHECKSUM MISMATCH cause,
rebuild/recopy hint, NO FLASH ERASE STARTED and B return instruction. The resident
failure status also records checksum rejection with no erase attempt. CFSR and
HFSR were zero.

The user confirmed B recovery and the requested progress/valid-launch check.
The captured P1 Memory Check shows PASS/7F, frame 1,250, neutral buttons/stick and
clear fault registers. The user then tested both Doom and Prince and reported
all OK in response to the progress/gameplay check; post-test CFSR and HFSR were
zero. Moving progress stages are user-observed acceptance rather than a recorded
video, and the game checks are smoke tests rather than extended gameplay.

All **29 final SD hash checks pass**: the 27 tracked files are byte-for-byte
unchanged, and the Doom WAD/Prince blob match their recorded P5 baselines. Saves,
settings/calibration, cache records, existing packages and logs are preserved.
Only the exact deployed checksum-test package was removed after its hash was
matched; absence was verified and the SD safely ejected.

Device reports, screenshots, backups and programmer logs are in workspace
`.audit-20261015/optional-installer-device/`, including `acceptance-progress.json`,
`final-sd-verification.json` and `cleanup.json`. Error injection for flash
write/readback/cache-record failures is covered by ARM fixtures. Extended
power-loss and physical flash-failure tests remain outside this feature's
acceptance; a forced full asset-cache refresh was not added to this device run.
