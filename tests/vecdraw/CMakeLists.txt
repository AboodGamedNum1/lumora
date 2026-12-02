# Tests for the vector path drawing (core/vecdraw). Pure CPU. Owned by the vecdraw contributor.
lumora_module_test(vecdraw
  SOURCES
    vecdraw_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/vecdraw
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/flatten
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/outline
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/stroke
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/raster)
