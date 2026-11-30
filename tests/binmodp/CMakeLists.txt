# Tests for the binmodp module (core/binmodp). Pure CPU.
add_executable(lumora_binmodp_tests binmodp_tests.cpp)
target_link_libraries(lumora_binmodp_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_binmodp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/binmodp)
lumora_target_warnings(lumora_binmodp_tests)
add_test(NAME lumora_binmodp_tests COMMAND lumora_binmodp_tests)
