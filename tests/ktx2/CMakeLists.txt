# Tests for the ktx2 module (core/ktx2). Pure CPU. Owned by the ktx2 contributor.
add_executable(lumora_ktx2_tests ktx2_tests.cpp)
target_link_libraries(lumora_ktx2_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_ktx2_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/ktx2)
lumora_target_warnings(lumora_ktx2_tests)
add_test(NAME lumora_ktx2_tests COMMAND lumora_ktx2_tests)
