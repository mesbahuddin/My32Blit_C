# Optional asset budget report

15 October 2026. Implemented and host accepted on `codex/32blit-hardening`.

The YAML pipeline emits a schema-versioned JSON report for each successful
manifest build. CMake declares `<target>_asset_budget.json` in the asset output
directory as part of the asset rule. Reports give exact encoded payload bytes,
sprite dimensions, palette entries/bytes, actual compression encoding and ratio,
decoded pixel bytes and estimated sprite-loader heap allocations. Other asset
types have explicit unknown load-heap values. See the Tools
[field definitions and limits](../../My32Blit_C_Tools/docs/asset_budget.md).

These are asset costs, not a whole-program memory model. Compressed sprites
allocate one byte per decoded pixel; RW pixels and palettes are borrowed from
the payload. Reports exclude object/allocator overhead, linker alignment,
metadata images and external files outside the YAML manifest. Known heap totals
assume one simultaneous load per asset rather than predict runtime peaks.

## Acceptance

- The strict verification passes **85 tests**, zero skips/expected failures.
  Three budget tests cover RW/PK/RL, palette sizes 1/3/256, unknown raw costs,
  deterministic reports, custom paths and output collisions. The existing
  CMake incremental test checks report creation, no-op stability and recreation
  after deletion. Report: workspace
  `.audit-20261015/optional-budget-release/20261015T155114908468Z/verification.json`.
- Final source/config/palette collision guards pass the five focused budget and
  manifest tests after the strict run. These guards reject report paths without
  changing their input files.
- All 33 examples plus Doom/Prince build and package: **35 packages, 105 offset
  checks** pass. The 12 consumers with YAML asset rules emit reports. Evidence:
  `.audit-20261015/optional-budget-consumers/consumers.json` and
  `asset-budgets.json` in that directory.
- Playground assets: **1,323 encoded bytes**, **12,352 known load-heap bytes**
  for its two compressed sprites. Its generated source, application `.bin` and
  firmware `.bin` are byte-identical to the accepted API 1.2 diagnostics build.
  Its `.blit` differs only in the metadata build-date field. Evidence:
  `.audit-20261015/optional-budget-binary-comparison.json`.

This feature changes host reports/build dependencies. No new firmware or package
was deployed and no additional physical device gate was needed for the unchanged
runtime binaries. Existing device acceptance remains recorded in
[diagnostics results](16_optional_memory_audio_diagnostics.md).
