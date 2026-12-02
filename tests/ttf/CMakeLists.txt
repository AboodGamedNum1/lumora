# Tests for the TrueType reader (core/ttf). Pure CPU. Owned by the ttf contributor.
lumora_module_test(ttf
  SOURCES
    ttf_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/flatten
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/outline)
