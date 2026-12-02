# Registers one module test target with the uniform Lumora wiring.
# lumora_module_test(<name> SOURCES ... [INCLUDE_DIRS ...] [DEFINES ...] [EXTRA_LIBS ...])
# Creates lumora_<name>_tests, links lumora_core and Catch2::Catch2WithMain plus any
# EXTRA_LIBS (used by tests/script only), applies lumora_target_warnings and registers
# the ctest entry. INCLUDE_DIRS and DEFINES pass through byte-identical.
function(lumora_module_test name)
  cmake_parse_arguments(LMT "" "" "SOURCES;INCLUDE_DIRS;DEFINES;EXTRA_LIBS" ${ARGN})
  if(NOT LMT_SOURCES)
    message(FATAL_ERROR "lumora_module_test(${name}): SOURCES is required")
  endif()
  set(target lumora_${name}_tests)
  add_executable(${target} ${LMT_SOURCES})
  target_link_libraries(${target} PRIVATE lumora_core Catch2::Catch2WithMain ${LMT_EXTRA_LIBS})
  if(LMT_INCLUDE_DIRS)
    target_include_directories(${target} PRIVATE ${LMT_INCLUDE_DIRS})
  endif()
  if(LMT_DEFINES)
    target_compile_definitions(${target} PRIVATE ${LMT_DEFINES})
  endif()
  lumora_target_warnings(${target})
  add_test(NAME ${target} COMMAND ${target})
endfunction()
