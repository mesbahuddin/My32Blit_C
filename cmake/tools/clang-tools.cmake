# Find clang-format and clang-tidy
find_program(CLANG_FORMAT "clang-format")
if(CLANG_FORMAT)
    message(STATUS "Found clang-format: ${CLANG_FORMAT}")
else()
    message(WARNING "clang-format not found!")
endif()

find_program(CLANG_TIDY "clang-tidy")
if(CLANG_TIDY)
    message(STATUS "Found clang-tidy: ${CLANG_TIDY}")
    
    set(CLANG_TIDY_ARGS
        -format-style=file
    )

    set(CLANG_TIDY_EXTRA_ARGS
        -Wall -Wextra -Werror -pedantic
        --target=arm-none-eabi
        --sysroot=${TOOLCHAIN_SYSROOT}
    )
else()
    message(WARNING "clang-tidy not found!")
endif()
