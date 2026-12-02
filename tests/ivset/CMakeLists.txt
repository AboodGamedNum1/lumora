# Tests for the ivset module (core/ivset). Pure CPU. Owned by the ivset contributor.
lumora_module_test(ivset
  SOURCES
    ivset_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/ivset)
