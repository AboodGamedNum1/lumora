# Tests for the hex module (core/hex). Pure CPU. Owned by the hex contributor.
lumora_module_test(hex
  SOURCES
    hex_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/hex)
