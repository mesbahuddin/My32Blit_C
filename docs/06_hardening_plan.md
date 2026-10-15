# 32Blit C hardening and improvement plan

Prepared: 12 October 2026. Updated: 15 October 2026. Status: P0 through P5 core acceptance complete. All 70 strict host/ARM checks pass; all 33 examples and Doom/Prince build/package and validate at three offsets. P5 device checks passed, including corrected game callbacks, playground saves/outputs/relaunch and final SD integrity. CI dispatch and broader example/game coverage remain explicitly outside the completed core gate. Optional work has started: the minimal game generator is implemented and the current strict gate passes 82 checks, including generated-project and memory/audio diagnostic validation; the diagnostics device gate is pending.

Scope: My32Blit_C, My32Blit_C_Tools, and My32Blit_C_Boilerplate. The other examples and game ports are compatibility consumers, not primary implementation targets. The starting point is the audit saved at workspace `.audit-20261012/AUDIT.md`.

P1 device-test continuation on 14 October required a targeted Prince allocator
compatibility fix. Its folder had no Git repository: baseline `f75ec18` was
saved before editing, with fixes on its own `codex/32blit-hardening` branch
(`d22ab78`). The port remains a compatibility consumer; its full game working
set still needs hardware validation. An opt-in standalone P1 diagnostic was
added to the boilerplate (`fb807fd`) for launch/relaunch and input checks.

## Branches and saved baseline

These are three independent Git repositories. Each now has an active branch named `codex/32blit-hardening`, created from its former `main` HEAD with existing local work preserved.

| Repository | Baseline commit | What was saved |
|---|---|---|
| My32Blit_C | `1d7c202` | Current tracked firmware/SDK changes and deletions, plus existing project instructions/configuration |
| My32Blit_C_Tools | `db56b91` | Current code baseline plus existing project instructions/configuration |
| My32Blit_C_Boilerplate | `74bf792` | Current code baseline plus existing project instructions/configuration |

Generated `.repowise` and `.gitnexus` databases/indexes were excluded from baseline commits. On 12 October 2026 the user requested their deletion: all six such directories across the workspace were removed, including those in Doom and Examples. Phase 0 adds ignore rules in the three implementation repositories. The audit build outputs are outside the three repositories. No baseline commit was pushed. The deleted SDK manuals were preserved as deletions in the baseline; corrected documentation will be introduced later rather than silently restoring outdated guidance.

All implementation and documentation commits for this plan must stay on these branches. Before editing, confirm the current branch. Keep commits small and organized by the phase identifiers below. Never reset away the baseline or mix unrelated game-port changes into a fix. Record the compatible commit from each repository at release milestones: the same branch name does not automatically synchronize their histories.

## Intended outcome

A firmware/SDK/tools/template combination that builds reproducibly, rejects invalid packages before modifying flash, obeys documented RAM/flash ownership, renders its generated assets correctly, and provides consistent standalone persistence and hardware outputs. Existing working Doom/Prince binaries and workflows must be tested for compatibility before declaring a release ready.

Do correctness work first. Optional product features enter only after the relevant validation gates pass. This plan authorizes planning; it does not indicate that any proposed feature has already been implemented.

## P0 â€” Baseline and repeatable verification

Status: complete. Fresh builds and all 14 checks run, with 10 passing and four expected failures. Strict tools-only mode correctly exits 1. Fresh exports of the three committed repositories reproduce both builds and all checks using the verified Python environment. See [Phase 0 results](08_phase0_results.md).

- Move useful audit checks into maintained tests, avoiding absolute workspace paths.
- Add a single documented command for tool tests and fresh firmware/template builds; capture warnings and errors rather than suppressing them.
- Establish package/asset fixtures for legacy `.blit`, RW/PK/RL sprites, maps, and fonts.
- Ignore generated code-intelligence databases and build outputs while preserving intentional configuration/instruction files.
- Record compiler, CMake, Ninja, Python, and dependency versions actually used. Pin a tested Python environment with a deliberate update policy, rather than upgrading packages blindly.

Gate: a clean checkout with documented prerequisites reproduces the baseline builds and the focused audit failures. Keep tests local/offline when possible. No device flashing is part of this gate.

Workflow: [Phase 0 verification](../../My32Blit_C_Tools/docs/verification.md). Run `verify_workspace.py` using the pinned environment. Reports preserve memory/sprite evidence; runtime allocator/loader tests and all 12 defect closures are later-phase work. P0 also captured PK decompression returning padding bits as extra pixels, to be fixed in P2.

## P1 â€” RAM ownership and startup correctness

Status: core memory/startup, device launch/relaunch and Prince allocator compatibility smoke checks passed. See [Phase 1 memory results](09_phase1_memory.md) and [P2 device results](11_phase2_contracts.md). The latest maintained strict run passes all 82 tests; the earlier expected P2 failures are resolved. Later-level game working-set budgets remain separate compatibility work.

Repositories: SDK and Boilerplate. Audit items: 1, 2, 8.

- Define explicit linker symbols for firmware heap start/end; reserve `.sys_buf`, ADC DMA storage, front/back framebuffers, API table, firmware stack, and application memory separately.
- Bound firmware and template `_sbrk` growth and shrinkage, including overflow handling. Report `ENOMEM` rather than returning pointers outside the heap.
- Avoid making an arbitrary larger heap consume memory reserved for another subsystem. The current 16 KiB heap is insufficient for a relocation table plus a 16 KiB copy buffer; reduce peak allocation or provision a verified separate installer scratch region.
- Stream or bound relocation-table processing where practical. Cap all input-dependent allocations.
- Define initialized and zero-initialized custom sections. Copy/clear HOT_DATA and RAM_D2 sections during startup, with ownership checks against resident firmware regions.
- Add linker assertions and a map/ELF checker for overlaps, capacity limits, alignment, and the app/firmware shared-memory contract.

Gate: meaningful boundary tests for allocation, custom-section initialization, and memory ownership pass. Fresh maps satisfy all assertions. Device launch/relaunch tests show deterministic template state and intact metadata/display/ADC buffers.

## P2 â€” Asset and packaging contracts

Repositories: Tools and SDK. Audit items: 3, 10, 12; incremental asset work from item 11.

- Remove the accidental trailing statement/duplicate entry point in `blit_assets.py` and test module import.
- Align the tool writer and SDK loader around one precise sprite format. Support bounded decoding for PK/RL and direct RW access; define who owns and releases decoded buffers. A compatibility loader can coexist with an added length-aware API for safe parsing.
- Test dimensions, palette sizes, transparency, bit packing, RLE bounds, truncated assets, and allocation failure. Include small/non-byte-aligned pixel counts.
- Preserve compatibility with assets already embedded in existing binaries. If a temporary RW-only path is used, label it as an interim fix rather than full format support.
- Fix relocations across loadable sections, translate VMA/LMA/file offsets consistently, and relocate only values that refer to the app's QSPI image. Cover header pointers, const tables, initialization arrays, and RAM pointers.
- Add host-side `blit inspect` and `blit validate` commands as the first tools feature: display package metadata, lengths, relocation counts, and errors without flashing a device.
- Make generated asset ordering and symbol naming deterministic; reject duplicate symbols and invalid manifests with nonzero exit status and useful file-specific errors.

Gate: tools-to-loader round trips match the original pixels; malformed fixtures fail safely; packaged apps validate at offset zero and at two nonzero offsets. Device validation is required for actual execution at nonzero offsets.

## P3 â€” Installer and QSPI cache integrity

Status: implementation, all 52 strict tests, core device acceptance and final SD cleanup complete. See [P3 storage integrity](13_phase3_storage.md).

Repository: SDK; Tools supplies validation/checksum fixtures. Audit items: 4, 5.

- Preflight every fixed-length read, count, size, relocation entry, alignment, sort order, and destination range before any erase.
- Enforce explicit flash partitions for app code and cached game data. Model the existing 0/8/16 MiB placement as a compatibility constraint, then document the approved capacities; do not let larger apps/WADs/blobs overlap silently.
- Check sector alignment and full erase coverage; handle complete-word relocation patches at copy boundaries safely.
- Propagate read, seek, erase, and program failures. Keep a failed/partial installation invalid and return a visible error.
- Replace first-12-byte freshness checks with file size and full-file checksum/content identity. Use versioned cache records and write the valid marker only after successful verification. Existing records must force one safe recache.
- Centralize duplicated launcher/cache logic. Restrict writes to a safe firmware-controlled context so active XIP code/audio callbacks cannot access flash while memory mapping is disabled.
- Prefer bounded buffers; preserve watchdog servicing and progress feedback during long operations.

Gate: corrupt/truncated packages and invalid flash ranges are rejected without erasure; simulated I/O failures never produce a successful install/cache record; content changes with unchanged headers force recaching. Hardware tests cover first install, repeat install, changed assets, SD removal/read failure, and recovery after a partial write.

## P4 â€” Standalone API, saves, and output behavior

Status: implementation, all 66 strict tests and core device acceptance pass. Paired A/B diagnostics verified isolated slots/relaunch, hardware outputs/exit cleanup and damaged-primary backup recovery; existing Doom/Prince smoke checks passed. The updated playground UI walkthrough and broader release validation remain in P5. See [P4 API/save/output contracts](14_phase4_api_saves_outputs.md).

Repositories: SDK and Boilerplate; Tools may supply stable metadata identity. Audit items: 6, 7, 9.

- Define the API table/data structures in a shared header, with layout assertions and version/capability checks. Preserve existing prefix layouts; appended fields must be guarded by negotiated support.
- Provide firmware-mediated, per-game, per-slot saves. Establish stable identity for new apps and a documented fallback for legacy apps. Do not automatically assign the ambiguous global `save.dat` to an arbitrary game.
- Add save envelopes with version, length, and checksum; stage writes and retain a previous valid copy when appropriate. Decide recovery behavior explicitly because FAT operations are not universally power-loss atomic.
- Make APPEND take precedence over truncating WRITE and test an existing log across multiple writes.
- Publish app vibration, LED, and backlight requests to firmware; separate input ownership from output requests so input polling does not discard app output state.
- Check lifecycle conventions, init failure, exit behavior, audio reset, file-handle lifetime, and output cleanup across launch/exit. Fix demonstrated mismatches; avoid changing callbacks broadly without compatibility evidence.
- Update the playground to demonstrate actual supported behavior, including save slots and hardware outputs.

Gate: two games and two save slots retain independent data; incomplete/corrupt saves fail or recover cleanly; two log writes both remain present; LED/vibration/backlight requests work on hardware and reset safely on exit. Existing binaries retain their supported API behavior.

## P5 â€” Build consistency, docs, and release validation

Status: core implementation and acceptance complete. Build integration, manuals, presets and all 70 strict checks pass. All 33 examples and both games build/package and validate at three offsets. Corrected Doom/Prince device smoke and playground save/output/relaunch/final-integrity checks pass; see [P5 release validation](15_phase5_release.md). CI is prepared for a verified Windows runner but has not been dispatched.

Repositories: all three. Audit item: 11; closes validation for all items.

- Keep one dependency-aware `blit_assets_yaml` implementation. Track all referenced images/maps/fonts/palettes, compiler scripts, and manifest changes, including changed glob membership.
- Track package metadata/icon/splash changes separately so repackaging does not require touching a C source file.
- Discover Python and binutils through configurable CMake settings/toolchain variables. Remove reliance on a fixed Windows virtualenv path while retaining a convenient tested Windows setup.
- Add documented configure/build/test presets and a tested dependency file. Add CI configuration for supported hosts; introduce other platforms only when their workflows have been verified.
- Rebuild corrected manuals from actual source: boot, RAM ownership, TIM6 DAC audio, SPI storage, API signatures, `.blit` layout, asset formats, safe QSPI writing, and error recovery.
- Run all 33 examples as build/package consumers. Rebuild Doom and Prince as compatibility checks without unrelated feature work in their repositories.
- Publish a local compatibility matrix and release notes naming the exact SDK/Tools/Boilerplate commits. Prepare releases for review; pushing/publishing follows the user's chosen workflow.

Gate: all 12 audit findings have a fix and evidence, or an explicit documented disposition. Fresh builds/package validation pass for the template and examples. Device tests cover launcher â†’ playground â†’ save/load â†’ output controls â†’ exit â†’ relaunch, plus Doom/Prince smoke checks. Unperformed hardware tests remain visibly pending.

## Proposed feature backlog

Select a feature by its index (for example, **5** for Save manager). Keep existing indices stable and append new proposals with new indices.

These are proposals beyond closing the audit. Priority describes value for this workspace; effort is relative, not a calendar commitment.

| Index | Priority | Proposal | User/developer benefit | Dependency | Effort |
|---|---|---|---|---|---|
| 1 | Done (P2) | Package inspector/validator | Diagnose a bad `.blit` before copying it to SD | P2/P3; included in the core plan | Smallâ€“medium |
| 2 | Done (host validated) | Minimal game generator alongside the playground | Start a small game without deleting five demo tabs; generate metadata/assets/build files consistently | P4/P5 | Smallâ€“medium |
| 3 | Done (device accepted) | Memory and audio diagnostics page | Heap high-water mark, free/largest block, allocation failures, PCM fill/underruns, frame timings | P1/P4 | Medium |
| 4 | Done (device accepted) | Installer progress and precise failure screens | See verification/erase/write progress and recover from failure without opaque resets | P3 | Medium |
| 5 | Next | Save manager | Separate slots, timestamps, checksum status, backup/restore, and explicit legacy save import | P4 | Medium |
| 6 | Done (host validated) | Asset budget report | See decoded RAM cost, flash cost, palette count, and compression ratio before building | P2/P5 | Smallâ€“medium |
| 7 | Later | Safe unchanged-install shortcut | Reduce flash wear and startup delay through verified content identity | P3; prior shortcut was reverted after hardware failures | Medium |
| 8 | Later | Runtime compatibility diagnostics | Explain missing API capabilities or incompatible package/device versions | P4/P5 | Smallâ€“medium |
| 9 | Later | Game catalog improvements | Search/filter/favorites and last-played entries for larger SD libraries | P1/P4 | Medium |
| 10 | Later | Screenshot correctness across screen modes | Capture RGB565 and palette games with correct colors | P2/P4 | Medium |
| 11 | Later | Asset/resource lifetime helpers | Explicit owned/borrowed surfaces, cleanup helpers, and measured bounded caching | P1/P2 | Medium |
| 12 | Later | Timekeeping and profiling improvements | Audit cycle-counter rollover, monotonic timing, and measurement overhead | P1/P4 | Medium |
| 13 | Later | Audio tuning | Bounded ISR work, underrun recovery, and volume behavior based on measured device results | P1/P4 diagnostics | Mediumâ€“large |
| 14 | Research | SD/live file deployment workflow | Inspect/validate/copy verified packages and optionally follow CDC logs from one host command | P2/P3/P5 | Mediumâ€“large |
| 15 | Planned (implementation pending) | [Shared simulator/test backend](19_desktop_simulator_plan.md) | Run selected SDK behavior on a desktop for faster game development | Stable P2/P4 interfaces | Large |
| 16 | Research | Atomic multi-slot app updates | Preserve a known-good app during power interruption, with explicit flash partition tradeoffs | P3 and available flash budget | Large |

The recommended first optional bundle is the minimal game generator, diagnostics page, asset budget report, and installer progress. Avoid committing to a simulator, a new audio architecture, or multi-slot updates until the corrected interfaces and memory budgets are measured.

## Optional feature execution

The user authorized optional feature work on 15 October 2026 after committing the P5 progress. Keep feature changes on `codex/32blit-hardening` and make separate implementation commits.

Feature **15** now has a separate [detailed desktop simulator plan](19_desktop_simulator_plan.md), requested after the first optional bundle. Its stages **15.0–15.6** cover a dependency/portability spike, minimal Windows preview, host services, audio, replay/headless tests, consumer adoption and release. Implementation has not started. That plan proposes a dedicated `codex/32blit-simulator` branch at implementation start; the completed hardening work remains on this branch.

1. **Minimal game generator: implemented and host validated.** Tools `blit_new.py` plus `templates/minimal` create a small movable-icon C game, bounded heap stubs, metadata, icon/asset manifest and configure/build presets. The CLI refuses existing destinations, validates package fields/identity and uses a configurable SDK path. See the [generator guide](../../My32Blit_C_Tools/docs/project_generator.md).
2. **Memory/audio diagnostics: implemented, host validated and device accepted.** The sixth playground tab measures local/resident heap state, opt-in allocator failures, PCM queue events and frame timing. The append-only API 1.2 preserves the 1.1 prefix. All 82 strict checks and 35 consumer builds pass. Physical controls/counter reset and existing Doom/Prince compatibility pass on API 1.2, with clear fault registers; see [contracts and results](16_optional_memory_audio_diagnostics.md). Largest free block is explicitly unavailable through public newlib statistics. Implementation commits: SDK `1903336`, Tools `ec19f62`, Boilerplate `33ea1a2`.
3. **Asset budget report: implemented and host validated.** YAML builds emit deterministic JSON with exact encoded payload sizes, sprite palettes/encoding/compression ratio and estimated loader allocations, with unknown costs explicit. All 85 strict tests and 35 consumers pass; see [acceptance and scope](17_optional_asset_budget.md).
4. **Installer progress/error screens: implemented, host validated and device accepted.** Foreground stage counters cover package preflight/install and asset-cache hit/refresh. Persistent errors name the operation, stage and cause, preserve the first error and return with B. All 90 strict checks pass. Physical checksum rejection/B recovery, valid diagnostic launch and Doom/Prince checks pass; all 29 final SD hashes match and the corrupt test package is removed. See [contracts and device results](18_optional_installer_feedback.md).

Implementation commits: Tools `b035a3f` (generator/templates/tests/guide) and Boilerplate `3f4dd46` (generator reference). No firmware/runtime SDK change was required for this feature.

The first optional feature passes the full **75-test strict gate**, with no skipped/expected failures. Five added checks cover CLI/metadata/path handling, refusal to overwrite, invalid-input failure before project creation, a generated project's actual CMake preset build and package validation at 0/64/128 KiB, and execution of its generated `_sbrk` through grow/shrink/overflow limits. Report: workspace `.audit-20261015/optional-generator-release/20261015T150022893585Z/verification.json`; generated build/logs are alongside it. This new starter has not been flashed or run on the physical handheld; earlier P5 hardware evidence applies to the playground and corrected games.

## Suggested commit groups and coordination

1. `test: capture memory and asset contract regressions` (P0).
2. `fix: bound heaps and initialize custom RAM sections` (P1; paired SDK/template commits).
3. `fix: align sprite decoding and relocation packaging` (P2; paired SDK/tools commits).
4. `fix: validate flash installation and cache contents` (P3).
5. `fix: isolate saves and synchronize standalone outputs` (P4; paired SDK/template commits).
6. `build: unify asset dependencies and tool discovery` (P5; paired SDK/tools commits).
7. `docs: describe verified firmware and package contracts` (P5; all three).
8. Separate feature commits for chosen backlog items after the relevant gates.

Each implementation commit should state the concrete trigger, changed behavior, targeted verification, and any pending device check. Keep a phase checklist in this document and the compatible three-repository commit matrix in release notes. Do not call the release complete solely because compilation succeeds.

## Execution checklist

- [x] Create implementation branches in all three repositories.
- [x] Commit the pre-fix current state.
- [x] Record audit evidence and fresh build results.
- [x] Write phased plan and feature proposals.
- [x] P0 maintained regression/build workflow, including committed clean-source export validation.
- [x] P1 core RAM ownership and startup acceptance, device diagnostic/relaunch and Prince allocator smoke checks.
- [x] P2 asset/package and hardware offset acceptance; see docs/11_phase2_contracts.md for remaining broader validation observations.
- [x] P3 installer/cache integrity, controlled hardware recovery, SD removal/reinsert acceptance and final cleanup.
- [x] P4 API/save/output fixes and core device acceptance.
- [x] P5 build/docs and core local release validation; unperformed CI dispatch and broader coverage remain explicit in the release matrix.
- [x] Select the first optional bundle and implement/host-validate the minimal game generator.
- [x] Memory/audio diagnostics: host/ARM gate, physical page/counter reset and existing-game compatibility accepted.
- [x] Asset budget report: 85 strict checks, 35 consumers and incremental report dependencies accepted.
- [x] Installer progress and precise failure screens: 90 strict checks, physical recovery/game checks and final SD verification accepted.
