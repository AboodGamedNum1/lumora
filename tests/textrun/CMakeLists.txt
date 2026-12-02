# Tests for the text run (core/textrun). Pure CPU. Owned by the textrun contributor.
lumora_module_test(textrun
  SOURCES
    textrun_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/textrun
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/flatten
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/outline)
