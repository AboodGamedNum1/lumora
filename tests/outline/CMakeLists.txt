# Tests for the outline builder (core/outline). Pure CPU. Owned by the outline contributor.
lumora_module_test(outline
  SOURCES
    outline_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/outline
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/flatten)
