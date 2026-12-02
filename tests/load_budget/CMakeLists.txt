# Tests for the load budget (core/package/load_budget). Pure CPU. Owned by the load budget contributor.
lumora_module_test(load_budget
  SOURCES
    load_budget_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/package)
