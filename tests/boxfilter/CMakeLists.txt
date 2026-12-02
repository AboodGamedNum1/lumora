# Tests for the box filter module (core/boxfilter). Pure CPU. Owned by the box filter contributor.
lumora_module_test(boxfilter
  SOURCES
    box_filter_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/boxfilter)
