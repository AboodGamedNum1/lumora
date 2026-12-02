# Tests for the glyph cache index (core/glyphcache). Pure CPU. Owned by the glyph cache contributor.
lumora_module_test(glyphcache
  SOURCES
    glyph_cache_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/glyphcache)
