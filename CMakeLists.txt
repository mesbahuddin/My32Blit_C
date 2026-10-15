cmake_minimum_required(VERSION 3.22)

# Include microcontroller-specific parameters (Must be before project() for cross-compilation)
include(cmake/microcontrollers/common.cmake)

# Set the project name
project(My32Blit_C)  

# Enable C, C++, and ASM languages
enable_language(C CXX ASM)

# --- Global settings ---
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) 
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# Define the default build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()
message(NOTICE "Build type: ${CMAKE_BUILD_TYPE}")

# Build options
# Get the number of processors available for parallel tools
include(ProcessorCount)
ProcessorCount(NPROC)

# --- Include Modular CMake Files ---
# Order matters: tool discovery -> MCU settings -> Subdirectories
include(cmake/tools/clang-tools.cmake)
include(cmake/tools/python.cmake)

# Include microcontroller-specific parameters
include(cmake/microcontrollers/stm32h7-gcc.cmake)

# --- Target Execution ---

add_executable(${CMAKE_PROJECT_NAME})
option(BLIT_STORAGE_SELF_TEST "Test-only P3 destructive cache/recovery exercise; restores Doom WAD" OFF)
if(BLIT_STORAGE_SELF_TEST)
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE BLIT_STORAGE_SELF_TEST)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE src/test/hw/test_storage.c)
endif()
set(BLIT_TEST_APP_PATH "" CACHE STRING "Test-only SD package to install/launch automatically at boot")
set(BLIT_TEST_APP_OFFSET "65536" CACHE STRING "Test-only QSPI install offset (64 KiB aligned)")
if(BLIT_TEST_APP_PATH)
    math(EXPR BLIT_TEST_APP_OFFSET_VALUE "${BLIT_TEST_APP_OFFSET}")
    math(EXPR BLIT_TEST_APP_OFFSET_REMAINDER "${BLIT_TEST_APP_OFFSET_VALUE} % 65536")
    if(BLIT_TEST_APP_OFFSET_VALUE LESS 0 OR BLIT_TEST_APP_OFFSET_VALUE GREATER_EQUAL 8388608 OR BLIT_TEST_APP_OFFSET_REMAINDER)
        message(FATAL_ERROR "Test offset must be sector-aligned within the 8 MiB app partition")
    endif()
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        BLIT_TEST_APP_PATH="${BLIT_TEST_APP_PATH}" BLIT_TEST_APP_OFFSET=${BLIT_TEST_APP_OFFSET_VALUE})
endif()

# Add STM32CubeMX generated logic (Drivers and Includes)
add_subdirectory(cmake/stm32cubemx)

# --- Source Definitions ---

# Main application sources
set(APP_SOURCES
    ${PROJECT_SOURCE_DIR}/src/platform/main.c
    ${PROJECT_SOURCE_DIR}/st/system_stm32h7xx.c
    ${PROJECT_SOURCE_DIR}/startup_stm32h750xx.s
)

# Explicit listing for BSP and Utils (no GLOB per cmake-system.md)
set(BSP_SOURCES
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/bsp.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/stm32h7xx_it.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/usart.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/timers.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/leds.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/backlight.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/dma.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/rng.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/spi.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/dma2d.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/ltdc.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/adc.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/i2c_manager.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/quadspi.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/display.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/audio.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/input.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/vibe.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/accelerometer.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/bq24295.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/sd_card_spi.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/brd/sd_card.c
    ${PROJECT_SOURCE_DIR}/ext/fatfs/src/ff.c
    ${PROJECT_SOURCE_DIR}/ext/fatfs/src/diskio.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/core/jpeg_hw.c
    ${PROJECT_SOURCE_DIR}/ext/jpeg_utils/jpeg_utils.c
)

set(USB_SOURCES
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/usb_manager.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/core/usbd_conf.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/core/usbd_desc.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/cdc/usbd_cdc_if.c
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/msc/usbd_storage_if.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Core/Src/usbd_core.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Core/Src/usbd_ctlreq.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Core/Src/usbd_ioreq.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/CDC/Src/usbd_cdc.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/MSC/Src/usbd_msc.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/MSC/Src/usbd_msc_bot.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/MSC/Src/usbd_msc_data.c
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/MSC/Src/usbd_msc_scsi.c
)

set(UTIL_SOURCES
    ${PROJECT_SOURCE_DIR}/src/platform/utils/error_handler.c
    ${PROJECT_SOURCE_DIR}/src/platform/utils/fatfs_port.c
    ${PROJECT_SOURCE_DIR}/src/platform/utils/syscalls.c
    ${PROJECT_SOURCE_DIR}/src/platform/utils/sysmem.c
    ${PROJECT_SOURCE_DIR}/src/utils/logger/log_sink_uart.c
    ${PROJECT_SOURCE_DIR}/src/utils/logger/log_sink_usb.c
    ${PROJECT_SOURCE_DIR}/src/utils/logger/logger.c
)

set(TEST_SOURCES
    ${PROJECT_SOURCE_DIR}/src/test/hw/test_leds.c
    ${PROJECT_SOURCE_DIR}/src/test/hw/test_display.c
    ${PROJECT_SOURCE_DIR}/src/test/unit/test_math.c
    ${PROJECT_SOURCE_DIR}/src/test/hw/test_graphics.c
    ${PROJECT_SOURCE_DIR}/src/test/hw/test_audio.c
)

set(ENGINE_SOURCES
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/types/vec2.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/types/vec3.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/types/mat3.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/types/mat4.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/types/point.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/types/rect.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/math/interpolation.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/math/geometry.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/color.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/surface.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/decode/sprite.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/blend.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/primitive.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/font.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/text.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/tilemap.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/mode7.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/decode/image.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/decode/stb_image_wrapper.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/audio/audio.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/services/save.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core/input.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/services/file.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/flash_installer.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/flash_status.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/flash_cache.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/flash_safety.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/app_launcher.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/system/app_manager.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core/engine.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core/diagnostics.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core/api.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/services/timer.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/services/tween.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/services/particle.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/audio/wav_stream.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/audio/mp3_stream.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core/profiler.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/services/menu.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/system/menu_system.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/metadata.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/game_browser.c
    ${PROJECT_SOURCE_DIR}/src/apps/launcher/launcher_menu.c
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core/power.c
)

set(ENGINE_APPS
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_calibration.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_input.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_audio.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_graphics.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_storage.c
    ${PROJECT_SOURCE_DIR}/src/apps/demos/snake.c
    ${PROJECT_SOURCE_DIR}/src/apps/demos/integration_demo.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_tilemap.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_mode7.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_vfx.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_audio_stream.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_rng.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_jpeg.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_ui.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_screen_modes.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_battery.c
    ${PROJECT_SOURCE_DIR}/src/test/diagnostics/test_new_apis.c
)

# Combine all sources
target_sources(${CMAKE_PROJECT_NAME} PRIVATE 
    ${APP_SOURCES}
    ${ENGINE_APPS}
    ${BSP_SOURCES}
    ${UTIL_SOURCES}
    ${TEST_SOURCES}
    ${ENGINE_SOURCES}
    ${USB_SOURCES}
)

# --- Include Paths ---

# Application include paths
set(APP_INCLUDES
    ${PROJECT_SOURCE_DIR}/src/platform/bsp
    ${PROJECT_SOURCE_DIR}/src/platform/utils
    ${PROJECT_SOURCE_DIR}/src/utils
    ${PROJECT_SOURCE_DIR}/src/test
    ${PROJECT_SOURCE_DIR}/src/test/hw
    ${PROJECT_SOURCE_DIR}/src/sdk
    ${PROJECT_SOURCE_DIR}/src/sdk/engine
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/core
    ${PROJECT_SOURCE_DIR}/src/apps/launcher
    ${PROJECT_SOURCE_DIR}/ext/fatfs/src
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Core/Inc
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/CDC/Inc
    ${PROJECT_SOURCE_DIR}/st/STM32_USB_Device_Library/Class/MSC/Inc
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/core
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/cdc
    ${PROJECT_SOURCE_DIR}/src/platform/bsp/usb/msc
    ${PROJECT_SOURCE_DIR}/src/sdk/engine/graphics/decode
    ${PROJECT_SOURCE_DIR}/ext/jpeg_utils
)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${APP_INCLUDES})

# --- Link Libraries ---

# Link to CubeMX drivers and toolchain libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    PRIVATE
    stm32cubemx
    STM32_Drivers
    m
)

# --- Post-Build Steps ---

# Generate size information
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
)

# Generate binary output
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.bin
)

# Generate hex output
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
)

# --- Quality Tools Targets ---

# Formatting (clang-format)
if(CLANG_FORMAT AND Python_EXECUTABLE)
    add_custom_target(run-format
        COMMAND ${Python_EXECUTABLE} ${PROJECT_SOURCE_DIR}/script/clang_format.py
                --style=file
                --executable=${CLANG_FORMAT}
                ${PROJECT_SOURCE_DIR}/src
        COMMENT "Running clang-format on project sources..."
    )

    add_custom_target(check-format
        COMMAND ${Python_EXECUTABLE} ${PROJECT_SOURCE_DIR}/script/clang_format.py
                --check
                --style=file
                --executable=${CLANG_FORMAT}
                ${PROJECT_SOURCE_DIR}/src
        COMMENT "Checking source code formatting..."
    )
endif()

# Static Analysis (Clang-Tidy)
if(CLANG_TIDY)
    # Prepare definitions and includes for clang-tidy
    set(CLANG_TIDY_DEFINES 
        STM32H750xx USE_HAL_DRIVER USE_PWR_LDO_SUPPLY
        $<IF:$<CONFIG:Debug>,DEBUG,NDEBUG>
    )
    set(CLANG_TIDY_INCLUDES ${APP_INCLUDES})
    
    list(TRANSFORM CLANG_TIDY_DEFINES PREPEND -D)
    list(TRANSFORM CLANG_TIDY_INCLUDES PREPEND -I)
    list(TRANSFORM CLANG_TIDY_SYSTEM_INCLUDES PREPEND -isystem)

    add_custom_target(tidy
        COMMAND ${CLANG_TIDY}
                ${CLANG_TIDY_ARGS}
                ${BSP_SOURCES}
                ${UTIL_SOURCES}
                ${PROJECT_SOURCE_DIR}/src/platform/main.c
                --
                ${CLANG_TIDY_EXTRA_ARGS}
                ${CLANG_TIDY_DEFINES}
                ${CLANG_TIDY_INCLUDES}
                ${CLANG_TIDY_SYSTEM_INCLUDES}
        COMMENT "Running clang-tidy analysis..."
    )
endif()

# Optional: CppCheck + MISRA C
find_program(CPPCHECK_EXE "cppcheck")
if(CPPCHECK_EXE)
    set(CPPCHECK_BUILD_DIR ${CMAKE_BINARY_DIR}/cppcheck)
    file(MAKE_DIRECTORY ${CPPCHECK_BUILD_DIR})
    
    add_custom_target(cppcheck
        COMMAND ${CPPCHECK_EXE}
                --project=${CMAKE_BINARY_DIR}/compile_commands.json
                --cppcheck-build-dir=${CPPCHECK_BUILD_DIR}
                --enable=all
                --inline-suppr
                --addon=${PROJECT_SOURCE_DIR}/lint/misra.json
                -j${NPROC}
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Running cppcheck with MISRA C 2012 checks..."
    )
endif()

# Documentation (Doxygen)
find_program(DOXYGEN_EXE "doxygen")
if(DOXYGEN_EXE)
    add_custom_target(doxygen
        COMMAND ${DOXYGEN_EXE} ${PROJECT_SOURCE_DIR}/docs/doxygen/Doxyfile
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Generating documentation..."
    )
endif()

# Cleanup settings
set_property(TARGET ${CMAKE_PROJECT_NAME} APPEND PROPERTY ADDITIONAL_CLEAN_FILES
    ${CMAKE_PROJECT_NAME}.map
    ${CMAKE_PROJECT_NAME}.bin
    ${CMAKE_PROJECT_NAME}.hex
)

  

# CTest performs the maintained strict gate in fresh directories.
include(CTest)
if(BUILD_TESTING)
    add_test(NAME workspace-strict
        COMMAND "${Python_EXECUTABLE}" -B "${PROJECT_SOURCE_DIR}/../My32Blit_C_Tools/verify_workspace.py"
            --strict --build-root "${CMAKE_BINARY_DIR}/verification")
endif()
