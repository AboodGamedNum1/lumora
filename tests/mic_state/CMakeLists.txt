# Tests for the microphone state machine (core/lifecycle/mic_state). Pure CPU. Owned by the mic state contributor.
lumora_module_test(mic_state
  SOURCES
    mic_state_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
