# Tests for the bcomp module (core/bcomp). Pure CPU. Owned by the bcomp contributor.
add_executable(lumora_bcomp_tests bcomp_tests.cpp)
target_link_libraries(lumora_bcomp_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_bcomp_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/bcomp)
lumora_target_warnings(lumora_bcomp_tests)
add_test(NAME lumora_bcomp_tests COMMAND lumora_bcomp_tests)
