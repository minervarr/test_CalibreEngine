# SPDX-License-Identifier: GPL-3.0-or-later
# test_CalibreEngine: unit tests (Catch2), conformance/golden/synthetic checks, fuzzers and examples
# of calibreEngine. The program lives in a SIBLING repository (src_CalibreEngine); the documentation
# in doc_CalibreEngine. Nothing is nested; override the paths with the cache variables below.
#
#   git submodule update --init
#   cmake -S test_CalibreEngine -B build -G Ninja && cmake --build build -j4 && ctest --test-dir build
cmake_minimum_required(VERSION 3.20)

set(CE_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src_CalibreEngine" CACHE PATH
    "Path of the calibreEngine repository (src_CalibreEngine)")
set(CE_DOC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../doc_CalibreEngine" CACHE PATH
    "Path of the calibreEngine documentation repository (doc_CalibreEngine); informational only")

get_filename_component(CE_SRC_DIR "${CE_SRC_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
if(NOT EXISTS "${CE_SRC_DIR}/CMakeLists.txt" OR NOT EXISTS "${CE_SRC_DIR}/manifest.json")
  message(FATAL_ERROR
    "test_CalibreEngine: the program (src_CalibreEngine) was not found at '${CE_SRC_DIR}'.\n"
    "Clone/place src_CalibreEngine (with its submodules) next to test_CalibreEngine, "
    "or pass -DCE_SRC_DIR=/path/to/src_CalibreEngine.")
endif()

option(CE_BUILD_FUZZERS "Build libFuzzer targets (Clang only)" OFF)
option(CE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# The program (ce_core, ce-convert) with its own third-party submodules.
add_subdirectory("${CE_SRC_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/calibreEngine")

# Catch2 (submodule of this repository, tests only).
set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/catch2 EXCLUDE_FROM_ALL)

enable_testing()
add_subdirectory(tests)

if(CE_BUILD_FUZZERS)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "CE_BUILD_FUZZERS requires Clang")
  endif()
  foreach(target fuzz_html fuzz_epub fuzz_deflate)
    add_executable(${target} tests/fuzz/${target}.cpp)
    target_link_libraries(${target} PRIVATE ce_core)
    target_include_directories(${target} PRIVATE ${CE_SRC_DIR}/src)
    target_compile_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined)
  endforeach()
endif()
