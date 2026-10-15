# 32Blit C SDK Helper
# This file provides the blit_executable() function to simplify game builds

get_filename_component(SDK_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(ENGINE_DIR ${SDK_DIR}/src/sdk/engine)
set(STANDALONE_DIR ${SDK_DIR}/standalone)
if(NOT DEFINED TOOLS_DIR)
    get_filename_component(TOOLS_DIR "${SDK_DIR}/../My32Blit_C_Tools" ABSOLUTE)
endif()
get_filename_component(TOOLS_DIR "${TOOLS_DIR}" ABSOLUTE)
include("${CMAKE_CURRENT_LIST_DIR}/tools/python.cmake")
if(NOT CMAKE_OBJCOPY)
    find_program(CMAKE_OBJCOPY NAMES arm-none-eabi-objcopy REQUIRED)
endif()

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
        ${ENGINE_DIR}/core/diagnostics.c
        ${SDK_DIR}/src/utils/logger/logger.c
    )

    # Standalone file/save/output services are mediated by api_bridge.c.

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

    # Linker-script edits must relink; metadata edits only repackage.
    set_property(TARGET ${TARGET_NAME} APPEND PROPERTY LINK_DEPENDS "${SDK_DIR}/src/sdk/app.ld")
    get_filename_component(METADATA_FILE "${METADATA_FILE}" ABSOLUTE)
    set(package_manifest "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}_package.cmake")
    blit_generate_manifest("${METADATA_FILE}" "${package_manifest}" "${CMAKE_CURRENT_BINARY_DIR}" metadata)
    include("${package_manifest}")
    set(bin "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.bin")
    set(package "${CMAKE_CURRENT_BINARY_DIR}/${TARGET_NAME}.blit")
    add_custom_command(OUTPUT "${bin}"
        COMMAND "${CMAKE_OBJCOPY}" -O binary -S "$<TARGET_FILE:${TARGET_NAME}>" "${bin}"
        DEPENDS ${TARGET_NAME}
        VERBATIM)
    add_custom_command(OUTPUT "${package}"
        COMMAND "${PYTHON_EXEC}" "${TOOLS_DIR}/blit_build.py" relocs
            --elf-file "$<TARGET_FILE:${TARGET_NAME}>" --bin-file "${bin}"
            --output "${package}" --metadata "${METADATA_FILE}"
        DEPENDS "${bin}" ${TARGET_NAME} "${package_manifest}" ${ASSET_DEPENDS}
        COMMENT "Packaging ${TARGET_NAME}.blit"
        VERBATIM)
    add_custom_target(${TARGET_NAME}_package ALL DEPENDS "${package}")
endfunction()

# Configure failures must stop immediately instead of including stale outputs.
function(blit_generate_manifest CONFIG OUTPUT DEST MODE)
    execute_process(COMMAND "${PYTHON_EXEC}" "${TOOLS_DIR}/blit_cmake.py"
        --config "${CONFIG}" --cmake "${OUTPUT}" --output-dir "${DEST}" --mode "${MODE}"
        RESULT_VARIABLE result ERROR_VARIABLE error)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Dependency scan failed for ${CONFIG}: ${error}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        "${CONFIG}" "${TOOLS_DIR}/blit_cmake.py")
endfunction()

function(blit_assets_yaml TARGET CONFIG_FILE)
    cmake_parse_arguments(ARG "COMPRESS" "OUTPUT_DIR" "" ${ARGN})
    get_filename_component(CONFIG_FILE "${CONFIG_FILE}" ABSOLUTE)
    if(NOT ARG_OUTPUT_DIR)
        set(ARG_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/assets")
    endif()
    get_filename_component(ARG_OUTPUT_DIR "${ARG_OUTPUT_DIR}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_BINARY_DIR}")
    set(manifest "${CMAKE_CURRENT_BINARY_DIR}/${TARGET}_assets.cmake")
    blit_generate_manifest("${CONFIG_FILE}" "${manifest}" "${ARG_OUTPUT_DIR}" assets)
    include("${manifest}")
    set(compress_flag "")
    if(ARG_COMPRESS)
        set(compress_flag --compress)
    endif()
    set(budget_report "${ARG_OUTPUT_DIR}/${TARGET}_asset_budget.json")
    list(APPEND ASSET_OUTPUTS "${budget_report}")
    add_custom_command(OUTPUT ${ASSET_OUTPUTS}
        COMMAND "${PYTHON_EXEC}" "${TOOLS_DIR}/blit_assets.py"
            --config "${CONFIG_FILE}" --output "${ARG_OUTPUT_DIR}" --report "${budget_report}" ${compress_flag}
        DEPENDS "${manifest}" ${ASSET_DEPENDS}
        COMMENT "Building assets for ${TARGET}"
        VERBATIM)
    add_custom_target(${TARGET}_assets DEPENDS ${ASSET_OUTPUTS})
    add_dependencies(${TARGET} ${TARGET}_assets)
    foreach(output IN LISTS ASSET_OUTPUTS)
        if(output MATCHES "\\.c$")
            target_sources(${TARGET} PRIVATE "${output}")
        endif()
    endforeach()
    target_include_directories(${TARGET} PRIVATE "${ARG_OUTPUT_DIR}")
endfunction()

# Opt in only for projects using the standard newlib allocator. Custom pool
# wrappers (for example Prince) retain ownership of their own allocation path.
function(blit_track_allocations TARGET)
    target_sources(${TARGET} PRIVATE "${STANDALONE_DIR}/diagnostic_alloc.c")
    target_link_options(${TARGET} PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc)
endfunction()
