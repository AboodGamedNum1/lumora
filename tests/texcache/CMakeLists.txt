# Tests for the texcache module (core/texcache). Pure CPU. Owned by the texcache contributor.
lumora_module_test(texcache
  SOURCES
    texcache_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/texcache)
