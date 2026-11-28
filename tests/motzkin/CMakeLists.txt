# Tests for the motzkin module (core/motzkin). Pure CPU. Owned by the motzkin contributor.
add_executable(lumora_motzkin_tests motzkin_tests.cpp)
target_link_libraries(lumora_motzkin_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_motzkin_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/motzkin)
lumora_target_warnings(lumora_motzkin_tests)
add_test(NAME lumora_motzkin_tests COMMAND lumora_motzkin_tests)
