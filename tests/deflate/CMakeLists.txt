# Tests for core/package/deflate. Pure CPU. Owned by the deflate contributor.
lumora_module_test(deflate
  SOURCES
    deflate_tests.cpp
    deflate_fixtures.h
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/package)
