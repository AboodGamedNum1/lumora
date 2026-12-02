# Tests for the zorder module (core/zorder). Pure CPU. Owned by the zorder contributor.
lumora_module_test(zorder
  SOURCES
    zorder_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/zorder)
