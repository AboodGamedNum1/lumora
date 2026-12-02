# Tests for the stroker module (core/stroke). Pure CPU. Owned by the stroke contributor.
lumora_module_test(stroke
  SOURCES
    stroke_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/stroke)
