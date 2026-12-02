# Tests for the atlas packer (core/image/atlas.*) and the lumora-atlas command line logic. Pure CPU.
# Owned by the atlas contributor.
lumora_module_test(atlas
  SOURCES
    atlas_tests.cpp
    atlas_cli_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/atlas/atlas_cli.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/image
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/atlas)
