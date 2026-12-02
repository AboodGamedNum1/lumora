# Tests for the wallpaper offset filter (core/input/offset_filter). Pure CPU. Owned by the offset_filter contributor.
lumora_module_test(offset_filter
  SOURCES
    offset_filter_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/input)
