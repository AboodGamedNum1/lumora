# Tests for the rasterizer module (core/raster). Pure CPU. Owned by the raster contributor.
lumora_module_test(raster
  SOURCES
    raster_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/raster)
