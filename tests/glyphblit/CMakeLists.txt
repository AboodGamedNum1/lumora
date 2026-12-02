# Tests for the glyph blit (core/glyphblit). Pure CPU. Owned by the glyph blit contributor.
lumora_module_test(glyphblit
  SOURCES
    glyph_blit_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/glyphblit)
