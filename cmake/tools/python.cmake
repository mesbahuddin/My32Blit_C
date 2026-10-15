
# Explicit override, activated environment, adjacent Tools venv, host discovery.
set(Python3_FIND_VIRTUALENV FIRST)
if(NOT Python3_EXECUTABLE AND NOT DEFINED ENV{VIRTUAL_ENV})
    foreach(candidate IN ITEMS
        "${CMAKE_CURRENT_LIST_DIR}/../../../My32Blit_C_Tools/.venv/Scripts/python.exe"
        "${CMAKE_CURRENT_LIST_DIR}/../../../My32Blit_C_Tools/.venv/bin/python")
        if(EXISTS "${candidate}")
            get_filename_component(Python3_EXECUTABLE "${candidate}" ABSOLUTE)
            break()
        endif()
    endforeach()
endif()
find_package(Python3 3.12 REQUIRED COMPONENTS Interpreter)
# Compatibility names for older SDK consumers.
set(Python_EXECUTABLE "${Python3_EXECUTABLE}")
set(PYTHON_EXEC "${Python3_EXECUTABLE}")
