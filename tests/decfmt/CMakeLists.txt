# Tests for the decfmt module (core/decfmt). Pure CPU. Owned by the decfmt contributor.
lumora_module_test(decfmt
  SOURCES
    decfmt_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/decfmt)
