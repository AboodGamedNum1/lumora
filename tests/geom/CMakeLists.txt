# Tests for the particle module (core/geom). Pure CPU. Owned by the geom contributor.
lumora_module_test(geom
  SOURCES
    geom_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/geom)
