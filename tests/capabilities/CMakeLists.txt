# Tests for the capabilities (core/package/capabilities). Pure CPU. Owned by the capabilities contributor.
lumora_module_test(capabilities
  SOURCES
    capabilities_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/package)
