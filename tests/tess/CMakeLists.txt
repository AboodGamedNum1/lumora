# Tests for the polygon tessellation module (core/tess). Pure CPU. Owned by the tess contributor.
lumora_module_test(tess
  SOURCES
    tess_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/tess)
