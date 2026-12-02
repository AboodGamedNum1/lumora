# Tests for the power policy (core/lifecycle/power_policy). Pure CPU. Owned by the power_policy contributor.
lumora_module_test(power_policy
  SOURCES
    power_policy_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/lifecycle)
