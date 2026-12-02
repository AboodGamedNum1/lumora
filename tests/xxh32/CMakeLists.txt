# Tests for the xxh32 module (core/xxh32). Pure CPU. Owned by the xxh32 contributor.
lumora_module_test(xxh32
  SOURCES
    xxh32_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/xxh32)
