# Tests for the text layout module (core/textlayout). Pure CPU. Owned by the textlayout contributor.
lumora_module_test(textlayout
  SOURCES
    textlayout_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/textlayout)
