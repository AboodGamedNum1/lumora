# Tests for the dpeak module (core/dpeak). Pure CPU. Owned by the dpeak contributor.
add_executable(lumora_dpeak_tests dpeak_tests.cpp)
target_link_libraries(lumora_dpeak_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_dpeak_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/dpeak)
lumora_target_warnings(lumora_dpeak_tests)
add_test(NAME lumora_dpeak_tests COMMAND lumora_dpeak_tests)
