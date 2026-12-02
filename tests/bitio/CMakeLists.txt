# Tests for the bitio module (core/bitio). Pure CPU. Owned by the bitio contributor.
lumora_module_test(bitio
  SOURCES
    bitio_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/bitio)
