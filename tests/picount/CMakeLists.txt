# Tests for the picount module (core/picount). Pure CPU. Owned by the picount contributor.
add_executable(lumora_picount_tests picount_tests.cpp)
target_link_libraries(lumora_picount_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_picount_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/picount)
lumora_target_warnings(lumora_picount_tests)
add_test(NAME lumora_picount_tests COMMAND lumora_picount_tests)
