# Tests for the spatial grid module (core/grid). Pure CPU. Owned by the grid contributor.
lumora_module_test(grid
  SOURCES
    grid_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/grid)
