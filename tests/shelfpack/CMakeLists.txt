# Tests for the shelf allocator (core/shelfpack). Pure CPU. Owned by the shelf allocator contributor.
lumora_module_test(shelfpack
  SOURCES
    shelf_pack_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/shelfpack)
