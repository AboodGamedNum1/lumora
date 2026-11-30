# Tests for the mahon module (core/mahon). Pure CPU. Owned by the mahon contributor.
add_executable(lumora_mahon_tests mahon_tests.cpp)
target_link_libraries(lumora_mahon_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_mahon_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/mahon)
lumora_target_warnings(lumora_mahon_tests)
add_test(NAME lumora_mahon_tests COMMAND lumora_mahon_tests)
