# Tests for the ordered dither (core/dither). Pure CPU. Owned by the dither contributor.
lumora_module_test(dither
  SOURCES
    dither_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/dither)
