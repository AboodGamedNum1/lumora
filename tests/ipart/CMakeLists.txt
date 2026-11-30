# Tests for the ipart module (core/ipart). Pure CPU. Owned by the ipart contributor.
add_executable(lumora_ipart_tests ipart_tests.cpp)
target_link_libraries(lumora_ipart_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_ipart_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/ipart)
lumora_target_warnings(lumora_ipart_tests)
add_test(NAME lumora_ipart_tests COMMAND lumora_ipart_tests)
