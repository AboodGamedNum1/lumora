# Tests for the compositing module (core/composite). Pure CPU. Owned by the composite contributor.
lumora_module_test(composite
  SOURCES
    composite_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/composite)
