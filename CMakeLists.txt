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

# Compiler flags shared by every target (warnings on, -O3 for Release builds)
function(vchess_configure_target target)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra>
        $<$<AND:$<CXX_COMPILER_ID:GNU,Clang,AppleClang>,$<CONFIG:Release>>:-O3>
    )
endfunction()

# Everything except main.cpp lives in a static library so the engine and tests share one build
add_library(vchess_core STATIC
    src/board.cpp
    src/movegen.cpp
    src/search.cpp
    src/eval.cpp
    src/uci.cpp
)
vchess_configure_target(vchess_core)

add_executable(chess_engine src/main.cpp)
target_link_libraries(chess_engine PRIVATE vchess_core)
vchess_configure_target(chess_engine)

# Perft & tactical unit tests (plain C++, no external framework)
add_executable(vchess_tests tests/perft_tests.cpp)
target_link_libraries(vchess_tests PRIVATE vchess_core)
vchess_configure_target(vchess_tests)

enable_testing()
add_test(
    NAME uci_smoke_test
    COMMAND ${CMAKE_COMMAND}
        -DENGINE_EXE=$<TARGET_FILE:chess_engine>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/uci_smoke.cmake
)
add_test(NAME perft_tactical_tests COMMAND vchess_tests)
set_tests_properties(perft_tactical_tests PROPERTIES TIMEOUT 120)
