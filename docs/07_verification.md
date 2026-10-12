# Baseline verification

Use the coordinated [Phase 0 verification workflow](../../My32Blit_C_Tools/docs/verification.md) for a fresh firmware/template build and offline tools regressions.

```powershell
& ../My32Blit_C_Tools/.venv/Scripts/python.exe -B ../My32Blit_C_Tools/verify_workspace.py
```

The command resolves repository paths from its own location and writes timestamped results under this repository's ignored `build/verification/` directory. Expected regressions are reported separately; use `--strict` when a defect-free gate is required. Verification does not flash hardware.
