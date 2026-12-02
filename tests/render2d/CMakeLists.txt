# Tests for core/render2d: the CPU reference renderer. Pure CPU, no GPU.
lumora_module_test(render2d
  SOURCES
    render2d_tests.cpp
    aurora_render_tests.cpp
    golden_cpu_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/render2d
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/scene
  DEFINES
    LUMORA_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples"
    LUMORA_GOLDEN_CPU_DIR="${CMAKE_SOURCE_DIR}/tests/golden/cpu-reference"
    LUMORA_GOLDEN_CPU_OUT_DIR="${CMAKE_BINARY_DIR}/golden-out/cpu-reference/render2d")
