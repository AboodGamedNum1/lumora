# Tests for the particle module (core/particles). Pure CPU. Owned by the particle contributor.
lumora_module_test(particles
  SOURCES
    particles_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/particles)
