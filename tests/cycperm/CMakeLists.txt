# Tests for the cycperm module (core/cycperm). Pure CPU. Owned by the cycperm contributor.
add_executable(lumora_cycperm_tests cycperm_tests.cpp)
target_link_libraries(lumora_cycperm_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_cycperm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/cycperm)
lumora_target_warnings(lumora_cycperm_tests)
add_test(NAME lumora_cycperm_tests COMMAND lumora_cycperm_tests)
