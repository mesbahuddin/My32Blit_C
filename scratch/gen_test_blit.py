import struct

# .blit format:
# RELO (4 bytes)
# num_relocs (4 bytes)
# reloc_offsets (num_relocs * 4 bytes)
# app_data ...

QSPI_FLASH_ADDRESS = 0x90000000
BLIT_GAME_MAGIC = 0x54494C42

# Header:
# magic (4)
# render (4)
# tick (4)
# init (4)
# end (4)
# device_id (1)
# unused (3)
# api_major (2)
# api_minor (2)

render_ptr = 0x11111111
tick_ptr = 0x22222222
init_ptr = 0x33333333
end_ptr = QSPI_FLASH_ADDRESS + 0x1000

# Relocations:
# We want to patch render, tick, and init.
# Their offsets in the app data are 4, 8, 12.
# So the absolute addresses in the file (if it were at 0x90000000) are:
# 0x90000004, 0x90000008, 0x9000000C
relocs = [
    QSPI_FLASH_ADDRESS + 4,
    QSPI_FLASH_ADDRESS + 8,
    QSPI_FLASH_ADDRESS + 12
]

header = struct.pack("<I I I I I B 3s H H",
    BLIT_GAME_MAGIC,
    render_ptr,
    tick_ptr,
    init_ptr,
    end_ptr,
    1, # device_id
    b"\x00\x00\x00",
    1, # api_major
    0  # api_minor
)

# App data is header + some padding
app_data = header + b"\x00" * (0x1000 - len(header))

with open("test.blit", "wb") as f:
    f.write(b"RELO")
    f.write(struct.pack("<I", len(relocs)))
    for r in relocs:
        f.write(struct.pack("<I", r))
    f.write(app_data)

print("Generated test.blit")
