# Tests for the checksum module (core/checksum). Pure CPU. Owned by the checksum contributor.
lumora_module_test(checksum
  SOURCES
    checksum_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/checksum)
