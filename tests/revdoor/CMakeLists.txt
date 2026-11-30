# Tests for the revdoor module (core/revdoor). Pure CPU.
add_executable(lumora_revdoor_tests revdoor_tests.cpp)
target_link_libraries(lumora_revdoor_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_revdoor_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/revdoor)
lumora_target_warnings(lumora_revdoor_tests)
add_test(NAME lumora_revdoor_tests COMMAND lumora_revdoor_tests)
