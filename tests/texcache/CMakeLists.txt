# Tests for the texcache module (core/texcache). Pure CPU. Owned by the texcache contributor.
add_executable(lumora_texcache_tests texcache_tests.cpp)
target_link_libraries(lumora_texcache_tests PRIVATE lumora_core Catch2::Catch2WithMain)
target_include_directories(lumora_texcache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../core/texcache)
lumora_target_warnings(lumora_texcache_tests)
add_test(NAME lumora_texcache_tests COMMAND lumora_texcache_tests)
