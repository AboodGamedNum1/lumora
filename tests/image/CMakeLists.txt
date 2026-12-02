# Tests for core/image: the PNG codec. Pure CPU. Owned by the PNG contributor.
lumora_module_test(image
  SOURCES
    png_tests.cpp
    png_fixtures.h
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/image
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/package)
