# Tests for the crash-loop breaker (core/lifecycle/crash_breaker). Pure CPU. Owned by the crash breaker contributor.
lumora_module_test(crash_breaker
  SOURCES
    crash_breaker_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
