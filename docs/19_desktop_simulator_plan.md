# Feature 15: desktop simulator and shared test backend

Status: **detailed plan proposed; implementation has not started**.
Prepared 15 October 2026 for the adjacent SDK, Tools and Boilerplate repositories.

## 1. Outcome and scope

Build a Windows executable from the same C game source and generated assets used
for the handheld. Run it in a desktop window, inspect rendering/input, and later
exercise saves/audio and repeatable scenarios without flashing the device.
Reuse production SDK algorithms wherever practical so desktop tests catch real
regressions rather than validate a second implementation of the engine.

The first usable milestone is deliberately bounded: a generated minimal game,
keyboard controls, sprites/text and all three screen modes. Save and audio
capabilities may initially report unavailable. Further milestones add services,
developer controls, automation and wider consumer compatibility.

### Deliverables and limits

| Deliverable | Intended result | Boundary |
|---|---|---|
| Native preview | Source-built Windows game executable | Does not load an ARM `.blit` as native code |
| Shared SDK core | Same graphics/math and selected service algorithms | Platform adapters handle hardware-facing work |
| Developer controls | Pause, step, restart, snapshots and input replay | Added after a working first preview |
| Host services | Local SD folder, save slots, audio and output indicators | Capabilities advertised only once implemented |
| Automated runner | Bounded, repeatable scenarios with artifacts | Complements the existing ARM fixtures |
| Compatibility matrix | Per-example build/run status and porting notes | Doom/Prince are later feasibility gates |

No STM32 peripheral emulator, cycle-accurate timing, binary package runner,
installer/USB/DFU simulator, or replacement for device acceptance is included.
Physical flash safety and power-loss behavior remain device/ARM-fixture work.
Linux/macOS, controller support, browser builds and a desktop game catalog are
future scope, not requirements for the first Windows release.

## 2. Starting evidence and engineering constraints

- The top-level SDK CMake project selects MCU settings and startup sources.
  `cmake/32blit-sdk.cmake` also discovers ARM objcopy on inclusion and combines
  reusable sources with ARM CPU flags, startup assembly, linker script, fixed
  API bridge and package generation. Native configuration needs an independent
  entry point and platform-specific target creation.
- `src/sdk/engine/core/engine.c` accesses DWT/CPU registers for time, initializes
  the board framebuffer, and implements reset/DFU hooks. These are platform
  services, not portable game logic.
- Surface drawing, sprite decoding, text, math and input have reusable logic.
  Actual include/link dependencies must be recorded before assigning each file
  to the shared library. Do not label a file portable solely by its directory.
- File services use FatFS; save behavior depends on identity, slot records,
  backups and CRCs. A native adapter must preserve these contracts.
- Resident audio uses MCU interrupt primitives. Native synchronization and
  audio scheduling cannot be implemented by silently making IRQ macros no-ops.
- ARM fixtures already run production routines under Unicorn. Keep these tests:
  native execution does not cover ARM startup, relocation or physical RAM maps.
- Public game headers expose executable/API types and special memory-section
  annotations. Native 64-bit pointers, enums, alignment, libc and allocator
  statistics differ from the handheld. Do not force native structures to match
  the 32-bit fixed-address ABI or pretend native malloc is newlib.

## 3. Architecture and repository ownership

```mermaid
flowchart TD
    Game[Shared C game source and generated assets] --> Native[Native game target]
    Game --> ARM[Existing handheld target]
    Core[Shared SDK algorithms] --> Native
    Core --> ARM
    Native --> Host[Windows platform adapter]
    Host --> Window[Window / input / audio]
    Host --> Files[Local SD and saves]
    Core --> Tests[Headless scenarios and fixtures]
    ARM --> Package[Existing ARM startup / API bridge / .blit]
```

Proposed locations are implementation choices to confirm in stage 15.0:

| Repository | Responsibility | Proposed additions |
|---|---|---|
| SDK | Shared core boundaries, native adapters, host lifecycle and build helpers | `src/desktop/`, `cmake/32blit-desktop.cmake`, host fixtures and docs |
| Tools | Generator options, scenario/report tooling and verification integration | Desktop template/presets, scenario schema/runner, host verification entry point |
| Boilerplate | Optional desktop playground target and documented controls | Host presets, conditional target setup, capability-aware demo pages |
| Examples | Selected native consumers, then documented compatibility inventory | Shared target helper adoption where appropriate |
| Doom/Prince | Separate feasibility review and targeted port changes | Only after the ordinary SDK consumer gates pass |

### Build and dependency choices

1. Keep handheld builds as the default. Native builds use a separate build
   directory and host compiler; never reuse an ARM CMake cache.
2. Introduce a native helper such as `blit_desktop_executable(...)`. Share the
   portable source list/asset rule, not ARM startup, linker flags or objcopy.
   Resolve explicit project sources so native targets exclude `syscalls.c` and
   other embedded-only files without silently dropping ordinary game code.
3. Prefer SDL3 for window/events/display/audio, subject to a local dependency
   and compiler spike. Official [Windows](https://wiki.libsdl.org/SDL3/README-windows)
   and [CMake](https://wiki.libsdl.org/SDL3/README-cmake) guidance supports this
   proposed integration. Pin the actual verified version and acquisition method
   during 15.0; no dependency is installed or downloaded by this plan.
4. Choose one locally verified native x64 compiler/toolchain first. Record its
   C support, SDK annotation handling, debugger and sanitizer availability.
   Do not promise MSVC/GCC/Clang parity before building with each.
5. Prefer an explicit preinstalled dependency path or pinned local source tree.
   Missing dependencies should fail with setup guidance, without an implicit
   download during configure. Document any DLLs required beside the executable.
6. Keep fixed-address API/serialized-format assertions active for ARM, while
   native code calls ordinary service implementations. Separate wire layouts
   from process pointers rather than disabling assertions globally.

### Runtime rules

- Keep game `init/update/render` signatures and update return/exit behavior
  consistent with their existing contract. Provide a native main/lifecycle;
  do not run `startup_user.S` or access the API table at 0xF800.
- Resolve the initial timing/input policy against firmware behavior in 15.0.
  Target 10 ms logic ticks with separately paced rendering; cap catch-up work
  and handle focus loss/pause without a large time jump. Host timing is not
  a claim of hardware scheduling fidelity.
- One game runs per process initially. Restart launches a fresh process so
  static game state really resets; no unsupported in-process BSS reset.
- Native memory-section annotations become documented host-compatible
  declarations. ARM annotations and placement checks remain intact.
- Do not fake board battery/sensors/DFU, hardware heap measurements or QSPI
  capabilities. Report unavailable, or clearly label explicit injected values.
- Expose minimal unsupported services honestly so the current minimal game can
  log unavailable saves and still run. Do not return false success from stubs.

## 4. Execution stages and acceptance gates

The stage index can be selected directly, for example **15.0** or **15.1**.
Each stage ends with working artifacts, recorded checks and a separate commit
group. Completion of one stage does not imply the later stages are implemented.

### 15.0 — Dependency and portability spike

Tasks:

- Record a clean starting commit matrix and current strict ARM result (90 checks
  at planning time). Preserve the previously accepted firmware/SD state.
- Inventory shared sources and every STM32/HAL/FatFS/fixed-address dependency
  reached by the minimal game; classify each as shared, adapted or unsupported.
- Inventory available native compilers and SDL dependencies. Build a disposable
  window/texture/input proof and record exact versions/runtime dependencies.
- Verify 64-bit header compatibility, packed/wire structures, section attributes,
  enum sizes, allocator wrappers and logging format assumptions.
- Define service capability defaults, logic/input timing, pixel layouts and a
  proposed first key map. Establish reproducible configure/build/run commands.

Gate: native toolchain/window proof works; source/dependency inventory and
portability decisions are written; ARM configuration remains usable. If a
dependency cannot be obtained, preserve this evidence and resolve that specific
blocker before broad refactoring.

### 15.1 — Shared build boundary and minimal Windows preview

Tasks:

- Extract shared source definitions and introduce the opt-in native build helper.
  Remove ARM-tool discovery from the native include path. Keep existing ARM
  project calls and package generation compatible.
- Add host engine/lifecycle/time/logging/random services, core graphics assets,
  framebuffer presentation and keyboard event translation.
- Use existing generated asset arrays and decoders. Do not reimplement sprite
  formats in the window backend.
- Implement correct HIRES RGB565 (320x240), LORES RGB565 (160x120, scaled), and
  HIRES palette (320x240 indexed with palette updates). Preserve aspect ratio
  and use crisp nearest-neighbor scaling with letterboxing on resize.
- Map arrows to D-pad; propose Z/X/A/S for game A/B/X/Y. Keep host controls
  separate (Escape closes the process). Ignore OS key-repeat as extra presses
  and clear held input on focus loss. Freeze the map in the user guide.
- Add a display-contract fixture that exercises all three modes even though
  the generated minimal game currently selects LORES.
- Offer only implemented capabilities; saves/audio/physical outputs may remain
  unavailable at this stage. No ARM allocator wrappers in the host process.

Gate: a fresh generated game builds as ARM and native from the same game source,
moves/releases correctly, toggles its colour and renders sprites/text. The mode
fixture validates RGB565, palette changes, LORES scaling and resizing. Repeat
launch/exit, focus loss and missing-dependency failures behave predictably. The
full existing ARM strict gate passes after the shared-code/build changes.

**This is the first usable release.** Do not require audio, a save manager or
Doom/Prince before delivering it.

### 15.2 — Native file/save services and output indicators

Tasks:

- Map SDK virtual SD paths to an explicit local root. Use a separate disposable
  root by default; never use the connected handheld drive implicitly.
- Handle Windows path semantics: reject virtual-root escape, drive/UNC paths and
  traversal; define separator/case policy and prevent reparse-point/symlink
  escapes. Test missing/read-only paths and the chosen Unicode policy.
- Adapt open/read/write/seek/append/list/close and handle limits without leaking
  handles. Preserve save identity validation, slot isolation, backup fallback,
  CRCs and legacy-import policy. Reuse save serialization/recovery logic where
  possible; use byte fixtures to verify host/device record compatibility.
- Add LED/brightness/rumble indicators and explicitly simulated battery/tilt
  values where useful. Reset these outputs on process exit/restart.
- Extend the native playground only for implemented services; document other
  tabs as unavailable rather than display misleading pass states.

Gate: two apps/slots remain isolated; saves persist across fresh processes;
corrupt primary falls back to a valid backup; append preserves previous bytes;
bad paths cannot escape the configured root; failures are visible. Tests never
write to real device saves. Host/device save interchange is checked on copies.

### 15.3 — Audio output using the shared mixer

Tasks:

- Share the synth/mixer/PCM algorithms and isolate IRQ-dependent synchronization.
  Design native ownership explicitly: game producer/main thread and audio
  consumer must not race on channels, callbacks or ring state.
- Start with bounded mixing on a defined owner thread and feed a host audio
  queue. Evaluate whether any game audio callback may access files or game
  state before moving it onto a host audio thread. No unbounded callbacks,
  file I/O, logging or allocations in an audio real-time callback.
- Derive source sample rate/format from the production backend, and specify any
  host conversion/queue buffering. Add mute, teardown and device-open failure
  handling without changing handheld behavior.
- Preserve PCM capacity/drop/empty semantics where shared. Label desktop queue
  and latency measurements separately from handheld diagnostics.

Gate: deterministic PCM output matches reference samples within a documented
tolerance where floating point applies; ring/full/empty/reset tests pass;
start/stop/mute/exit are safe; audible synth and PCM examples work on the PC.
Stress tests cover the chosen threading model. DAC/ISR performance still needs
the handheld and is not inferred from host audio.

### 15.4 — Pause, stepping, replay and headless scenarios

Tasks:

- Add pause and single-logic-tick stepping, plus explicit render snapshots.
  Freeze simulation time/audio consistently when paused; step renders the
  resulting state without advancing an extra logic tick.
- Add fresh-process restart, deterministic seed and injected monotonic clock.
- Define a versioned input trace keyed by simulation tick: buttons, joystick,
  optional sensors and focus transitions. Store seed, configuration and game
  build identity with each trace. Reject incompatible traces clearly.
- Add PNG screenshots and normalized framebuffer hashes: compare decoded RGBA
  pixels with defined alpha/channel order, not desktop window decorations or
  GPU-dependent scaled output.
- Add bounded headless runs with maximum ticks/time, explicit success/failure
  exit codes, JSON results and artifacts. Test roots remain temporary unless
  an explicit output directory is selected.

Gate: repeated runs of a fixed scenario produce the same tick count and frames
on the verified host configuration. Input release/focus-loss scenarios detect
stuck controls; pause/step/restart work. Screenshot fixtures cover all modes.
Declare tolerances or narrower determinism guarantees where libc/floating-point
differences prevent cross-toolchain bit identity. A hung scenario times out.

### 15.5 — Playground, examples and port feasibility

Tasks:

- Run the generated game and then enable playground pages against the capability
  matrix. Host diagnostics must label native values and unavailable board/newlib
  fields correctly. A desktop memory number cannot stand in for the MCU heap.
- Inventory all 33 examples: build/run pass, adapted, blocked or unsupported,
  with a specific reason and representative scenario. Do not silently skip
  hardware-only examples or claim all examples work from compilation alone.
- Separately assess Doom and Prince for fixed QSPI pointers, cached asset
  access, custom allocators, blocking loops, audio callbacks and host services.
  Record the required changes and measured costs before promising playability.
- For a game that uses memory-mapped asset addresses, design an explicit host
  asset view/accessor; do not assume a fixed MCU virtual address can be mapped
  portably into a native Windows process.

Gate: minimal game and the agreed playground subset pass; the example matrix is
complete. Doom/Prince each receive a feasibility outcome, then an independent
implementation/smoke gate if pursued. Their success is not a prerequisite for
the earlier desktop preview release.

### 15.6 — Supported release and maintenance workflow

Tasks:

- Document setup, pinned dependencies, native/ARM presets, controls, service
  differences, SD root layout, traces, screenshots and troubleshooting.
- Add a dedicated host verification command and opt-in CI job for the verified
  runner. Distinguish a checked-in workflow from an actually executed CI run.
- Produce a local runnable bundle with the required runtime libraries and
  license notices; no download/publish/upload is implicit in the build.
- Record compatible repository commits, reports, known limitations and a short
  operator checklist. Preserve existing ARM fixture and device workflows.

Gate: a clean checkout builds with the documented dependencies; a local bundle
runs from another directory without hard-coded workspace paths; host scenarios
and the ARM strict gate pass. Any CI/OS/toolchain not actually run stays marked
unverified.

## 5. Verification matrix

| Area | Native automated evidence | ARM/device evidence retained |
|---|---|---|
| Graphics | Mode fixtures, palette/alpha/pitch tests, normalized pixel hashes | Existing decoder fixtures and device screen-mode checks |
| Controls | Press/hold/release, focus loss, replay transitions | Physical buttons, joystick calibration and ADC behavior |
| Lifecycle | Fresh process restart, exit status, output reset | Standalone startup/BSS/section ownership and HOME cleanup |
| Storage | Temporary SD root, traversal tests, slot/CRC/recovery fixtures | FatFS media errors, cache/installer boundaries and physical SD |
| Audio | Reference PCM, ring tests, thread ownership and teardown | DAC timing, ISR load, device volume and audible checks |
| Memory | Host error detection where toolchain supports it; allocation failures | MCU linker/heap bounds, custom pools and actual device peaks |
| Timing | Injected tick/rollover/pause tests | MCU clocks, cache/DMA effects and game performance |
| Packages | Existing asset/package tooling remains tested | Relocations, fixed API layout and QSPI commit/readback |

Run focused native tests during a milestone. Run the complete ARM strict gate
after shared-source/build changes and before accepting a milestone. Rebuild
affected consumers when public headers/helpers change; use the 35-consumer gate
for a release touching common project integration. Device smoke tests are
required when changes affect shared runtime behavior; host-only documentation
or tooling does not trigger unnecessary reflashing.

## 6. Risks and decisions to record

| Risk | Planned response |
|---|---|
| Hardware coupling leaks into shared headers | Build a minimal native consumer early; isolate interfaces before moving broad source lists |
| 64-bit pointers/ABI assumptions | Separate native runtime types from fixed on-device layouts; keep ARM assertions/tests |
| Native libc differs from newlib | Capability flags for diagnostics; retain real ARM allocator tests |
| Input timing differs or sticks after focus loss | Explicit transition policy and recorded press/release/focus scenarios |
| Audio introduces races or callback deadlocks | Fix ownership first; bounded queues and targeted stress tests |
| Desktop files touch real data | Disposable SD root, path containment and no automatic device-drive discovery |
| Desktop performance hides MCU limits | Label host measurements and retain independent device budgets |
| Scope expands into full hardware emulation | Deliver 15.1 first; keep binary emulation and broad ports separate |
| Dependency/toolchain setup blocks progress | Resolve in 15.0 with pinned versions and a minimal reproducible proof |

## 7. Branches, commits and progress tracking

Keep this planning document on the current `codex/32blit-hardening` branch.
At implementation start, create a dedicated `codex/32blit-simulator` branch in
each repository that needs edits, based on its current accepted state. Check and
preserve existing local changes before branching; no resets or automatic stash.
Record the actual base commits. Do not push or publish as part of this plan.

Suggested commit groups: portability/dependency proof; shared/native build
boundary; display/input preview; file/save adapter; audio backend; deterministic
runner/debug controls; consumer adoption; release docs/evidence. Keep ARM
refactoring separate from optional game-specific ports where practical.

- [x] Record the detailed scope, stages and acceptance gates.
- [ ] 15.0 Dependency/portability spike and implementation branches.
- [ ] 15.1 Minimal Windows preview and all three screen modes.
- [ ] 15.2 File/save services and output indicators.
- [ ] 15.3 Audio backend with explicit ownership.
- [ ] 15.4 Developer controls, replay and headless scenarios.
- [ ] 15.5 Consumer matrix and game-port feasibility decisions.
- [ ] 15.6 Supported local release and maintenance workflow.

Recommended next action: implement **15.0**, then **15.1**. Reassess later stages
using the measured dependency, portability and compatibility results. This plan
sets scope and gates; it does not claim any simulator behavior is implemented.
