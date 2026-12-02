# Tests for the spans module (core/spans). Pure CPU. Written by the maintainer agent.
lumora_module_test(spans
  SOURCES
    spans_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/spans)
