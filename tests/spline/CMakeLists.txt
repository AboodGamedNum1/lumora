# Tests for the particle module (core/spline). Pure CPU. Owned by the spline contributor.
lumora_module_test(spline
  SOURCES
    spline_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/spline)
