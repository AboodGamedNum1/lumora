# Tests for the rect module (core/rect). Pure CPU. Owned by the rect contributor.
lumora_module_test(rect
  SOURCES
    rect_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/rect)
