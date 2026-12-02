# Tests for the 16.16 fixed-point module (core/fixed). Pure CPU. Owned by the fixed contributor.
lumora_module_test(fixed
  SOURCES
    fixed_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/fixed)
