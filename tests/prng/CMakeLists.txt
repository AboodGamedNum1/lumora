# Tests for the PCG32 generator (core/prng). Pure CPU. Owned by the prng contributor.
lumora_module_test(prng
  SOURCES
    prng_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/prng)
