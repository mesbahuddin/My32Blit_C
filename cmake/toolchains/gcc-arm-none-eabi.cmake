# GCC Arm None Eabi Toolchain
# Ported and enhanced from stm32-project-template-master

set(CMAKE_SYSTEM_NAME               Generic)
set(CMAKE_SYSTEM_VERSION            1)
set(CMAKE_SYSTEM_PROCESSOR          arm)

# Workaround for bare-metal compiler detection
set(CMAKE_TRY_COMPILE_TARGET_TYPE   STATIC_LIBRARY)

set(CROSS_COMPILER_PREFIX           arm-none-eabi)

# --- Toolchain Discovery ---
# Use STM32CLT_PATH environment variable as a hint if defined
if(DEFINED ENV{STM32CLT_PATH})
    file(TO_CMAKE_PATH "$ENV{STM32CLT_PATH}" _clt_path)
    set(CROSS_COMPILER_BIN_PATH "${_clt_path}/GNU-tools-for-STM32/bin")
    set(NINJA_BIN_PATH "${_clt_path}/Ninja/bin")
    
    if(EXISTS ${CROSS_COMPILER_BIN_PATH})
        list(APPEND CMAKE_PREFIX_PATH ${CROSS_COMPILER_BIN_PATH})
        set(CMAKE_PROGRAM_PATH ${CMAKE_PROGRAM_PATH} ${CROSS_COMPILER_BIN_PATH})
    endif()
    
    if(EXISTS ${NINJA_BIN_PATH})
        set(CMAKE_PROGRAM_PATH ${CMAKE_PROGRAM_PATH} ${NINJA_BIN_PATH})
    endif()
endif()

# Find the programs
find_program(CMAKE_C_COMPILER       ${CROSS_COMPILER_PREFIX}-gcc)
find_program(CMAKE_CXX_COMPILER     ${CROSS_COMPILER_PREFIX}-g++)
find_program(CMAKE_ASM_COMPILER     ${CROSS_COMPILER_PREFIX}-gcc)
find_program(CMAKE_LINKER           ${CROSS_COMPILER_PREFIX}-g++)
find_program(CMAKE_OBJCOPY          ${CROSS_COMPILER_PREFIX}-objcopy)
find_program(CMAKE_OBJDUMP          ${CROSS_COMPILER_PREFIX}-objdump)
find_program(CMAKE_SIZE             ${CROSS_COMPILER_PREFIX}-size)
find_program(CMAKE_MAKE_PROGRAM     ninja)

# Ensure suffixes are .elf for bare-metal
set(CMAKE_EXECUTABLE_SUFFIX_ASM     ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C       ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX     ".elf")

# Export the normalized toolchain sysroot path (required for clang-tidy)
if(CMAKE_C_COMPILER)
    execute_process(
        COMMAND ${CMAKE_C_COMPILER} -print-sysroot
        OUTPUT_VARIABLE TOOLCHAIN_SYSROOT
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    # Normalize path if cmake version supports it
    if(COMMAND cmake_path)
        cmake_path(SET TOOLCHAIN_SYSROOT NORMALIZE ${TOOLCHAIN_SYSROOT})
    endif()
endif()

# Toolchain specific link libraries
set(TOOLCHAIN_LINK_LIBRARIES "m")
