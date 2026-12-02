# Tests for the resampling module (core/resample). Pure CPU. Owned by the resample contributor.
lumora_module_test(resample
  SOURCES
    resample_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/resample)
