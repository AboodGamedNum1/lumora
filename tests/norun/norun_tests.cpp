// Placeholder test for core/norun: the real tests belong to the contributor scope.
#include <catch2/catch_test_macros.hpp>
#include "norun.h"
TEST_CASE("norun placeholder", "[norun]") { CHECK(lumora::norun::kMaxN == 64u); }
