# Tests for the signed distance field module (core/sdf). Pure CPU. Owned by the sdf contributor.
lumora_module_test(sdf
  SOURCES
    sdf_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/sdf)
