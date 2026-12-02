# Tests for the utf8 module (core/utf8). Pure CPU. Owned by the utf8 contributor.
lumora_module_test(utf8
  SOURCES
    utf8_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/utf8)
