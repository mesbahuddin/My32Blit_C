# P5 build consistency and local release validation

15 October 2026. Status: P5 core implementation, host/build gate and device acceptance complete. All changes remain on `codex/32blit-hardening`. Nothing has been pushed or published.

## Implementation combination

These are independent repositories. Use matching commits rather than assuming a shared branch name synchronizes them.

| Repository | Implementation commit | Change |
|---|---|---|
| SDK | `705e4bc`, `7f289e0` | One asset helper; explicit package outputs; configurable Python/binutils; linker dependencies; CTest preset; shared standalone callback declarations |
| Tools | `0b27bc3`, `c806215`, `52447bf` | Dependency manifests, recursive glob add/remove tracking including zero levels, incremental tests, consumer verifier, pinned runtime requirements, manual Windows CI; negative callback compiler regression |
| Boilerplate | `ab06e38`, `19dac44` | Standalone build preset; corrected Y log-button hints |
| Doom consumer | `2c8c50a` (baseline `4ecef73`) | Match callback signatures and explicitly return continue status |
| Prince consumer | `78d845c` (after `35f04bc`) | Match init/update signatures and explicitly return continue status |

The documentation commits following these implementations restore source-checked manuals and record acceptance. Runtime behavior derives from this implementation combination. Device testing required the scoped Doom/Prince callback compatibility fixes below. Doom now also uses its own `codex/32blit-hardening` branch; existing untracked configuration files were preserved.

## Host evidence

- Final strict gate after the callback fix: **70 tests passed**, zero skipped/expected failures. Report: workspace `.audit-20261015/p5-callback-release/20261015T142457474895Z/verification.json`. Fresh firmware/template builds and intentional overflow/unsupported-relocation rejections are included. The earlier 69-test CTest preset run passed in 52.73 seconds; it preceded the new callback regression.
- Both SDK configure/build/test presets and Boilerplate configure/build preset were executed successfully on the verified Windows environment.
- The maintained `verify_consumers.py` built **all 33 examples plus Doom and Prince**, producing **35 packages** and **105 valid offset checks** (0, 64 and 128 KiB). Report: workspace `.audit-20261015/p5-callback-consumers/consumers.json`; per-project logs are alongside it.
- Actual CMake/Ninja incremental fixtures verify edits to images, palettes, manifests and formatter code; recursive glob additions/removals at zero/nested levels; metadata-only package updates; missing output regeneration; paths with spaces; and a stable no-op build. Metadata/icon/splash edits leave ELF/BIN/assets unchanged.
- No dependency versions were upgraded. Runtime requirements now pin the already verified versions; the full verification set additionally includes Unicorn.
- Existing consumer/compiler warnings remain visible in logs, notably signedness, format specifiers and unused parameters. This is not a warning-free certification or a general game-port cleanup.

The firmware BIN SHA256 is `63ADA0B5E2CB4FA54C211D8F95D92AA8D3397828914DBE42E81F0AF1A1D67BB8`, identical to the already flashed/readback-verified P4 standard firmware. P5 did not reflash the device. Tools/standalone changes produce newly built consumer packages.

The manual CI workflow is limited to a provisioned self-hosted Windows `32blit` runner. It is prepared for review but **has not been dispatched**; no new OS/hosted-runner support is claimed. The documented local preset/strict runs are the current verification evidence.

## Audit closure matrix

| Original finding | Disposition and evidence |
|---|---|
| 1 firmware heap overlap | P1 explicit heap ownership/bounds, fresh ELF/map and compiled boundary tests |
| 2 template heap overrun | P1 bounded `_sbrk`, overflow/shrink tests and linker ownership checks |
| 3 sprite encoding mismatch | P2 RW/PK/RL writer/length-aware loader round trips, bounds/allocation tests and device sprite smoke |
| 4 unsafe installer input/write handling | P3 preflight/partition/copy/relocation checks; failure fixtures and controlled device abort/recovery |
| 5 stale asset cache | P3 full source length/CRC identity and verified commit records; first/repeat game launches |
| 6 shared standalone saves | P4 stable per-app/per-slot save envelopes; paired A/B device isolation and damaged-primary backup recovery |
| 7 append truncation | P4 append precedence/EOF enforcement; host round trip and device repeated append logs |
| 8 custom sections uninitialized | P1 initialized/BSS custom sections and production startup dirty-memory relaunch checks |
| 9 standalone outputs disconnected | P4 negotiated publication/cleanup; device LED/rumble/brightness and exit behavior |
| 10 incomplete relocation packaging | P2 full load-image relocation mapping, RAM-reference exclusions/rejection fixtures; device execution at nonzero offsets |
| 11 missing incremental dependencies | P5 unified helper, direct inputs/scripts/glob membership/package outputs; actual incremental regression |
| 12 asset module import failure | P2 duplicate entry/stray statement removed; maintained import regression |

The matrix closes the twelve targeted findings; it is not an exhaustive review of HAL/vendor code or every SDK function.

## Callback compatibility defect found on device

The first rebuilt Doom package returned to the launcher on both attempts. The prior device smoke used an older embedded bridge. Its rebuilt `void update(uint32_t)` supplied no integer result to the current bridge, which honors nonzero results as exit requests. Disassembly confirmed an early return leaving the incoming nonzero tick time in r0. Current fault registers were clear; this was an exit/reset path rather than evidence of a hard fault.

Doom and Prince now use `void init(uint32_t)` and `int update(uint32_t)` with explicit zero continue returns. `engine/app_callbacks.h`, included by standalone `engine.h` and the bridge, makes conflicting legacy signatures a compile error. A new compiler regression accepts the valid definition and rejects void update/wrong init definitions. The actual bridge's zero/nonzero exit behavior remains covered by ARM tests. All 33 examples already used compatible callbacks and rebuilt successfully.

The corrected packages passed host validation, were copied/readback-verified on SD, and the user tested both Doom and Prince successfully. The device was already back in the launcher for the subsequent SWD check; its fault registers were clear. No live P5 game-counter/allocator-peak observation is claimed. Failure screen/readings and USB capture are preserved in `.audit-20261015/device-p5/doom-failure-*` and `doom-retry-cdc.log`.

## P5 device acceptance

Before deployment, 21 SD files were copied and hash-verified under workspace `.audit-20261015/device-p5/before/`, covering packages, saves, calibration/settings and root logs/data. Only `my_game.blit`, `doom.blit` and `pop.blit` were replaced, then read back byte-for-byte. Existing P1/P4 diagnostics remain available. Initial deployment hashes are in `device-p5/deployment.json`; the corrected Doom/Prince hashes are in `device-p5/callback-deployment.json`.

| Check | Result |
|---|---|
| Playground tabs/resolution, synth audio, particle LED/rumble and brightness | User completed; no issue reported; SWD neutral controls and clear fault registers |
| Playground independent slot values, append log, exit cleanup and relaunch | User checked save/load/relaunch and exit cleanup; final SD records are slot 0 = 1100 and slot 1 = 1200. Saving slot 0 left slot 1 byte-for-byte unchanged. Appended log preserves original content |
| Rebuilt Doom gameplay smoke | Initial callback mismatch fixed; corrected package runs without issues per user report |
| Rebuilt Prince gameplay smoke | Corrected package runs without issues per user report; P5 allocator peak not sampled |
| Final save CRCs, append contents, package/settings preservation | All 10 primary/backup save records have valid header/payload CRCs; all 22 integrity checks match; original 37 log bytes preserved with 106 bytes appended |

Final evidence is in workspace `.audit-20261015/device-p5/final-sd-after-slot0-check.json`, with a copied SD snapshot in `final-sd-after-slot0/`. The 22 matching comparisons cover preserved legacy saves, P4 diagnostics/logs, calibration/settings, the three deployed packages, Doom WAD and Prince blob. No test corruption remains. The existing P1/P4 diagnostic packages were retained.

The save walkthrough initially produced equal values in both slots. A framebuffer capture showed slot 0/value 1200 while the user reported reloading slot 1; raw AXI variable snapshots were inconsistent with the display and were not used as final numeric evidence. The final controlled action changed only slot 0 to 1100. Direct SD inspection then verified distinct values, all CRCs, and the unchanged complete slot-1 record, resolving the remaining isolation gate without inferring correctness from the earlier ambiguous screen reports.

Corrected deployed packages:

| Package | Bytes | SHA256 |
|---|---|---|
| `my_game.blit` | 60452 | `8BA672CCB9D271EAB3FB7AD83B586AFCE3A7AFE7253429C8E387C254320B8D29` |
| `doom.blit` | 499257 | `39F4251CC8DF3D18CC8C0436DAFCE088A3D33E9627A1AC88E2FB9D8F10321D13` |
| `pop.blit` | 479097 | `16183E53E0841006E72C40BA7D219FBC0B0E6590932DA6AA40AF59C849CF96ED` |

The SD is safely ejected after acceptance. The unchanged standard P4/P5 firmware remains installed. This is a local accepted implementation combination; CI dispatch and publishing have not occurred.

## Limits and follow-up proposals

The 33 examples have build/package coverage, not individual hardware acceptance. Prior P3 partial-copy tests were controlled aborts, not physical power interruption. FAT save staging/backup recovery is not a power-loss atomicity guarantee. Doom/Prince smoke tests do not establish full-game coverage; Prince's measured pool headroom remains limited.

The app linker currently emits `.itcm*` code in QSPI and leaves the ITCM copy range empty; annotations alone do not prove ITCM execution. Re-enabling RAM-resident code needs separate startup/relocation validation. The optional-feature backlog in the hardening plan remains proposed, not implemented by P5.

With the core gate complete, useful next features are a minimal game generator, memory/audio diagnostics, asset budget reporting and clearer installer progress. Select them separately; this phase prepares a local release for review and does not publish it.
