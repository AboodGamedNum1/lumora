# Tests for the noise module (core/noise). Pure CPU. Owned by the noise contributor.
lumora_module_test(noise
  SOURCES
    noise_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/noise)
