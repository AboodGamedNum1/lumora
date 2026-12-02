# Tests for the animation module (core/anim). Pure CPU. Owned by the animation contributor.
lumora_module_test(anim
  SOURCES
    anim_tests.cpp
    player_tests.cpp
    easing_tests.cpp
  INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/anim
    ${CMAKE_CURRENT_SOURCE_DIR}/../../core/scene)
