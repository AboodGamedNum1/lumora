# Tests for the globmatch module (core/globmatch). Pure CPU. Owned by the globmatch contributor.
lumora_module_test(globmatch
  SOURCES
    globmatch_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/globmatch)
