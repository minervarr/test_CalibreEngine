add_executable(ce_tests
  unit/support.cpp
  unit/test_smoke.cpp
  unit/test_url.cpp
  unit/test_epub.cpp
  unit/test_epub_extra.cpp
  unit/test_css.cpp
  unit/test_css_cascade.cpp
  unit/test_options.cpp
  unit/test_encoding.cpp
  unit/test_encoding_math.cpp
  unit/test_txtz.cpp
  unit/test_compression.cpp
  unit/test_xml.cpp
  unit/test_limits.cpp
  unit/test_markdown.cpp
  unit/test_markdown_blocks.cpp
  unit/test_markdown_plain.cpp
  unit/test_markdown_styles.cpp
  unit/test_layout.cpp
  unit/test_table.cpp
)

target_link_libraries(ce_tests PRIVATE ce_core Catch2::Catch2WithMain)
target_include_directories(ce_tests PRIVATE ${CE_SRC_DIR}/include ${CE_SRC_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/unit)
target_compile_options(ce_tests PRIVATE -Wall -Wextra -Wpedantic)

if(CE_WARNINGS_AS_ERRORS)
  target_compile_options(ce_tests PRIVATE -Werror)
endif()

include(Catch)
catch_discover_tests(ce_tests PROPERTIES LABELS "unit" TIMEOUT 60)

set(CE_CORPUS_QUICK_START ${CMAKE_CURRENT_SOURCE_DIR}/corpus/quick_start)
add_test(NAME conformance_quick_start_text
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../tools/conformance.sh
          --recorded --text
          --ours $<TARGET_FILE:ce-convert>
          ${CE_CORPUS_QUICK_START}/deu.epub
          ${CE_CORPUS_QUICK_START}/eng.epub
          ${CE_CORPUS_QUICK_START}/fra.epub
          ${CE_CORPUS_QUICK_START}/ita.epub
          ${CE_CORPUS_QUICK_START}/swe.epub
          ${CE_CORPUS_QUICK_START}/tur.epub)
set_tests_properties(conformance_quick_start_text PROPERTIES LABELS "conformance")

add_test(NAME deterministic_output
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../tools/check-deterministic.sh
          $<TARGET_FILE:ce-convert>
          ${CE_CORPUS_QUICK_START}/eng.epub)
set_tests_properties(deterministic_output PROPERTIES LABELS "conformance")

add_test(NAME markdown_parses
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../tools/validate-markdown.sh
          $<TARGET_FILE:ce-convert>
          ${CE_CORPUS_QUICK_START}/eng.epub)
set_tests_properties(markdown_parses PROPERTIES LABELS "conformance" SKIP_RETURN_CODE 77)

add_test(NAME cli_behaviour
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../tools/check-cli.sh
          $<TARGET_FILE:ce-convert>
          ${CE_CORPUS_QUICK_START}/eng.epub)
set_tests_properties(cli_behaviour PROPERTIES LABELS "conformance")

add_test(NAME synthetic_corpus
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../tools/check-synthetic.sh
          $<TARGET_FILE:ce-convert>)
set_tests_properties(synthetic_corpus PROPERTIES LABELS "conformance")

add_test(NAME golden_corpus
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/../tools/check-golden.sh
          $<TARGET_FILE:ce-convert>)
set_tests_properties(golden_corpus PROPERTIES LABELS "golden")

# not a test: timing of the optimised Latin-1 / Windows-1252 decoders against the original
add_executable(ce_bench_decode EXCLUDE_FROM_ALL bench_decode.cpp)
target_link_libraries(ce_bench_decode PRIVATE ce_core)
target_include_directories(ce_bench_decode PRIVATE ${CE_SRC_DIR}/include ${CE_SRC_DIR}/src)
