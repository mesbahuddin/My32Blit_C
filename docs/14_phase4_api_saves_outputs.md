# P4 API, saves and hardware outputs

15 October 2026. Implementation, all 66 strict host/ARM checks and the core device
acceptance checks pass. Changes are paired with the Tools verifier and playground.

## Shared ABI and compatibility

`engine/api_abi.h` is the single firmware/standalone definition. The legacy
156-byte table prefix and 96-byte mutable-data layout retain their offsets;
32-bit compile-time assertions check them. The table remains at `0x0000F800`,
data at `0x0000F900`. Firmware advertises table version 1.1 and appends an
extension magic, table size, capabilities and service pointers. Total table
size is 192 bytes, below the data address. Game headers continue to declare the
minimum core API 1.0.

New bridges inspect appended fields only after version/magic/size checks. Saves
and outputs additionally require their capability bits and function pointers.
The historical custom cache/flip/watchdog/log/input/menu/PCM services now also
require the recognized extension before a new bridge reads their pointers.
Thus basic core operation can initialize against an old 1.0 table, while new
optional services fail safely; full current functionality needs P4 firmware.
Existing binaries retain the old table prefix and keep their embedded bridge
behavior. Rebuild an app to gain the new save/output behavior. Old bridges that
write a generic `save.dat` are not silently reinterpreted or migrated.

The proxy now honors a false app-init return and resets to the launcher. New
bridge tick results requesting exit reach the firmware exit callback. Normal
app switch, explicit API exit, system-menu exit and HOME exit close pooled file
handles, stop audio callbacks/PCM, neutralize outputs, and reset save context.
User audio volume is preserved. Fault resets do not attempt filesystem cleanup.

## Save identity and slots

Call `blit_set_save_identity("stable_game_id")` at the beginning of `init`, before
any save/load/remove. IDs are 1-48 ASCII letters/digits/underscore/hyphen,
canonicalized to lowercase. Once a save operation uses the context, changing its
identity fails; rebinding the same canonical identity is allowed. The launcher
provides a fallback `legacy_` key from CRC32 plus FNV-1a of the normalized SD
source path. That fallback survives rebuilds but moving/renaming the package
changes it; an explicit stable ID is preferred. A direct flash launch without a
source identity cannot save until a valid context exists. These are namespace
separation rules, not a sandbox against apps using the generic file API.

`blit_get_save_path` returns the current save directory. Firmware services store
slots at `/save/<id>/slot0.bsv` through `slot9.bsv`, with `default.bsv` for -1.
Other slot numbers fail. Each payload is bounded to 65536 bytes and requires an
exact expected length when loading. No global or old raw save is imported.

The 20-byte little-endian envelope is magic `0x31565342` (BSV1), uint16 version 1,
int16 slot, uint32 payload length, payload CRC32 and CRC32 of the first 16 header
bytes. Staged `.tmp` writes are closed and fully verified before rotation.
A verified old primary becomes `.bak`; an invalid primary never overwrites a
valid backup. A missing/invalid primary loads a valid matching backup. Removal
deletes primary, stage and backup so an old save cannot reappear after success.
CRC/format failures are rejected before copying into the caller's buffer. A
later I/O failure during the final copy can partially change that buffer, so
callers must use data only on success. FAT rename/write operations are not a
universal guarantee of power-loss atomicity.

## Files and outputs

APPEND takes precedence over truncating WRITE. A pooled append handle always
writes at the actual end, even when passed a stale explicit offset. Successful
writes refresh `file.size`; checked close reports FatFS errors. The original
void close remains available. The API reports actual mounted-storage status.

App vibration/LED/backlight variables retain app ownership across input sync.
The bridge publishes output requests after init/update and before blocking-app
input polling/display flips. Firmware applies them immediately, allowing apps
whose init owns their main loop to update hardware. Finite unit values are
clamped; nonfinite vibration/backlight fall back to 0/1 and report failure.
User-menu brightness limits app brightness. Opening the system menu suspends
rumble and uses the user's full brightness setting; exit/reset neutralizes app
outputs. The legacy mutable data stays a compatible input/status prefix.

## Playground and verification

The playground registers `my32blit_playground`. Its save tab supports slots 0/1:
UP/DOWN changes the value, B saves, A loads, X switches slots, Y appends and reads
the session log. The sensor tab uses X to toggle backlight; particle bursts
demonstrate LED/vibration. File/output status text reflects the supported flow.

Fresh firmware/template builds and 66 strict tests passed, with no skips or
expected failures. Negative overflow/unsupported-relocation fixtures were also
rejected as intended. Report:
`.audit-20261015/p4-release/20261015T125731685284Z/verification.json`.
Production ARM tests include two identities/two slots/default/relaunch,
identity locking and legacy isolation, corruption/truncation/CRC/length errors,
backup recovery, failed staging/rename/close and mid-payload writes, append with
stale offsets, pooled-handle cleanup, safe old-table/optional-tail handling,
output ownership, tick exit and audio callback/PCM cleanup.

Configure the boilerplate with `BLIT_BUILD_P4_DIAGNOSTIC=ON` for `p4_a.blit` and
`p4_b.blit`. They use distinct stable IDs, independently increment visits in two
slots and verify two append writes. Expected mask is 0F; `Previous slots=03` on a
repeat launch establishes both records loaded. A cycles LED, B pulses vibration,
X changes brightness, Y neutralizes outputs. Built artifacts are in workspace
`.audit-20261015/p4-device-apps/`.

## Device acceptance

The standard P4 firmware was flashed and verified with SHA256
`63ADA0B5E2CB4FA54C211D8F95D92AA8D3397828914DBE42E81F0AF1A1D67BB8`.
The live API advertised magic `31495041`, 192 bytes and capabilities 3.
Firmware implementation: SDK `26b69df`; paired Tools `97a404f` and Boilerplate
`13344c5`. Hardware evidence is under workspace `.audit-20261015/device-p4/`.

- A first launch: PASS/0F, previous 00, visits 1/1. B first launch: the same
  independent values. Returning to A: PASS/0F, previous 03, visits 2/2.
  SWD verified the counters and identified the mapped A/B packages.
- The user confirmed LED cycling, short vibration, half/full brightness and
  output reset. Exiting with LED on and dimming active restored neutral outputs.
- SD inspection validated every diagnostic envelope/header/payload CRC and
  distinct identity/slot tags. Append logs contained two A batches and one B
  batch, each exactly `A\nB\n`, before the recovery test.
- After backing up both namespaces, one payload byte in A's slot-0 primary was
  flipped while its valid backup was preserved. Relaunch returned PASS/0F,
  previous 03, visits 2/3: slot 0 recovered backup visit 1 and incremented it,
  while slot 1 advanced normally. SWD confirmed those values. Final SD inspection
  verified repaired primary/backup CRCs and three A append batches.
- Existing Doom and Prince packages were tested without rebuilding them. The
  user confirmed Doom movement/release, firing and sound, plus Prince intro
  music and gameplay/release. Doom's game counter advanced; Prince's released
  buttons/joystick were neutral and its observed peak was 510792 bytes. Fault
  registers CFSR/HFSR were zero during the diagnostic and game checks.
- All 11 final file comparisons passed: calibration/cache records, the existing
  calibration and global legacy saves, Doom/Prince packages and all four P4
  deployments. Repaired diagnostic saves were archived and the SD safely ejected.

This is a bounded acceptance run, not full-game coverage or a power-loss test.
The dedicated A/B apps exercised the new save/output contracts on hardware;
the rebuilt playground was deployed but its updated UI was not separately
walked through in this run. P5 retains broader consumer/build/manual validation.
