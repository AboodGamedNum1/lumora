# Tests for the glb loader (core/glb). Pure CPU. Owned by the project.
lumora_module_test(glb
  SOURCES
    glb_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/glb)
