// Placeholder only. The contributor replaces this with the complete container tests.
#include <catch2/catch_test_macros.hpp>
#include "ktx2.h"

TEST_CASE("ktx2 placeholder", "[ktx2]") {
  using namespace lumora::ktx2;
  CHECK(kHeaderSize == 80u);
  CHECK(parse(nullptr, 0).status == Status::TooSmall);
}
