# Tests for the audio analysis core (core/audio/analysis). Pure CPU. Owned by the audio analysis contributor.
lumora_module_test(audio_analysis
  SOURCES
    audio_analysis_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/audio)
