# Tests for the mperm module (core/mperm). Pure CPU. Owned by the mperm contributor.
add_executable(lumora_mperm_tests mperm_tests.cpp)
target_link_libraries(lumora_mperm_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_mperm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/mperm)
lumora_target_warnings(lumora_mperm_tests)
add_test(NAME lumora_mperm_tests COMMAND lumora_mperm_tests)
