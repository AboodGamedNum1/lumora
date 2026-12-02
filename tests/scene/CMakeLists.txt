# Tests for core/scene: JSON model and manifest policy. Pure CPU, no GPU.
lumora_module_test(scene
  SOURCES
    scene_tests.cpp
    checksums_tests.cpp
    loader_tests.cpp
    zip_tests.cpp
    pack_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/scene
  DEFINES
    LUMORA_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples")
