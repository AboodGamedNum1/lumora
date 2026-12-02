# Tests for the utf16 module (core/utf16). Pure CPU. Owned by the utf16 contributor.
lumora_module_test(utf16
  SOURCES
    utf16_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/utf16)
