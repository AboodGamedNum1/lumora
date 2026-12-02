# Tests for the fixed-timestep accumulator (core/timing/fixed_step). Pure CPU. Owned by the fixed step contributor.
lumora_module_test(fixed_step
  SOURCES
    fixed_step_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/timing)
