# Tests for the sparsek module (core/sparsek). Pure CPU. Owned by the sparsek contributor.
add_executable(lumora_sparsek_tests sparsek_tests.cpp)
target_link_libraries(lumora_sparsek_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_sparsek_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/sparsek)
lumora_target_warnings(lumora_sparsek_tests)
add_test(NAME lumora_sparsek_tests COMMAND lumora_sparsek_tests)
