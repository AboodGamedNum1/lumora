# Tests for the diagnostics log ring (core/diag/diag_log). Pure CPU. Owned by the diag_log contributor.
lumora_module_test(diag_log
  SOURCES
    diag_log_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/diag)
