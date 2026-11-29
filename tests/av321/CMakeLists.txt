# Tests for the av321 module (core/av321). Pure CPU. Owned by the av321 contributor.
add_executable(lumora_av321_tests av321_tests.cpp)
target_link_libraries(lumora_av321_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_av321_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/av321)
lumora_target_warnings(lumora_av321_tests)
add_test(NAME lumora_av321_tests COMMAND lumora_av321_tests)
