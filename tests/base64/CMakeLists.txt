# Tests for the base64 module (core/base64). Pure CPU. Owned by the base64 contributor.
lumora_module_test(base64
  SOURCES
    base64_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/base64)
