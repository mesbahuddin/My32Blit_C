# My32Blit_C Master CMake Helper
# Include this file in your game project's CMakeLists.txt

include("${CMAKE_CURRENT_LIST_DIR}/cmake/32blit-sdk.cmake")

function(blit_assets_yaml TARGET_NAME YAML_FILE)
    get_filename_component(YAML_ABS_PATH ${YAML_FILE} ABSOLUTE)
    get_filename_component(YAML_DIR ${YAML_ABS_PATH} DIRECTORY)
    
    # We'll assume the target output name matches the project name or can be derived
    set(ASSET_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/assets")
    file(MAKE_DIRECTORY ${ASSET_OUT_DIR})

    # Read yaml to find output files (simple parse)
    file(READ ${YAML_ABS_PATH} YAML_CONTENT)
    # Extract names ending in .c, .cpp or .h
    string(REGEX MATCHALL "([a-zA-Z0-9_/-]+\\.(c|cpp|h))" OUT_FILES_EXTRACTED "${YAML_CONTENT}")
    
    set(GENERATED_SOURCES "")
    foreach(OUT_FILE ${OUT_FILES_EXTRACTED})
        list(APPEND GENERATED_SOURCES "${ASSET_OUT_DIR}/${OUT_FILE}")
    endforeach()

    message(STATUS "DEBUG: GENERATED_SOURCES for ${TARGET_NAME}: ${GENERATED_SOURCES}")

    add_custom_command(
        OUTPUT ${GENERATED_SOURCES}
        COMMAND ${PYTHON_EXEC} ${TOOLS_DIR}/blit_assets.py --config ${YAML_ABS_PATH} --output ${ASSET_OUT_DIR}
        WORKING_DIRECTORY ${YAML_DIR}
        DEPENDS ${YAML_ABS_PATH}
        COMMENT "Processing assets from ${YAML_FILE}"
        VERBATIM
    )

    target_sources(${TARGET_NAME} PRIVATE ${GENERATED_SOURCES})
    set_source_files_properties(${GENERATED_SOURCES} PROPERTIES LANGUAGE C)
    target_include_directories(${TARGET_NAME} PRIVATE ${ASSET_OUT_DIR})
endfunction()

function(blit_pack_sfx TARGET_NAME YAML_FILE)
    # SFX packing logic if needed, blit_assets.py handles some of this
endfunction()
