# Tests for the node tree validator (core/nodetree). Pure CPU. Owned by the agent.
lumora_module_test(nodetree
  SOURCES
    nodetree_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/nodetree)
