# Phase 0 results — 12 October 2026

Phase 0 is complete. No P1–P5 runtime fixes have been applied.

## Tested repository combination

| Repository | Verification infrastructure commit |
|---|---|
| SDK | `ce6f1b2` |
| Tools | `facccbf` |
| Boilerplate | `55909c2` |

These commits are on `codex/32blit-hardening`; original source state was committed before the planning/infrastructure work. Completion notes may follow as documentation-only commits.

## Delivered

- One offline verification command covering dependency/version recording, fresh ARM firmware/template builds, test results, and artifact reports.
- Pinned tested Python requirements with documented setup and update policy.
- Independent small RW/PK/RL, legacy BLIT, FONT, and TMX fixtures.
- Regression assertions for module import, header relocation, RAM-pointer relocation, and pixel-padding behavior.
- Actual emitted-package/binary comparison and ELF/memory/sprite evidence reports.
- Ignore rules for generated indexes in the three implementation repositories.
- All six `.repowise`/`.gitnexus` directories removed across the entire workspace at the user's request.

## Validation

Both the working checkout and fresh Git-archive source exports built firmware and boilerplate successfully. Both full runs executed 14 tests: 10 passed, four expected failures, zero skipped. The source exports contained only committed files; their Python dependencies were pre-provisioned from the existing verified environment, not downloaded or re-resolved. This verifies source/build independence from existing build trees, not a fresh package-install test.

The four expected failures are intentional:

1. `blit_assets` cannot be imported (audit item 12).
2. Package header QSPI pointers are missing from relocation entries (audit item 10).
3. RAM pointers are incorrectly included in flash relocations (audit item 10).
4. PK decoding returns padding bits as additional pixels (new P0 regression; assigned to P2).

`--tools-only --strict` returned exit code 1, as required while known defects remain. Ordinary mode reports `baseline_reproduced_with_known_failures`; it is not release approval.

Full working-checkout report: workspace `My32Blit_C/build/verification/20261012T190533373406Z/verification.json`.

Committed-source export report: workspace `.audit-20261012/p0-clean-build/20261012T190914093382Z/verification.json`.

Warnings and compiler output are retained in adjacent logs. An initial export run failed because the sandbox denied provisioning its Python junction; that failed report was preserved. After provisioning through the approved external path and using a shorter output directory to avoid Windows path-length warnings, the export verification succeeded.

The tested environment is Python 3.14.3, CMake 4.3.1, Ninja 1.13.2, and ARM GCC 14.3.1. No device was flashed, no SD file was changed, and runtime hardware behavior remains untested. The next phase is RAM ownership, heap bounds, and custom-section startup.

See [verification instructions](../../My32Blit_C_Tools/docs/verification.md) and [the full plan](06_hardening_plan.md).
