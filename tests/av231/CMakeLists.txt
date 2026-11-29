# Tests for the av231 module (core/av231). Pure CPU. Owned by the av231 contributor.
add_executable(lumora_av231_tests av231_tests.cpp)
target_link_libraries(lumora_av231_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_av231_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/av231)
lumora_target_warnings(lumora_av231_tests)
add_test(NAME lumora_av231_tests COMMAND lumora_av231_tests)
