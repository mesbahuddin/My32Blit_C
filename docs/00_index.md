# 32Blit C developer manuals

These manuals describe the source in this workspace. Hardware evidence and limits are recorded by phase; a successful build alone does not establish runtime compatibility.

- [Build and setup](01_getting_started.md)
- [Boot, display, audio and storage](02_architecture.md)
- [RAM and flash ownership](03_memory_map.md)
- [Packages, assets and safe installation](04_blit_format_and_loader.md)
- [API and lifecycle reference](05_api_reference.md)
- [Hardening plan and feature proposals](06_hardening_plan.md)
- [P1 memory evidence](09_phase1_memory.md), [P2 contracts](11_phase2_contracts.md), [P3 storage](13_phase3_storage.md), [P4 saves/outputs](14_phase4_api_saves_outputs.md)
- [P5 build and release status](15_phase5_release.md)

```mermaid
flowchart LR
  Tools[Python tools] --> Assets[C assets]
  Assets --> App[Standalone ELF]
  App --> Package[RELO / BLIT / BLITMETA]
  Package --> SD[SD card / SPI1]
  SD --> Installer[Resident installer]
  Installer --> QSPI[Verified QSPI app]
  QSPI --> Bridge[Standalone API bridge]
  Bridge --> Firmware[Resident firmware services]
  Firmware --> Hardware[Display / TIM6 DAC / inputs / outputs]
```

- [Optional memory/audio diagnostics](16_optional_memory_audio_diagnostics.md)
- [Optional asset budget report](17_optional_asset_budget.md)
- [Optional installer progress and failure screens](18_optional_installer_feedback.md)
- [Feature 15: desktop simulator implementation plan](19_desktop_simulator_plan.md)
