# Tests for the histogram module (core/histogram). Pure CPU. Owned by the histogram contributor.
lumora_module_test(histogram
  SOURCES
    histogram_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/histogram)
