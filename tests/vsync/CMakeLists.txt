# Tests for the vsync period estimator (core/lifecycle/vsync). Pure CPU. Owned by the vsync contributor.
lumora_module_test(vsync
  SOURCES
    vsync_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
