# Tests for the extraction plan (core/package/extract_plan). Pure CPU. Owned by the extraction plan contributor.
lumora_module_test(extract_plan
  SOURCES
    extract_plan_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/package)
