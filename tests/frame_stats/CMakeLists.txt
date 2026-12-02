# Tests for frame statistics and the fps overlay text (core/lifecycle/frame_stats). Pure CPU. Owned by the frame_stats contributor.
lumora_module_test(frame_stats
  SOURCES
    frame_stats_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
