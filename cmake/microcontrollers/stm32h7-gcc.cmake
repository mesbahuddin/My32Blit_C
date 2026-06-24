# Set linker script
set(LINKER_SCRIPT
    ${CMAKE_CURRENT_LIST_DIR}/../../STM32H750VBTX_FLASH.ld
)
if(NOT EXISTS ${LINKER_SCRIPT})
    message(FATAL_ERROR "Linker script \"${LINKER_SCRIPT}\" does not exist!")
endif()

# Set microcontroller-specific compiler flags for STM32H7
set(MCU_FLAGS
    "-mcpu=cortex-m7"
    "-mthumb"
    "-mfpu=fpv5-d16"
    "-mfloat-abi=hard"
)

# Set assembler flags
set(ASM_FLAGS
    "-x assembler-with-cpp"
)

# Set C compiler flags
set(C_FLAGS
    "-MMD"
    "-MP"
)

# Set CXX compiler flags
set(CXX_FLAGS
    "-fno-rtti"
    "-fno-exceptions"
    "-fno-threadsafe-statics"
)

# Set common compiler flags (Standard warnings only, as requested)
set(COMMON_FLAGS
    "-Wall"
    "-Wextra"
    "-pedantic"
    "-fdata-sections"
    "-ffunction-sections"
    "-fsingle-precision-constant"
)

# Set linker flags
set(LINKER_FLAGS
    "-T${LINKER_SCRIPT}"
    "-specs=nano.specs"
    "-specs=nosys.specs"
    "-Wl,-Map=${CMAKE_PROJECT_NAME}.map,--cref"
    "-Wl,--gc-sections"
    "-Wl,--start-group -lc -lm -Wl,--end-group"
    "-Wl,--print-memory-usage"
)

# Enable link time optimization for MinSizeRel builds
if(CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    list(APPEND C_FLAGS
        "-flto"
    )
    list(APPEND LINKER_FLAGS
        "-flto"
    )
endif()

# For all languages:
# Specify the compiler flags and join all flags into one string
set(CMAKE_ASM_FLAGS ${ASM_FLAGS} ${MCU_FLAGS} ${C_FLAGS} ${COMMON_FLAGS})
list(JOIN CMAKE_ASM_FLAGS " " CMAKE_ASM_FLAGS)

set(CMAKE_C_FLAGS   ${MCU_FLAGS} ${C_FLAGS} ${COMMON_FLAGS})
list(JOIN CMAKE_C_FLAGS " " CMAKE_C_FLAGS)

set(CMAKE_CXX_FLAGS ${MCU_FLAGS} ${C_FLAGS} ${CXX_FLAGS} ${COMMON_FLAGS})
list(JOIN CMAKE_CXX_FLAGS " " CMAKE_CXX_FLAGS)

# Specify the linker flags and join all flags into one string
set(CMAKE_EXE_LINKER_FLAGS  ${MCU_FLAGS} ${LINKER_FLAGS})
list(JOIN CMAKE_EXE_LINKER_FLAGS " " CMAKE_EXE_LINKER_FLAGS)
