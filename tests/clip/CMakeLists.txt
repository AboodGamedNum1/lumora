# Tests for the clipping module (core/clip). Pure CPU. Owned by the clip contributor.
lumora_module_test(clip
  SOURCES
    clip_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/clip)
