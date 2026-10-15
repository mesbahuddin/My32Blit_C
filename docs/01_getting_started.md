# Build and setup

Keep SDK, Tools and Boilerplate in adjacent folders named `My32Blit_C`, `My32Blit_C_Tools`, and `My32Blit_C_Boilerplate`. The complete workflow is verified on Windows with Python 3.14.3, CMake 4.3.1, Ninja 1.13.2 and GNU Tools for STM32 GCC 14.3.1. CMake requires 3.22+, Python requires 3.12+; those minimum versions and other operating systems are not certified configurations.

From the workspace root:

```powershell
python -m venv My32Blit_C_Tools/.venv
& My32Blit_C_Tools/.venv/Scripts/python.exe -m pip install -r My32Blit_C_Tools/requirements-verified.txt
```

Run configure/build/test presets from their project directory:

```powershell
Push-Location My32Blit_C
cmake --preset MinSizeRel
cmake --build --preset MinSizeRel
ctest --preset MinSizeRel
Pop-Location
Push-Location My32Blit_C_Boilerplate
cmake --preset MinSizeRel
cmake --build --preset MinSizeRel
Pop-Location
```

The firmware emits ELF/BIN/HEX; the template emits `build/MinSizeRel/my_game.elf`, `.bin`, `.map` and `.blit`. Default builds include packaging. To build one package explicitly use `cmake --build <build-dir> --target my_game_package`; building only the executable target requests only the ELF.

Python selection: explicit `-DPython3_EXECUTABLE=C:/path/python.exe`, activated environment, adjacent Tools `.venv` (Windows or POSIX location), then host discovery. Verification explicitly passes its own interpreter. Install the pinned requirements in the interpreter you choose.

The GNU toolchain honors explicit CMake compiler/binutils cache values, supports `CROSS_COMPILER_PREFIX`, the existing `STM32CLT_PATH` environment variable, installed Windows CubeCLT discovery, and PATH. `CMAKE_OBJCOPY` drives binary generation. `TOOLS_DIR` overrides the adjacent tools path. For a compiler change, configure a fresh build directory rather than reusing an incompatible cache.

For another app include `../My32Blit_C/My32Blit_C.cmake`, call `blit_executable(name "game.c;syscalls.c" metadata.yml)` and optionally `blit_assets_yaml(name assets.yml)`. Copy the template's bounded `syscalls.c`; do not substitute an unbounded `_sbrk`.

[Full verification](../../My32Blit_C_Tools/docs/verification.md) builds fresh firmware/template sources and runs the maintained host/ARM checks. On this Codex host ARM tools require the approved external execution path because of a Windows sandbox DLL relocation failure.

Validate a package before deployment with `python My32Blit_C_Tools/blit.py validate path/to/game.blit --offset 65536`. Copy validated packages to `/games` on the handheld SD card. Hold MENU for about two seconds in the launcher to enter/leave USB storage; safely eject from Windows before leaving storage mode. The ST-LINK volume is separate from the handheld SD volume.
