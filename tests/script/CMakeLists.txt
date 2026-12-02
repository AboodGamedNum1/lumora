# Tests for core/script: the sandboxed Lua host. Pure CPU, no GPU. Built only with LUMORA_ENABLE_LUA.
lumora_module_test(script
  SOURCES
    script_tests.cpp
    aurora_script_tests.cpp
  DEFINES
    LUMORA_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples"
    LUMORA_GOLDEN_CPU_DIR="${CMAKE_SOURCE_DIR}/tests/golden/cpu-reference"
    LUMORA_GOLDEN_CPU_OUT_DIR="${CMAKE_BINARY_DIR}/golden-out/cpu-reference/script"
  EXTRA_LIBS
    lumora_script)
