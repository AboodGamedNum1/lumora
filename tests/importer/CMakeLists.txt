lumora_module_test(importer
  SOURCES
    importer_tests.cpp
  DEFINES
    LUMORA_IMPORT_CLI_PATH="$<TARGET_FILE:lumora_importer>"
    LUMORA_SAMPLES_DIR="${CMAKE_SOURCE_DIR}/samples")
add_dependencies(lumora_importer_tests lumora_importer)
