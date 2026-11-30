// Tests for core/revdoor (revolving door ranking of k-subsets as u64 masks). Independent oracles: the order built from its recursive definition (exhaustive for n up to 16), exact golden values
// computed once by a separate Python model (see docs/revdoor.md), and a gcd-based binomial that shares nothing with the library's Pascal table.
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

#include "revdoor.h"

using namespace lumora::revdoor;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

namespace {
u64 gcd_u(u64 a, u64 b) {
  while (b != 0u) {
    const u64 t = a % b;
    a = b;
    b = t;
  }
  return a;
}
// Binomial by the multiplicative rule with the gcd cancelled first (every product is the next binomial itself).
u64 binom_ref(u32 n, u32 k) {
  if (k > n) return 0u;
  if (k > n - k) k = n - k;
  u64 c = 1u;
  for (u32 i = 1u; i <= k; ++i) {
    const u64 m = static_cast<u64>(n - k) + i;
    const u64 g = gcd_u(c, i);
    c = (c / g) * (m / (i / g));
  }
  return c;
}
u32 pop(u64 m) {
  u32 n = 0u;
  while (m != 0u) {
    m &= m - 1u;
    ++n;
  }
  return n;
}
// The order from the recursive definition: R(n, k) = R(n - 1, k), then reverse(R(n - 1, k - 1)) with bit n - 1 added.
using List = std::vector<u64>;
std::vector<std::vector<List>> build_oracle(u32 nmax) {
  std::vector<std::vector<List>> r(nmax + 1u, std::vector<List>(nmax + 1u));
  for (u32 n = 0; n <= nmax; ++n) {
    r[n][0].push_back(0u);
    for (u32 k = 1; k <= n; ++k) {
      List l;
      if (k <= n - 1u) l = r[n - 1u][k];
      const List& prev = r[n - 1u][k - 1u];
      for (std::size_t i = prev.size(); i > 0u; --i) l.push_back(prev[i - 1u] | (u64{1} << (n - 1u)));
      r[n][k] = l;
    }
  }
  return r;
}
u64 xorshift(u64& s) {
  s ^= s << 13;
  s ^= s >> 7;
  s ^= s << 17;
  return s;
}
}  // namespace

TEST_CASE("revdoor count: header examples and every pair against the gcd binomial", "[revdoor]") {
  u64 c = 7;
  CHECK(rdoor_count(0, 0, &c) == RdResult::Ok);
  CHECK(c == 1u);
  struct E { u32 n, k; u64 v; };
  const E ex[] = {{5, 2, 10}, {10, 4, 210}, {64, 0, 1}, {64, 1, 64}, {64, 2, 2016}, {64, 16, 488526937079580ull}, {64, 32, 1832624140942590534ull}, {64, 40, 250649105469666120ull}, {64, 64, 1}};
  for (const E& e : ex) {
    CHECK(rdoor_count(e.n, e.k, &c) == RdResult::Ok);
    CHECK(c == e.v);
  }
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 k = 0; k <= n; ++k) {
      REQUIRE(rdoor_count(n, k, &c) == RdResult::Ok);
      REQUIRE(c == binom_ref(n, k));
    }
  }
}

TEST_CASE("revdoor: exhaustive against the recursive definition for n up to 16", "[revdoor]") {
  const auto oracle = build_oracle(16);
  for (u32 n = 0; n <= 16u; ++n) {
    for (u32 k = 0; k <= n; ++k) {
      const List& l = oracle[n][k];
      REQUIRE(l.size() == binom_ref(n, k));
      for (std::size_t r = 0; r < l.size(); ++r) {
        u64 m = 0, rk = 0, nx = 0;
        REQUIRE(rdoor_unrank(n, k, r, &m) == RdResult::Ok);
        REQUIRE(m == l[r]);
        REQUIRE(rdoor_rank(l[r], n, k, &rk) == RdResult::Ok);
        REQUIRE(rk == r);
        const RdResult x = rdoor_next(l[r], n, k, &nx);
        if (r + 1u < l.size()) {
          REQUIRE(x == RdResult::Ok);
          REQUIRE(nx == l[r + 1u]);
          REQUIRE(pop(l[r] ^ l[r + 1u]) == 2u);  // the Gray property of the oracle itself
        } else {
          REQUIRE(x == RdResult::NoNext);
        }
      }
      u64 m = 5;
      REQUIRE(rdoor_unrank(n, k, l.size(), &m) == RdResult::RankTooLarge);
      REQUIRE(m == 5u);
    }
  }
}

TEST_CASE("revdoor: header examples", "[revdoor]") {
  u64 v = 0;
  const u64 r52[] = {0x03, 0x06, 0x05, 0x0C, 0x0A, 0x09, 0x18, 0x14, 0x12, 0x11};
  for (u32 r = 0; r < 10u; ++r) {
    CHECK(rdoor_unrank(5, 2, r, &v) == RdResult::Ok);
    CHECK(v == r52[r]);
    u64 rk = 99;
    CHECK(rdoor_rank(r52[r], 5, 2, &rk) == RdResult::Ok);
    CHECK(rk == r);
  }
  const u64 r43[] = {0x7, 0xD, 0xE, 0xB};
  for (u32 r = 0; r < 4u; ++r) {
    CHECK(rdoor_unrank(4, 3, r, &v) == RdResult::Ok);
    CHECK(v == r43[r]);
  }
  const u64 r41[] = {1, 2, 4, 8};
  for (u32 r = 0; r < 4u; ++r) {
    CHECK(rdoor_unrank(4, 1, r, &v) == RdResult::Ok);
    CHECK(v == r41[r]);
  }
  struct G { u32 n, k; u64 rank, mask; };
  const G g[] = {
      {10, 4, 100, 0x151},
      {10, 4, 0, 0xF},
      {10, 4, 209, 0x207},
      {20, 7, 12345, 0x19A18},
      {32, 16, 100000000ull, 0x3A951937ull},
      {64, 2, 0, 0x3},
      {64, 2, 1000, 0x200400000000ull},
      {64, 2, 2015, 0x8000000000000001ull},
      {64, 1, 63, 0x8000000000000000ull},
      {64, 3, 5000, 0x140000200ull},
      {64, 10, 100000000000ull, 0x2080004280180421ull},
      {64, 16, 100000000000000ull, 0x45149420A00C02Cull},
      {40, 20, 100000000000ull, 0xE666B0256Eull},
      {64, 32, 0, 0xFFFFFFFFull},
      {64, 32, 1, 0x1BFFFFFFFull},
      {64, 32, 2, 0x1EFFFFFFFull},
      {64, 32, 1832624140942590533ull, 0x800000007FFFFFFFull},
      {64, 32, 1000000000000000000ull, 0xCED47E0752C9C4B8ull},
      {64, 40, 100000000000000000ull, 0xCD8ED9F5FBC7B155ull},
      {64, 63, 0, 0x7FFFFFFFFFFFFFFFull},
      {64, 63, 63, 0xBFFFFFFFFFFFFFFFull},
      {64, 64, 0, 0xFFFFFFFFFFFFFFFFull},
      {64, 0, 0, 0},
  };
  for (const G& e : g) {
    u64 rk = 99;
    CHECK(rdoor_unrank(e.n, e.k, e.rank, &v) == RdResult::Ok);
    CHECK(v == e.mask);
    CHECK(rdoor_rank(e.mask, e.n, e.k, &rk) == RdResult::Ok);
    CHECK(rk == e.rank);
  }
  CHECK(rdoor_unrank(5, 2, 10, &v) == RdResult::RankTooLarge);
  CHECK(rdoor_unrank(64, 1, 64, &v) == RdResult::RankTooLarge);
  CHECK(rdoor_unrank(0, 0, 1, &v) == RdResult::RankTooLarge);
  struct N { u64 a; u32 n, k; u64 b; };
  const N nx[] = {{0x03, 5, 2, 0x06}, {0x06, 5, 2, 0x05}, {0x05, 5, 2, 0x0C}, {0x0C, 5, 2, 0x0A}, {0x12, 5, 2, 0x11}, {0x151, 10, 4, 0x170}, {0x8000000000000002ull, 64, 2, 0x8000000000000001ull},
                  {0xCED47E0752C9C4B8ull, 64, 32, 0xCED47E0752C9C4B4ull}, {0xFFFFFFFFull, 64, 32, 0x1BFFFFFFFull}};
  for (const N& e : nx) {
    CHECK(rdoor_next(e.a, e.n, e.k, &v) == RdResult::Ok);
    CHECK(v == e.b);
  }
  CHECK(rdoor_next(0x11, 5, 2, &v) == RdResult::NoNext);
  CHECK(rdoor_next(0x8000000000000001ull, 64, 2, &v) == RdResult::NoNext);
  CHECK(rdoor_next(0x800000007FFFFFFFull, 64, 32, &v) == RdResult::NoNext);
  CHECK(rdoor_next(0x8000000000000000ull, 64, 1, &v) == RdResult::NoNext);
  CHECK(rdoor_next(0, 64, 0, &v) == RdResult::NoNext);
}

TEST_CASE("revdoor: first and last of every pair, Gray step and round trips at every n up to 64", "[revdoor]") {
  for (u32 n = 1; n <= 64u; ++n) {
    for (u32 k = 0; k <= n; ++k) {
      const u64 cnt = binom_ref(n, k);
      u64 first = 0, last = 0, rk = 0, nx = 0;
      REQUIRE(rdoor_unrank(n, k, 0, &first) == RdResult::Ok);
      const u64 low = (k == 64u) ? ~u64{0} : ((u64{1} << k) - 1u);
      REQUIRE(first == low);
      REQUIRE(rdoor_unrank(n, k, cnt - 1u, &last) == RdResult::Ok);
      const u64 expect_last = (k == 0u) ? u64{0} : ((u64{1} << (n - 1u)) | ((k == 1u) ? u64{0} : ((u64{1} << (k - 1u)) - 1u)));
      REQUIRE(last == expect_last);
      REQUIRE(rdoor_rank(last, n, k, &rk) == RdResult::Ok);
      REQUIRE(rk == cnt - 1u);
      REQUIRE(rdoor_next(last, n, k, &nx) == RdResult::NoNext);
      if (cnt > 1u) {
        u64 second = 0;
        REQUIRE(rdoor_next(first, n, k, &second) == RdResult::Ok);
        u64 chk = 0;
        REQUIRE(rdoor_unrank(n, k, 1, &chk) == RdResult::Ok);
        REQUIRE(second == chk);
        REQUIRE(pop(first ^ second) == 2u);
        u64 prelast = 0, again = 0;
        REQUIRE(rdoor_unrank(n, k, cnt - 2u, &prelast) == RdResult::Ok);
        REQUIRE(rdoor_next(prelast, n, k, &again) == RdResult::Ok);
        REQUIRE(again == last);
        REQUIRE(pop(prelast ^ last) == 2u);
      }
    }
  }
}

TEST_CASE("revdoor: random ranks at every (n, k) up to 64: round trip, next, Gray step", "[revdoor]") {
  u64 seed = 0x9E3779B97F4A7C15ull;
  for (u32 n = 17; n <= 64u; ++n) {
    for (u32 k = 0; k <= n; ++k) {
      const u64 cnt = binom_ref(n, k);
      for (int t = 0; t < 25; ++t) {
        const u64 r = xorshift(seed) % cnt;
        u64 m = 0, rk = 0, nx = 0, ex = 0;
        REQUIRE(rdoor_unrank(n, k, r, &m) == RdResult::Ok);
        REQUIRE(pop(m) == k);
        REQUIRE((n == 64u || (m >> n) == 0u));
        REQUIRE(rdoor_rank(m, n, k, &rk) == RdResult::Ok);
        REQUIRE(rk == r);
        const RdResult x = rdoor_next(m, n, k, &nx);
        if (r + 1u < cnt) {
          REQUIRE(rdoor_unrank(n, k, r + 1u, &ex) == RdResult::Ok);
          REQUIRE(x == RdResult::Ok);
          REQUIRE(nx == ex);
          REQUIRE(pop(m ^ nx) == 2u);
        } else {
          REQUIRE(x == RdResult::NoNext);
        }
      }
    }
  }
}

TEST_CASE("revdoor: errors, precedence and untouched outputs", "[revdoor]") {
  u64 v = 123;
  CHECK(rdoor_count(0, 0, nullptr) == RdResult::NullArgument);
  CHECK(rdoor_rank(0, 0, 0, nullptr) == RdResult::NullArgument);
  CHECK(rdoor_unrank(0, 0, 0, nullptr) == RdResult::NullArgument);
  CHECK(rdoor_next(0, 0, 0, nullptr) == RdResult::NullArgument);
  CHECK(rdoor_count(65, 0, nullptr) == RdResult::NullArgument);  // null before arguments
  CHECK(rdoor_count(65, 0, &v) == RdResult::BadArgument);
  CHECK(rdoor_count(5, 6, &v) == RdResult::BadArgument);
  CHECK(rdoor_count(4294967295u, 4294967295u, &v) == RdResult::BadArgument);
  CHECK(rdoor_rank(0, 65, 0, &v) == RdResult::BadArgument);
  CHECK(rdoor_unrank(5, 6, 0, &v) == RdResult::BadArgument);
  CHECK(rdoor_next(0, 4294967295u, 0, &v) == RdResult::BadArgument);
  CHECK(rdoor_rank(0x20, 5, 2, &v) == RdResult::BadMask);
  CHECK(rdoor_rank(0x7, 5, 2, &v) == RdResult::BadMask);
  CHECK(rdoor_rank(0x0, 5, 2, &v) == RdResult::BadMask);
  CHECK(rdoor_rank(0x40, 5, 1, &v) == RdResult::BadMask);
  CHECK(rdoor_rank(0xFFFFFFFFFFFFFFFFull, 64, 63, &v) == RdResult::BadMask);
  CHECK(rdoor_rank(0x8000000000000001ull, 63, 2, &v) == RdResult::BadMask);  // bit 63 with n = 63
  CHECK(rdoor_next(0x8000000000000001ull, 63, 2, &v) == RdResult::BadMask);
  CHECK(rdoor_next(0x20, 5, 2, &v) == RdResult::BadMask);
  CHECK(rdoor_next(0x1, 0, 0, &v) == RdResult::BadMask);
  CHECK(rdoor_rank(0x1, 0, 0, &v) == RdResult::BadMask);
  CHECK(v == 123u);
  CHECK(rdoor_unrank(5, 2, 10, &v) == RdResult::RankTooLarge);
  CHECK(rdoor_unrank(5, 2, ~u64{0}, &v) == RdResult::RankTooLarge);
  CHECK(rdoor_unrank(64, 32, 1832624140942590534ull, &v) == RdResult::RankTooLarge);
  CHECK(v == 123u);
  CHECK(rdoor_unrank(0, 0, 0, &v) == RdResult::Ok);
  CHECK(v == 0u);
  CHECK(rdoor_rank(0, 0, 0, &v) == RdResult::Ok);
  CHECK(v == 0u);
  CHECK(rdoor_next(0, 0, 0, &v) == RdResult::NoNext);
  CHECK(rdoor_next(0, 7, 0, &v) == RdResult::NoNext);
}
