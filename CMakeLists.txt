cmake_minimum_required(VERSION 3.14)
project(lob_simulator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra -O2)

# Core library (order book, matching engine, parser)
add_library(lob_core STATIC
    src/order_book.cpp
    src/matching_engine.cpp
    src/lobster_parser.cpp
)
target_include_directories(lob_core PUBLIC include)

# Simple CLI executable (no dependencies)
add_executable(lob_simulator src/main.cpp)
target_link_libraries(lob_simulator PRIVATE lob_core)

# Fetch FTXUI for TUI
include(FetchContent)
FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/ftxui
    GIT_TAG v5.0.0
)
FetchContent_MakeAvailable(ftxui)

# TUI library
add_library(lob_tui STATIC
    src/trade_log.cpp
    src/tui/tui_dashboard.cpp
    src/tui/panels.cpp
)
target_include_directories(lob_tui PUBLIC include)
target_link_libraries(lob_tui PUBLIC
    lob_core
    ftxui::screen
    ftxui::dom
    ftxui::component
)

# TUI executable
add_executable(lob_simulator_tui src/main_tui.cpp)
target_link_libraries(lob_simulator_tui PRIVATE lob_tui)

# Tests
enable_testing()

add_executable(test_basic_matching tests/test_basic_matching.cpp)
target_link_libraries(test_basic_matching PRIVATE lob_core)
add_test(NAME basic_matching COMMAND test_basic_matching)

add_executable(test_invariants tests/test_invariants.cpp)
target_link_libraries(test_invariants PRIVATE lob_core)
add_test(NAME invariants COMMAND test_invariants)

add_executable(test_lobster_replay tests/test_lobster_replay.cpp)
target_link_libraries(test_lobster_replay PRIVATE lob_core)
add_test(NAME lobster_replay COMMAND test_lobster_replay)

# Benchmark
add_executable(benchmark benchmarks/benchmark.cpp)
target_link_libraries(benchmark PRIVATE lob_core)
target_compile_options(benchmark PRIVATE -O3)
