# SPDX-License-Identifier: GPL-3.0-or-later
# test-epub-engine: unit tests (Catch2), conformance/golden/synthetic checks, fuzzers and examples
# of calibreEngine. The program lives in a SIBLING repository (src-epub-engine); the documentation
# in doc-epub-engine. Nothing is nested; override the paths with the cache variables below.
#
#   git submodule update --init
#   cmake -S test-epub-engine -B build -G Ninja && cmake --build build -j4 && ctest --test-dir build
cmake_minimum_required(VERSION 3.20)

set(CE_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src-epub-engine" CACHE PATH
    "Path of the calibreEngine repository (src-epub-engine)")
set(CE_DOC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../doc-epub-engine" CACHE PATH
    "Path of the calibreEngine documentation repository (doc-epub-engine); informational only")

get_filename_component(CE_SRC_DIR "${CE_SRC_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
if(NOT EXISTS "${CE_SRC_DIR}/CMakeLists.txt" OR NOT EXISTS "${CE_SRC_DIR}/manifest.json")
  message(FATAL_ERROR
    "test-epub-engine: the program (src-epub-engine) was not found at '${CE_SRC_DIR}'.\n"
    "Clone/place src-epub-engine (with its submodules) next to test-epub-engine, "
    "or pass -DCE_SRC_DIR=/path/to/src-epub-engine.")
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

# --- optional GPU experiment: Latin-1 decoding by prefix scan (needs the sibling src-vulkan-compute-engine and glslc) ---
set(CE_VKC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src-vulkan-compute-engine" CACHE PATH
    "Path of the vk_compute repository (src-vulkan-compute-engine), for the optional GPU Latin-1 test")
get_filename_component(CE_VKC_DIR "${CE_VKC_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
find_program(CE_GLSLC glslc)
if(EXISTS "${CE_VKC_DIR}/CMakeLists.txt" AND CE_GLSLC)
  if(NOT TARGET vkc)
    add_subdirectory("${CE_VKC_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/vkc_src" EXCLUDE_FROM_ALL)
  endif()
  set(CE_GPU_DIR "${CMAKE_CURRENT_BINARY_DIR}/gpu")
  set(CE_GPU_SPVS "")
  foreach(sh latin1_flags latin1_scatter)
    add_custom_command(OUTPUT "${CE_GPU_DIR}/${sh}.spv" COMMAND ${CMAKE_COMMAND} -E make_directory "${CE_GPU_DIR}"
                       COMMAND ${CE_GLSLC} -fshader-stage=compute "${CMAKE_CURRENT_SOURCE_DIR}/gpu/${sh}.comp" -o "${CE_GPU_DIR}/${sh}.spv"
                       DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/gpu/${sh}.comp")
    list(APPEND CE_GPU_SPVS "${CE_GPU_DIR}/${sh}.spv")
  endforeach()
  add_custom_target(ce_gpu_shaders ALL DEPENDS ${CE_GPU_SPVS})
  add_executable(gpu_latin1_test tests/gpu_latin1_test.cpp)
  target_link_libraries(gpu_latin1_test PRIVATE vkc)
  target_compile_definitions(gpu_latin1_test PRIVATE EPUB_GPU_DIR="${CE_GPU_DIR}")
  add_dependencies(gpu_latin1_test ce_gpu_shaders)
  add_test(NAME gpu_latin1_test COMMAND gpu_latin1_test)
  set_tests_properties(gpu_latin1_test PROPERTIES TIMEOUT 600 SKIP_RETURN_CODE 77)
else()
  message(STATUS "test-epub-engine: src-vulkan-compute-engine or glslc not found: gpu_latin1_test is not built")
endif()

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
