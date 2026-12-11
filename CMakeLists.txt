cmake_minimum_required(VERSION 3.16)

project(
    VChess
    VERSION 1.0.0
    DESCRIPTION "Bitboard-based UCI chess engine in C++17"
    LANGUAGES CXX
)

# Default to Release builds for single-config generators (Ninja, Unix/MinGW Makefiles)
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(chess_engine
    src/main.cpp
    src/board.cpp
    src/movegen.cpp
    src/search.cpp
    src/eval.cpp
    src/uci.cpp
)

target_include_directories(chess_engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

target_compile_options(chess_engine PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra>
    $<$<AND:$<CXX_COMPILER_ID:GNU,Clang,AppleClang>,$<CONFIG:Release>>:-O3>
)

enable_testing()
add_test(
    NAME uci_smoke_test
    COMMAND ${CMAKE_COMMAND}
        -DENGINE_EXE=$<TARGET_FILE:chess_engine>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/uci_smoke.cmake
)
