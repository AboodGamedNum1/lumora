# Tests for the sprite batcher module (core/batch). Pure CPU. Owned by the batch contributor.
lumora_module_test(batch
  SOURCES
    batch_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/batch)
