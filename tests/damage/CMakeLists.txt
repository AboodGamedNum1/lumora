# Tests for the damage module (core/damage). Pure CPU. Owned by the damage contributor.
lumora_module_test(damage
  SOURCES
    damage_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/damage
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/rect)
