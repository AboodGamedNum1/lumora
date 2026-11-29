# Tests for the setpart module (core/setpart). Pure CPU. Owned by the setpart contributor.
add_executable(lumora_setpart_tests setpart_tests.cpp)
target_link_libraries(lumora_setpart_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_setpart_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/setpart)
lumora_target_warnings(lumora_setpart_tests)
add_test(NAME lumora_setpart_tests COMMAND lumora_setpart_tests)
