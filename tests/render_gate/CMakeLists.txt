# Tests for the render gate (core/lifecycle/render_gate). Pure CPU. Owned by the render_gate contributor.
lumora_module_test(render_gate
  SOURCES
    render_gate_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
