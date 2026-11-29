# Tests for the derange module (core/derange). Pure CPU. Owned by the derange contributor.
add_executable(lumora_derange_tests derange_tests.cpp)
target_link_libraries(lumora_derange_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_derange_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/derange)
lumora_target_warnings(lumora_derange_tests)
add_test(NAME lumora_derange_tests COMMAND lumora_derange_tests)
