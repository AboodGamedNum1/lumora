# Tests for the ZIP container audit (core/package/zip_audit). Pure CPU. Owned by the zip audit contributor.
lumora_module_test(zip_audit
  SOURCES
    zip_audit_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/package)
