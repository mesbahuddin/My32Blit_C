# Workspace verification

Use the coordinated [strict verification workflow](../../My32Blit_C_Tools/docs/verification.md) for fresh firmware/template builds, maintained host/ARM regressions, incremental build checks and emitted package validation.

From this repository:

```powershell
& ../My32Blit_C_Tools/.venv/Scripts/python.exe -B ../My32Blit_C_Tools/verify_workspace.py --strict
```

The equivalent preset flow is `cmake --preset MinSizeRel`, `cmake --build --preset MinSizeRel`, and `ctest --preset MinSizeRel`. CTest starts fresh verification sub-builds. The full gate fails on errors, remaining expected failures or skipped checks; tools-only runs are an intentional subset.

Current P5 host evidence: all 69 checks pass; the maintained consumer workflow builds all 33 examples and Doom/Prince. See [P5 release/device status](15_phase5_release.md). Reports retain all build warnings/errors and diagnostic data; verification never flashes or deploys to the SD card.
