# Tests for the ring module (core/ring). Pure CPU. Owned by the ring contributor.
lumora_module_test(ring
  SOURCES
    byte_ring_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/ring
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/rect)
