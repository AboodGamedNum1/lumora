# Tests for the hdyck module (core/hdyck). Pure CPU. Owned by the hdyck contributor.
add_executable(lumora_hdyck_tests hdyck_tests.cpp)
target_link_libraries(lumora_hdyck_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_hdyck_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/hdyck)
lumora_target_warnings(lumora_hdyck_tests)
add_test(NAME lumora_hdyck_tests COMMAND lumora_hdyck_tests)
