# Tests for the spatial index module (core/spatial). Pure CPU. Owned by the spatial contributor.
lumora_module_test(spatial
  SOURCES
    spatial_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/spatial)
