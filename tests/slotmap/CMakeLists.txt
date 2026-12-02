# Tests for the slotmap module (core/slotmap). Pure CPU. Owned by the slotmap contributor.
lumora_module_test(slotmap
  SOURCES
    slot_map_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/slotmap)
