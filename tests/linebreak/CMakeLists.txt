# Tests for the line breaker (core/linebreak). Pure CPU. Owned by the line break contributor.
lumora_module_test(linebreak
  SOURCES
    linebreak_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/linebreak)
