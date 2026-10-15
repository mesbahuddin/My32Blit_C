# Packages, assets and safe QSPI installation

`blit_build.py` converts a linked ELF and its objcopy binary into:

1. `RELO`, little-endian u32 count, then that many u32 absolute QSPI addresses of relocation sites.
2. The game image, beginning with the 28-byte `BLIT` header: magic, render/tick/init/end u32 words, device u8 plus three reserved bytes, API major/minor u16.
3. Optional `BLITMETA`: eight-byte marker, u16 payload length, then checksum/date/text/category/filetype fields and embedded icon/splash sprites.

`end` is an address, so image length is `end - 0x90000000`. Entry points are Thumb addresses inside the image. The metadata checksum is IEEE CRC32 over the unrelocated game image. The packager emits current local build time in metadata; packages are not promised bit-for-bit reproducible across builds. Ordering and symbol naming are deterministic. Legacy metadata-only checksums are identified by the inspector; they provide less executable integrity evidence.

Relocations are unique, sorted, aligned, in-image ABS32/TARGET1 references whose values point into the QSPI image, plus supported pointer tables. RAM pointers must not be shifted. VMA-to-LMA translation handles initialized RAM sections; startup load-base symbols have their own installation-offset handling. Unsupported MOVW/MOVT flash references and relative RAM-to-flash references fail packaging. Nonzero installs require all four header pointer relocations. See `blit_build.py`, `blit.py`, `flash_installer.c` and the maintained ARM/package fixtures.

Validate with `blit.py inspect` or `validate` and an optional `--offset` (0, 65536 and 131072 are covered). A legacy package without RELO can be recognized, but cannot acquire missing relocation correctness by installing it elsewhere.

The firmware bounds all package counts/sizes/destinations and fixed reads before erasure, including the 8 MiB app partition and 64 KiB erase alignment. It uses bounded scratch storage and streams relocation processing. Every storage operation must propagate failure; a failed installation must not be considered executable. The launcher displays verification/install failure and remains available for recovery.

Cache records `/settings/qspi08.dat` and `qspi16.dat` contain five little-endian u32 fields: magic `0x33484351`, partition offset, source length, full-file CRC32, record CRC32. A record is committed only after flash verification. Old, invalid, truncated or content-changed source files force validation/recache; source header equality is insufficient.

QSPI erase/program temporarily disables mapped access. Only the resident installer/cache service may perform this transition while app code/audio callbacks are quiesced. Never erase/program QSPI directly from active XIP app code or an interrupt. App cache calls are allowed only by the firmware's controlled launch context and approved partition rules. After failure, return to the launcher, restore a valid SD source and retry; retain SD assets/settings and a known-good firmware binary for recovery. Do not enable `BLIT_STORAGE_SELF_TEST` in a release: it is a destructive diagnostic that uses controlled fixtures and restores the WAD. The P3 evidence covers controlled copy aborts and SD removal/reinsert, not physical power interruption.

## Asset formats

`SPRITE` is six ASCII bytes, two bytes `RW`/`PK`/`RL`, u32 total size, u16 width/height, format u8 (2), palette count u8 (0 means 256), RGBA palette entries and encoded pixels. Dimensions are positive and at most 32767. RW stores one palette index per pixel. PK packs indices MSB-first using `max(1, ceil(log2(palette_count)))` bits. RL uses a one-bit run flag, optional eight-bit count-minus-one, then one packed index. Only final-byte zero padding is valid. Counts, indices, runs, lengths and allocation failures are checked by the bounded decoder.

`blit_surface_load_sized` borrows palette/RW pixels and owns allocated PK/RL decoded pixels. Keep source bytes alive; call `blit_surface_unload` before reloading or releasing an owned surface. The unsized loader is for trusted embedded data, not untrusted SD/network bytes.

`MTMX` has a 16-byte header (`<4sHHHHHH>`: marker, header length, flags, empty index, width, height, layer count), followed by layer-ordered 8/16-bit tile indices and optional transform bytes. TMX input currently requires CSV tile layers sorted by layer ID. Flag bit 0 selects 16-bit indices; bit 1 includes transforms. Empty tiles use the requested index; other GIDs become zero-based, with the high transform bits preserved separately. External TSX/images are not read by this converter: list the actual image assets separately in YAML.

`FONT` contains the marker, u8 character count/width/height/vertical spacing, character widths and glyph data. Image/TrueType builders and fixture round trips define the exact layout. Fonts and palettes are direct build inputs, and edits must trigger asset regeneration.
