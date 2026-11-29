# Tests for the invol module (core/invol). Pure CPU. Owned by the invol contributor.
add_executable(lumora_invol_tests invol_tests.cpp)
target_link_libraries(lumora_invol_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_invol_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/invol)
lumora_target_warnings(lumora_invol_tests)
add_test(NAME lumora_invol_tests COMMAND lumora_invol_tests)
