# Board joystick center and analog drift

15 October 2026. During P2 Doom gameplay, the user reported continuous rightward
movement with all controls released. Live SWD showed physical/debounced button
states and independent stick-to-D-pad state all zero. Firmware and Doom analog X
were `0x3EB0E71C` (about +0.3455); Doom's `joyxmove` was 11321. Doom forwards the
analog value directly to its turning command. This is distinct from the physical
D-pad hysteresis latch fixed in P1. CFSR/HFSR were zero.

Evidence: workspace `.audit-20261015/device-p2/doom-idle-input.log`.

## Firmware behavior

Calibration now belongs to the board, using `/settings/joystick.cal`, rather
than a game's save slot. It loads once after SD initialization. This removes
the old per-frame loader that compared `blit_load_data`'s boolean result with
24 and therefore never accepted any calibration. Old game save files are
neither imported nor modified. The legacy standalone calibration diagnostic
still writes its old app-local format; use the new system-menu control instead.

The 28-byte little-endian V3 record contains magic `0xCA1B0003`, four uint16
axis limits, two uint16 centers, float EMA alpha, a coupling byte, three zero
reserved bytes, and CRC32 of the preceding 24 bytes. Loading requires exact
length, valid CRC, ordered ranges, finite alpha in [0.01, 1], and known flags.
An invalid/missing primary falls back to a valid `joystick.bak`, then defaults.
Writes close and validate `joystick.tmp` before replacing the primary and keep
the previous valid primary as backup. Errors report failure. FAT operations
do not guarantee power-loss atomicity; broader storage recovery belongs to P3.

The existing 1.5 sensitivity scaling is followed by a continuous per-axis 0.15
deadzone, rescaled to preserve full output. The independent digital hysteresis
state remains separate from physical buttons. Firmware publishes this corrected
analog input to existing game binaries, so Doom does not require a code change.

## Capture the resting center

1. In the launcher, tap HOME briefly to open System Menu. Holding HOME resets
   to the launcher, so release it promptly.
2. Press UP once from Volume to select Stick Center, then A to open its page.
3. Release the stick fully, then press A again. The page reports save success
   or failure and shows current X/Y percentages.
4. Press B twice to return to the launcher, then launch a game.

Capture averages 32 raw samples over about 64 ms. It rejects excessive sample
spread or a center within 4096 counts of an axis limit. It never automatically
learns a center at boot, when the user might be holding the stick. Saving applies
the new center immediately and clears the synthetic D-pad state. The Joy/DPAD
Link setting uses the same board record and reverts its UI state on save failure.

## Verification

Fresh firmware/template builds and all 39 strict tests passed. New production
ARM helper checks reject corrupted bytes/CRC, invalid ranges, nonfinite or
out-of-range filtering, unknown flags/reserved data, and old magic. Axis checks
cover a displaced center, a quiet neighborhood, monotonic response and both
full-scale endpoints. Existing digital press/release regressions still pass.
Report: `.audit-20261015/stick-calibration/20261015T043057599001Z/verification.json`.
After shortening UI labels, the firmware was incrementally rebuilt and flashed
with successful download verification. SHA-256:
`067FC4B43489C959D565D191DF7B8964618F76C523C39CD3AC16E6F51BA6B292`.

The device's Stick Center page reported Saved. Live SWD confirmed a V3 record
with center X=40291, Y=34748 and CRC `0x7BBE34B0`, both published analog axes
zero with all buttons released, and zero CFSR/HFSR. The captured page also shows
X:0%, Y:0%. Evidence: `device-p2/stick-center-initial-state.log` and
`stick-center-ui.png` under `.audit-20261015/`.
The user confirmed Doom's unwanted movement was fixed after testing joystick
and physical D-pad movement/release. Follow-up SWD showed all released buttons
and both axes zero, Doom's joystick commands zero, active gameplay counters,
the saved calibration still applied, and zero CFSR/HFSR. Evidence:
`.audit-20261015/device-p2/doom-calibration-confirmed.log`.
After exit/reset, CDC logged `Loaded board stick center 40291,34748` before
launching Prince. The new Prince image installed with 2564 streamed relocations.
SWD confirmed the same calibration/CRC, zero released analog/button values and
zero CFSR/HFSR while Prince was active. Persistence across reset is verified.
Evidence: `device-p2/prince-calibration-reboot-serial.log` and
`device-p2/prince-calibration-state.log` under `.audit-20261015/`.
The user confirmed rebuilt Prince intro music, gameplay and LEFT/RIGHT release
all work. Final SWD showed the same persisted calibration, released input zero,
active Prince header and zero CFSR/HFSR. Its five zone bases included the correct
D2 base `0x3000C000`; the observed allocator peak was 505396 bytes. This short
session does not establish later-level or long-session memory bounds. Evidence:
`.audit-20261015/device-p2/prince-gameplay-confirmed.log`.
