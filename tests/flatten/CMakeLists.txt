# Tests for the Bezier flattener (core/flatten). Pure CPU. Owned by the flatten contributor.
lumora_module_test(flatten
  SOURCES
    flatten_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/flatten)
