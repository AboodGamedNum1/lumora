# Tests for the particle module (core/xform). Pure CPU. Owned by the xform contributor.
lumora_module_test(xform
  SOURCES
    xform_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/xform)
