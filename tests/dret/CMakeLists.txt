# Tests for the dret module (core/dret). Pure CPU. Owned by the dret contributor.
add_executable(lumora_dret_tests dret_tests.cpp)
target_link_libraries(lumora_dret_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_dret_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/dret)
lumora_target_warnings(lumora_dret_tests)
add_test(NAME lumora_dret_tests COMMAND lumora_dret_tests)
