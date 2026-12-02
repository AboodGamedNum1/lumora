# Tests for the particle module (core/color). Pure CPU. Owned by the color contributor.
lumora_module_test(color
  SOURCES
    color_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/color)
