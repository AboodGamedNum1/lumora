# Tests for the rle module (core/rle). Pure CPU. Owned by the rle contributor.
lumora_module_test(rle
  SOURCES
    rle_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/rle)
