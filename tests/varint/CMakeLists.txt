# Tests for the varint module (core/varint). Pure CPU. Owned by the varint contributor.
lumora_module_test(varint
  SOURCES
    varint_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/varint)
