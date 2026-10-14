# 32Blit C SDK Helper
# This file provides the blit_executable() function to simplify game builds

set(SDK_DIR ${CMAKE_CURRENT_LIST_DIR}/..)
set(ENGINE_DIR ${SDK_DIR}/src/sdk/engine)
set(STANDALONE_DIR ${SDK_DIR}/standalone)
if(NOT DEFINED TOOLS_DIR)
    set(TOOLS_DIR ${SDK_DIR}/../My32Blit_C_Tools)
endif()
set(PYTHON_EXEC ${TOOLS_DIR}/.venv/Scripts/python.exe)

function(blit_executable TARGET_NAME SOURCES METADATA_FILE)
    # 1. Add the executable with startup and API bridge
    add_executable(${TARGET_NAME}
        ${STANDALONE_DIR}/startup_user.S
        ${STANDALONE_DIR}/api_bridge.c
        ${SOURCES}
        ${ENGINE_DIR}/types/vec2.c
        ${ENGINE_DIR}/types/vec3.c
        ${ENGINE_DIR}/types/mat3.c
        ${ENGINE_DIR}/types/mat4.c
        ${ENGINE_DIR}/types/point.c
        ${ENGINE_DIR}/types/rect.c
        ${ENGINE_DIR}/math/interpolation.c
        ${ENGINE_DIR}/math/geometry.c
        ${ENGINE_DIR}/graphics/color.c
        ${ENGINE_DIR}/graphics/surface.c
        ${ENGINE_DIR}/graphics/decode/sprite.c
        ${ENGINE_DIR}/graphics/blend.c
        ${ENGINE_DIR}/graphics/primitive.c
        ${ENGINE_DIR}/graphics/font.c
        ${ENGINE_DIR}/graphics/text.c
        ${ENGINE_DIR}/graphics/tilemap.c
        ${ENGINE_DIR}/graphics/mode7.c
        ${ENGINE_DIR}/audio/audio.c
        ${ENGINE_DIR}/services/tween.c
        ${ENGINE_DIR}/services/timer.c
        ${ENGINE_DIR}/services/particle.c
        ${ENGINE_DIR}/core/input.c
        ${SDK_DIR}/src/utils/logger/logger.c
    )

    # NOTE: engine/save.c is NOT linked — it depends on file.c and app_manager.c
    #       which require FatFS and BSP (firmware-only). Standalone apps don't
    #       have file I/O through the engine.

    # 2. Set CPU/FPU Flags for both compiler and linker
    set(CPU_FLAGS -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard)
    list(JOIN CPU_FLAGS " " CPU_FLAGS_STR)

    target_compile_options(${TARGET_NAME} PRIVATE
        ${CPU_FLAGS}
        -Wall -Wextra -O3 -ffunction-sections -fdata-sections
        -fsingle-precision-constant
        -mno-pic-data-is-text-relative -mno-single-pic-base
        -DBLIT_APP_BUILD
        -DTARGET_32BLIT_HW
    )

    # 3. Include Directories
    target_include_directories(${TARGET_NAME} PRIVATE
        ${SDK_DIR}/src/sdk
        ${SDK_DIR}/src/utils
        ${ENGINE_DIR}
        ${ENGINE_DIR}/core
        ${ENGINE_DIR}/services
        ${SDK_DIR}/src
        ${SDK_DIR}/standalone
    )

    # 4. Linker Settings
    #
    # -T app.ld        : linker script (memory layout, _flash_end, __api_start, .game_header)
    # --emit-relocs    : preserve relocations for firmware .blit loader
    # -nostartfiles    : don't link default C startup (we provide our own)
    # -specs=nano.specs: use newlib-nano (smaller libc)
    # -u sprintf       : pull in sprintf from nano.specs
    # -u do_init       : ensure entry point is pulled in (defined weak in .S)
    set_target_properties(${TARGET_NAME} PROPERTIES
        LINK_FLAGS "${CPU_FLAGS_STR} -T ${SDK_DIR}/src/sdk/app.ld -nostartfiles -Wl,--emit-relocs -Wl,--gc-sections -Wl,-u,sprintf -Wl,-u,do_init -Wl,-Map=${TARGET_NAME}.map"
    )

    target_link_libraries(${TARGET_NAME} PRIVATE c m gcc)

    # 5. Post-Build: Bin and .blit generation
    add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
        COMMAND arm-none-eabi-objcopy -O binary -S $<TARGET_FILE:${TARGET_NAME}> ${TARGET_NAME}.bin
        COMMAND ${PYTHON_EXEC} ${TOOLS_DIR}/blit_build.py relocs --elf-file $<TARGET_FILE:${TARGET_NAME}> --bin-file ${TARGET_NAME}.bin --output ${TARGET_NAME}.blit --metadata ${METADATA_FILE}
        COMMENT "Building ${TARGET_NAME}.bin and ${TARGET_NAME}.blit"
        VERBATIM
    )
endfunction()

# Function to build assets from YAML configuration with dependency tracking
function(blit_assets_yaml TARGET CONFIG_FILE)
    cmake_parse_arguments(ARG "COMPRESS" "OUTPUT_DIR" "" ${ARGN})

    if(NOT ARG_OUTPUT_DIR)
        set(ARG_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    endif()

    # Resolve CONFIG_FILE to absolute path
    if(IS_ABSOLUTE ${CONFIG_FILE})
        set(CONFIG_FILE_ABS "${CONFIG_FILE}")
    else()
        set(CONFIG_FILE_ABS "${CMAKE_CURRENT_SOURCE_DIR}/${CONFIG_FILE}")
    endif()
    
    set(ASSET_CMAKE_FILE ${CMAKE_CURRENT_BINARY_DIR}/${TARGET}_assets.cmake)
    
    # Generate CMake dependency file at configure time
    # (must exist before include() runs)
    execute_process(
        COMMAND ${PYTHON_EXEC} ${TOOLS_DIR}/blit_cmake.py
            --config ${CONFIG_FILE_ABS}
            --cmake ${ASSET_CMAKE_FILE}
            --output-dir ${ARG_OUTPUT_DIR}
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    
    # Include the generated cmake file to get ASSET_DEPENDS and ASSET_OUTPUTS
    include(${ASSET_CMAKE_FILE})
    
    # Build compress flag
    if(ARG_COMPRESS)
        set(COMPRESS_FLAG --compress)
    else()
        set(COMPRESS_FLAG "")
    endif()
    
    # Build assets with dependency tracking
    add_custom_command(
        OUTPUT ${ASSET_OUTPUTS}
        COMMAND ${PYTHON_EXEC} ${TOOLS_DIR}/blit_assets.py
            --config ${CONFIG_FILE_ABS}
            --output ${ARG_OUTPUT_DIR}
            ${COMPRESS_FLAG}
        DEPENDS ${ASSET_DEPENDS} ${CONFIG_FILE}
        COMMENT "Building assets for ${TARGET}"
        VERBATIM
    )
    
    # Create a custom target that depends on the outputs
    add_custom_target(${TARGET}_assets ALL DEPENDS ${ASSET_OUTPUTS})
    
    # Make the main target depend on the assets
    add_dependencies(${TARGET} ${TARGET}_assets)

    # Add generated .c files to the target's sources so LTO doesn't strip them
    foreach(OUT_FILE ${ASSET_OUTPUTS})
        if("${OUT_FILE}" MATCHES "\\.c$")
            set_source_files_properties("${OUT_FILE}" PROPERTIES GENERATED TRUE)
            target_sources(${TARGET} PRIVATE ${OUT_FILE})
        endif()
    endforeach()

    # Add build directory to include path so #include "font_asset.h" works
    target_include_directories(${TARGET} PRIVATE ${ARG_OUTPUT_DIR})
endfunction()

