# Tests for the norun module (core/norun). Pure CPU. Owned by the norun contributor.
add_executable(lumora_norun_tests norun_tests.cpp)
target_link_libraries(lumora_norun_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_norun_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/norun)
lumora_target_warnings(lumora_norun_tests)
add_test(NAME lumora_norun_tests COMMAND lumora_norun_tests)
