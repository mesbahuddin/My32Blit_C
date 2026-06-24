# Find Python interpreter
find_package(Python3 REQUIRED COMPONENTS Interpreter)

# If virtualenv is active, prefer it
find_program(VIRTUALENV virtualenv)
if(VIRTUALENV AND DEFINED ENV{VIRTUAL_ENV})
    set(Python3_FIND_VIRTUALENV FIRST)
    unset(Python3_EXECUTABLE)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
endif()

if(Python3_FOUND)
    set(Python_EXECUTABLE ${Python3_EXECUTABLE})
    message(STATUS "Found Python: ${Python_EXECUTABLE}")
endif()
