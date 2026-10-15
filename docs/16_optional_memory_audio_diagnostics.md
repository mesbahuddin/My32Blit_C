# Optional memory/audio diagnostics

15 October 2026. Status: implementation, host/ARM acceptance and dedicated device acceptance complete. The full strict run passes **82 checks** (zero skips/expected failures). All 33 examples plus Doom/Prince build/package and validate at 0/64/128 KiB. Reports: workspace `.audit-20261015/optional-diagnostics-release/20261015T152501782913Z/verification.json` and `.audit-20261015/optional-diagnostics-consumers/consumers.json`.

Implementation combination: SDK `1903336`, Tools `ec19f62`, Boilerplate `33ea1a2`, all on `codex/32blit-hardening`.

## Playground page

A sixth tab, **MEMORY / AUDIO**, shows:

- Application heap break/capacity, lifetime peak committed bytes and uncommitted reserve.
- Newlib allocated bytes and free bytes inside its existing arena.
- Failed wrapped allocation requests and failed `_sbrk` adjustments separately.
- Firmware heap committed bytes, plus PCM fill/capacity/peak, dropped samples and empty episodes.
- Current FPS, current/peak render-to-render interval and previous update/render duration, measured in milliseconds with 1 ms granularity. Render duration excludes the firmware display flip; frame interval includes the time between starts of app render calls. The initial interval is omitted and unsigned subtraction handles tick rollover.

Controls on this tab: **A** allocates one 512-byte block, **B** frees it, **X** requests an intentionally impossible allocation (SIZE_MAX) to check failure accounting, **Y** queues a short 256-sample PCM burst. Page snapshots refresh at most every 100 ms. API queries are foreground calls, not ISR callbacks. Holding a control does not repeat the action. Allocated test memory remains until B or application exit/reset.

Freeing a block may increase free arena bytes without shrinking the program break; retained malloc arena memory is not a leak by itself. Reserve bytes alone are not total malloc capacity. **Largest free block is N/A**: public newlib mallinfo does not expose a reliable largest-block measurement, and this feature does not walk allocator internals or infer fragmentation from the total free space.

## Heap and allocation contracts

`blit_get_heap_diagnostics` is local to the calling binary. Its flags distinguish tracked `_sbrk` state, available mallinfo values and available allocation-failure counts. Unavailable fields must not be interpreted as measured zero. The firmware and updated Boilerplate/generated syscalls use the same tracked boundary helper; older/custom app heap implementations can still link, with missing tracked state flagged unavailable.

Committed means current break minus linker heap start; peak is the maximum committed value, retained after shrink. Reserve is heap end minus current break. Rejected positive or negative `_sbrk` adjustments increment a saturating break-failure counter and leave the break unchanged. These are not the same as failed allocator requests: malloc can reject a size before calling `_sbrk`.

`blit_track_allocations(target)` explicitly opts a standard-newlib app into GNU linker wrappers for malloc/calloc/realloc. NULL results for nonzero requests count as allocation failures; zero-size requests do not. Counters saturate at UINT32_MAX. The tracker allocates no bookkeeping memory and does not replace free. It counts wrapped public requests, not all internal `_malloc_r` calls. Custom pool wrappers such as Prince's remain in control and must not be combined with this opt-in helper. Only the main playground opts in by default; existing game/example allocation behavior is unchanged.

Heap monitor/failure counters reset when their binary's BSS is initialized: app launch for standalone, board boot for firmware. Firmware heap diagnostics queried through the API refer to the resident allocator, not the app's independent newlib state.

## PCM measurement

The ring remains 4096 samples with **4095 usable slots**. Queue behavior is unchanged: an overfull push discards the unqueued tail of the new batch. The previous source comment implying oldest samples were dropped was incorrect and is corrected.

Counters record accepted/consumed/dropped samples and peak fill. An **empty event** is the first empty mixer read after a producer has queued samples, counted once until another accepted push. Silence before any PCM push does not count. An intentional end of a stream/test burst also produces an empty event; this count is a starvation indicator, not proof of an audible glitch. Muted audio retains the existing non-draining behavior. PCM counters use unsigned 32-bit rollover and are reset along with the ring on app lifecycle cleanup.

The producer and snapshot briefly mask interrupts, preserving the prior interrupt mask. The mixer adds bounded counter/episode work without logging or allocation in the ISR. Snapshot functions allocate no memory and never disable IRQs around mallinfo.

## Append-only API 1.2

API major remains 1. The firmware advertises minor **2** and diagnostics capability **4**, retaining saves (1) and outputs (2). The new `get_diagnostics(out, bytes)` pointer is appended at offset **192**; table size is **196**, still before mutable API data at 0xF900. Every old field offset and the 96-byte input block are preserved.

Core 1.1 negotiation still accepts a 192-byte table. Diagnostics additionally requires recognized extension magic, minor >=2, size >=196, capability 4 and a nonnull function pointer. New bridges retain saves/outputs on old 1.1 firmware and return unavailable for diagnostics. Old bridges accept the longer table through their existing prefix contract.

The runtime snapshot has 72 bytes: version 1, byte length, resident heap diagnostics and PCM diagnostics. Short/null destinations are rejected without writes; callers can provide a larger buffer, with only the known struct written. The bridge verifies snapshot version/length. Frame metrics are measured by the app and are not misrepresented as universal counters for blocking-loop ports.

## Verification and limits

New ARM fixtures execute the actual tracked Boilerplate `_sbrk`, allocator wrappers, diagnostic snapshot functions, PCM producer/mixer/reset and API bridge. Tests cover peak retention after shrink, rejected adjustment stability, zero-size allocation semantics, read-only snapshots, full FIFO/drop behavior, one empty event per episode, reset, short output buffers/guards and 1.1/1.2 negotiation. Allocator classification uses controlled mock allocation results; the full playground build uses real newlib.

The existing 75-check suite also passes, and an additional generator check rejects SDKs lacking the required tracked-heap headers before creating a project, including firmware/template maps, package/sprite/installer/save behavior and the generated starter heap. The firmware heap budget remains **19,264 bytes**. No allocator replacement, audio backend rewrite, package-layout change or custom-game pool retuning is included. Physical page/counter, relaunch reset and existing-game compatibility checks pass as recorded below.

## Device acceptance

The final 82-check release firmware was flashed at 0x08000000 and passed programmer readback verification. Live reads confirm API 1.2, a 196-byte extension table and capabilities 7. The deployed playground package was copied and readback verified; artifact hashes are recorded in workspace .audit-20261015/optional-diagnostics-device/artifacts.json.

The user completed A/B allocation/free, X failure and Y PCM tests. The captured page shows allocation failures 5, break failures 0, PCM peak 256/4095, empty episodes 5, drops 0 and 58 FPS. After exit/relaunch, a second untouched page capture confirms allocation/break failures and PCM fill/peak/empty/drop all zero, again at 58 FPS. These snapshots verify observed counters; the allocation/free transitions were user tested rather than captured individually.

Existing corrected P5 Doom and Prince packages were retained. The user confirmed Doom movement/release, firing and sound, then Prince intro music, gameplay and LEFT/RIGHT release. CFSR and HFSR were zero during both games and both playground checks. This is a compatibility smoke check, not extended gameplay or an audio-quality benchmark.

Final SD verification passes all 29 hash checks: 27 backed-up files (the playground matches its intended replacement; the other 26 are unchanged), plus the Doom WAD and Prince asset blob against the recorded P5 baseline. Saves, calibration, cache records, existing game packages and logs are preserved. The SD was safely ejected afterward. Reports, captures and programmer logs are in workspace .audit-20261015/optional-diagnostics-device/; cceptance-progress.json and inal-sd-verification.json record the completed gate.
