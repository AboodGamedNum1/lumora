# Tests for core/scene/settings. Pure CPU. Owned by the settings contributor.
lumora_module_test(settings
  SOURCES
    settings_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/scene
  DEFINES
    LUMORA_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples")
