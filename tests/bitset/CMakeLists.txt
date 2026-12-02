# Tests for the bitset module (core/bitset). Pure CPU. Owned by the bitset contributor.
lumora_module_test(bitset
  SOURCES
    bitset_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/bitset)
