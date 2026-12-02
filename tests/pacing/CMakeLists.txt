# Tests for frame pacing and render scale (core/lifecycle/pacing). Pure CPU. Owned by the pacing contributor.
lumora_module_test(pacing
  SOURCES
    pacing_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
