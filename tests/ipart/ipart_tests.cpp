// Tests for core/ipart. Extents, oracles, gold digests and mutation results: docs/ipart.md. Owned by the ipart contributor.
// Oracles here are independent of the library: the partition list of a triple comes from direct lexicographic enumeration by
// first-part recursion (a different method from the library's DP table), and array validity is re-derived from the contract.
#include <catch2/catch_test_macros.hpp>
#include <array>
#include <cstdint>
#include <vector>
#include "ipart.h"

using lumora::ipart::IpResult;
using lumora::ipart::ipart_count;
using lumora::ipart::ipart_next;
using lumora::ipart::ipart_rank;
using lumora::ipart::ipart_unrank;
using u8 = std::uint8_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

namespace {
// Independent oracle: enumerates the partitions of n into exactly k parts, each 1..m, in lexicographic order
// (parts[0] dominant, smaller first) by first-part recursion. No completion counting, no table.
void oracle_gen(u32 n, u32 k, u32 m, u32 cap, std::vector<u8>& cur, std::vector<std::vector<u8>>& out) {
  if (k == 0) {
    if (n == 0) out.push_back(cur);
    return;
  }
  if (n < k) return;  // infeasible: every part is at least 1
  const u32 lo = (n + k - 1u) / k;  // ceil(n / k), at least 1 since n >= k
  u32 hi = n - (k - 1u);
  if (cap < hi) hi = cap;
  if (m < hi) hi = m;
  for (u32 a = lo; a <= hi; ++a) {
    cur.push_back((u8)a);
    oracle_gen(n - a, k - 1, m, a, cur, out);
    cur.pop_back();
  }
}
std::vector<std::vector<u8>> oracle_partitions(u32 n, u32 k, u32 m) {
  std::vector<std::vector<u8>> out;
  std::vector<u8> cur;
  oracle_gen(n, k, m, 32u, cur, out);
  return out;
}
u64 oracle_count(u32 n, u32 k, u32 m) {
  u64 c = 0;
  std::vector<u8> cur;
  // Counted by enumeration, not by a formula.
  std::vector<std::vector<u8>> tmp;
  oracle_gen(n, k, m, 32u, cur, tmp);
  c = tmp.size();
  return c;
}
// Independent validity re-derivation: k = 0 valid only for n = 0; otherwise every part from 1 to m, the parts not
// increasing, the sum equal to n.
bool oracle_valid(const u8* parts, u32 k, u32 n, u32 m) {
  if (k == 0) return n == 0;
  u32 prev = m;
  u32 sum = 0;
  for (u32 i = 0; i < k; ++i) {
    if (parts[i] == 0 || parts[i] > m) return false;
    if (parts[i] > prev) return false;
    prev = parts[i];
    sum += parts[i];
  }
  return sum == n;
}
u64 fnv_update(u64 h, u32 byte) {
  h ^= byte;
  h *= 1099511628211ull;  // 0x100000001B3
  return h;
}
constexpr u64 kFnvBasis = 14695981039346656037ull;
}  // namespace

TEST_CASE("ipart A count all triples", "[ipart]") {
  u64 mismatches = 0, triples = 0, positive = 0, total = 0, mx = 0, fails = 0;
  for (u32 n = 0; n <= 32; ++n) {
    for (u32 k = 0; k <= 32; ++k) {
      for (u32 m = 1; m <= 32; ++m) {
        ++triples;
        u64 out = 999;
        if (ipart_count(n, k, m, &out) != IpResult::Ok) ++fails;
        const u64 want = oracle_count(n, k, m);
        if (out != want) ++mismatches;
        if (want) {
          ++positive;
          total += want;
          if (want > mx) mx = want;
        }
      }
    }
  }
  // m = 0, m = 33, n = 33, k = 33, 4294967295: BadArgument, out untouched.
  u64 out = 777;
  const u32 bad_args[][3] = {{0, 0, 0}, {1, 1, 0}, {1, 1, 33}, {33, 1, 1}, {1, 33, 1}, {4294967295u, 1, 1}, {1, 4294967295u, 1}, {1, 1, 4294967295u}};
  for (auto& b : bad_args) {
    if (ipart_count(b[0], b[1], b[2], &out) != IpResult::BadArgument) ++fails;
    if (out != 777) ++fails;
  }
  if (ipart_count(0, 0, 1, nullptr) != IpResult::NullArgument) ++fails;
  CHECK(mismatches == 0);
  CHECK(fails == 0);
  CHECK(triples == 34848);
  CHECK(positive == 15323);
  CHECK(total == 1039623);
  CHECK(mx == 919);
}

namespace {
// One U-extent case: every (n, k, m) in the n and m ranges, every partition. Per partition: unrank gives the exact
// bytes, rank gives the index, next gives the successor, rank(successor) = index + 1, and NoNext at every last.
// Also recomputes the FNV-1a 64 digest of the partition stream (gold: tools/ipart_ref.py digest, see docs/ipart.md).
void u_extent(u32 n0, u32 n1, u32 m0, u32 m1, u64 want_digest, u64 want_partitions) {
  u64 bad = 0, parts = 0, calls = 0;
  u64 h = kFnvBasis;
  for (u32 n = n0; n <= n1; ++n) {
    for (u32 k = 0; k <= 32; ++k) {
      for (u32 m = m0; m <= m1; ++m) {
        const auto list = oracle_partitions(n, k, m);
        for (size_t i = 0; i < list.size(); ++i) {
          ++parts;
          h = fnv_update(h, n);
          h = fnv_update(h, k);
          h = fnv_update(h, m);
          for (u8 b : list[i]) h = fnv_update(h, b);
          std::array<u8, 33> buf{};
          buf[k] = 0xA5;  // canary past the array
          ++calls;
          if (ipart_unrank(n, k, m, i, buf.data()) != IpResult::Ok) {
            ++bad;
            continue;
          }
          for (u32 j = 0; j < k; ++j)
            if (buf[j] != list[i][j]) ++bad;
          if (buf[k] != 0xA5) ++bad;
          const u8 empty_anchor = 0x77;
          const u8* src = list[i].empty() ? &empty_anchor : list[i].data();  // a non-null pointer even for the empty partition
          u64 r = 999;
          ++calls;
          if (ipart_rank(src, k, n, m, &r) != IpResult::Ok || r != i) ++bad;
          std::array<u8, 33> nxt{};
          for (u32 j = 0; j < k; ++j) nxt[j] = list[i][j];
          ++calls;
          const IpResult rc = ipart_next(nxt.data(), k, n, m);
          if (i + 1 == list.size()) {
            if (rc != IpResult::NoNext) ++bad;
          } else {
            if (rc != IpResult::Ok) ++bad;
            for (u32 j = 0; j < k; ++j)
              if (nxt[j] != list[i + 1][j]) ++bad;
            u64 r2 = 999;
            ++calls;
            if (ipart_rank(nxt.data(), k, n, m, &r2) != IpResult::Ok || r2 != i + 1) ++bad;
          }
        }
      }
    }
  }
  CHECK(bad == 0);
  CHECK(parts == want_partitions);
  CHECK(h == want_digest);
}
}  // namespace

TEST_CASE("ipart U n 0 to 20", "[ipart]") { u_extent(0, 20, 1, 32, 176270164915792935ull, 71746); }
TEST_CASE("ipart U n 21 to 24", "[ipart]") { u_extent(21, 24, 1, 32, 11641933870095920298ull, 115261); }
TEST_CASE("ipart U n 25 to 27", "[ipart]") { u_extent(25, 27, 1, 32, 11979211484784084936ull, 178665); }
TEST_CASE("ipart U n 28 to 29", "[ipart]") { u_extent(28, 29, 1, 32, 9284092235338454372ull, 195341); }
TEST_CASE("ipart U n 30", "[ipart]") { u_extent(30, 30, 1, 32, 15653743208819017557ull, 130369); }
TEST_CASE("ipart U n 31", "[ipart]") { u_extent(31, 31, 1, 32, 11748930971849154412ull, 157651); }
TEST_CASE("ipart U n 32 m 1 to 16", "[ipart]") { u_extent(32, 32, 1, 16, 7080128409613676746ull, 58777); }
TEST_CASE("ipart U n 32 m 17 to 32", "[ipart]") { u_extent(32, 32, 17, 32, 5816752992719771026ull, 131813); }

TEST_CASE("ipart U tally", "[ipart]") {
  // The U cases partition the space of all 1,039,623 partitions with no overlap; the per-case counts add up.
  CHECK(71746ull + 115261ull + 178665ull + 195341ull + 130369ull + 157651ull + 58777ull + 131813ull == 1039623ull);
}

TEST_CASE("ipart BadParts small grid", "[ipart]") {
  // Exhaustive small grid: n 0..12, k 0..4, m 1..6, every array of k bytes with each value 0..m + 1 (k = 0: the empty array).
  u64 arrays = 0, accepted = 0, rejected = 0, bad = 0;
  for (u32 n = 0; n <= 12; ++n) {
    for (u32 k = 0; k <= 4; ++k) {
      for (u32 m = 1; m <= 6; ++m) {
        const u32 base = m + 2u;  // values 0..m + 1
        u64 combos = 1;
        for (u32 i = 0; i < k; ++i) combos *= base;
        for (u64 c = 0; c < combos; ++c) {
          u8 arr[4] = {0, 0, 0, 0};
          u64 t = c;
          for (u32 i = 0; i < k; ++i) {
            arr[i] = (u8)(t % base);
            t /= base;
          }
          ++arrays;
          const bool valid = oracle_valid(arr, k, n, m);
          if (valid) {
            ++accepted;
          } else {
            ++rejected;
          }
          u64 out = 123456;
          const IpResult rc = ipart_rank(arr, k, n, m, &out);
          if (rc == IpResult::Ok) {
            if (!valid) ++bad;
          } else {
            if (rc != IpResult::BadParts) ++bad;
            if (valid) ++bad;
            if (out != 123456) ++bad;  // out untouched on failure
          }
          u8 before[4] = {arr[0], arr[1], arr[2], arr[3]};
          u8 arr2[4] = {arr[0], arr[1], arr[2], arr[3]};
          const IpResult rc2 = ipart_next(arr2, k, n, m);
          if (valid) {
            if (rc2 != IpResult::Ok && rc2 != IpResult::NoNext) ++bad;
          } else {
            if (rc2 != IpResult::BadParts) ++bad;
            for (u32 i = 0; i < 4; ++i)
              if (arr2[i] != before[i]) ++bad;  // array untouched on failure
          }
        }
      }
    }
  }
  CHECK(bad == 0);
  CHECK(arrays == 133640);
  CHECK(accepted == 323);
  CHECK(rejected == 133317);
}

TEST_CASE("ipart BadParts seeded sample", "[ipart]") {
  // Labelled seeded sample over the full grid (not exhaustive): n, k 0..32, m 1..32, bytes 0..33, xorshift64, pinned seed.
  u64 st = 0x9E3779B97F4A7C15ull;
  auto rnd = [&]() {
    st ^= st << 13;
    st ^= st >> 7;
    st ^= st << 17;
    return st;
  };
  u64 arrays = 0, accepted = 0, rejected = 0, bad = 0;
  for (u32 s = 0; s < 20000; ++s) {
    const u32 n = (u32)(rnd() % 33u);
    const u32 k = (u32)(rnd() % 33u);
    const u32 m = 1u + (u32)(rnd() % 32u);
    u8 arr[33];
    for (u32 i = 0; i < k; ++i) arr[i] = (u8)(rnd() % 34u);
    ++arrays;
    const bool valid = oracle_valid(arr, k, n, m);
    if (valid) {
      ++accepted;
    } else {
      ++rejected;
    }
    u64 out = 123456;
    const IpResult rc = ipart_rank(arr, k, n, m, &out);
    if (rc == IpResult::Ok) {
      if (!valid) ++bad;
    } else {
      if (rc != IpResult::BadParts) ++bad;
      if (valid) ++bad;
      if (out != 123456) ++bad;
    }
    u8 arr2[33];
    for (u32 i = 0; i < 33; ++i) arr2[i] = (i < k) ? arr[i] : 0xA5;
    const IpResult rc2 = ipart_next(arr2, k, n, m);
    if (valid) {
      if (rc2 != IpResult::Ok && rc2 != IpResult::NoNext) ++bad;
    } else {
      if (rc2 != IpResult::BadParts) ++bad;
      for (u32 i = 0; i < 33; ++i)
        if (arr2[i] != ((i < k) ? arr[i] : (u8)0xA5)) ++bad;
    }
  }
  CHECK(bad == 0);
  CHECK(arrays == 20000);
  CHECK(accepted == 33);
  CHECK(rejected == 19967);
}

TEST_CASE("ipart E next classes", "[ipart]") {
  // Class of a partition: the first position whose byte changes under next (ordered classes, first match wins: the first
  // differing position is unique, so the classes do not overlap). NoNext partitions are the last ones.
  u64 cls[32] = {};
  u64 last = 0, moved = 0, bad = 0;
  for (u32 n = 0; n <= 32; ++n) {
    for (u32 k = 0; k <= 32; ++k) {
      for (u32 m = 1; m <= 32; ++m) {
        const auto list = oracle_partitions(n, k, m);
        for (const auto& p : list) {
          std::array<u8, 33> nxt{};
          for (u32 j = 0; j < k; ++j) nxt[j] = p[j];
          if (ipart_next(nxt.data(), k, n, m) == IpResult::NoNext) {
            ++last;
            continue;
          }
          ++moved;
          u32 pos = k;
          for (u32 j = 0; j < k; ++j) {
            if (nxt[j] != p[j]) {
              pos = j;
              break;  // first match wins
            }
          }
          if (pos >= k) {
            ++bad;
          } else {
            ++cls[pos];
          }
        }
      }
    }
  }
  u64 sum = 0;
  for (u32 i = 0; i < 32; ++i) sum += cls[i];
  CHECK(bad == 0);
  CHECK(last == 15323);
  CHECK(moved == 1024300);
  CHECK(sum == moved);
  // Per-class counts pinned from the reference run (docs/ipart.md). Empty classes: 10 to 31 (a change at position i
  // needs n >= 3i + 4, so i >= 10 needs n >= 34).
  const u64 want_cls[32] = {85579, 213390, 280990, 230147, 131853, 56915, 19281, 5078, 978, 89, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  for (u32 i = 0; i < 32; ++i) CHECK(cls[i] == want_cls[i]);
}

TEST_CASE("ipart F boundaries and examples", "[ipart]") {
  u64 bad = 0;
  u64 out = 0;
  // Header count examples.
  const u32 cnt[][4] = {{0, 0, 1, 1}, {5, 0, 3, 0}, {4, 2, 3, 2}, {4, 2, 2, 1}, {6, 3, 3, 2}, {6, 3, 4, 3}, {7, 3, 7, 4}, {8, 4, 4, 4}, {10, 4, 5, 7}, {12, 5, 6, 11}, {16, 6, 8, 31}, {20, 7, 9, 70}, {24, 8, 12, 174}, {30, 9, 10, 411}, {32, 8, 32, 919}, {32, 10, 32, 807}, {32, 16, 32, 231}, {32, 1, 32, 1}, {32, 1, 31, 0}, {32, 2, 31, 16}, {32, 32, 32, 1}, {32, 32, 1, 1}, {5, 5, 1, 1}, {5, 2, 1, 0}};
  for (auto& c : cnt) {
    if (ipart_count(c[0], c[1], c[2], &out) != IpResult::Ok || out != c[3]) ++bad;
  }
  // Header rank and unrank examples.
  const u8 r42[] = {2, 2}, r31[] = {3, 1}, r3322[] = {3, 3, 2, 2}, r4321[] = {4, 3, 2, 1}, r5221[] = {5, 2, 2, 1}, r5311[] = {5, 3, 1, 1};
  const u8 r52221[] = {5, 2, 2, 2, 1}, r553111[] = {5, 5, 3, 1, 1, 1}, r6551111[] = {6, 5, 5, 1, 1, 1, 1};
  const u8 r84333111[] = {8, 4, 3, 3, 3, 1, 1, 1};
  const u8 rbig[] = {11, 4, 4, 4, 3, 3, 2, 1}, r48[] = {4, 4, 4, 4, 4, 4, 4, 4}, rlast[] = {25, 1, 1, 1, 1, 1, 1, 1};
  const u8 r311[] = {31, 1}, r32[] = {32};
  const struct {
    const u8* p;
    u32 k, n, m;
    u64 r;
  } rex[] = {{r42, 2, 4, 3, 0}, {r31, 2, 4, 3, 1}, {r3322, 4, 10, 5, 0}, {r4321, 4, 10, 5, 3}, {r5221, 4, 10, 5, 5}, {r5311, 4, 10, 5, 6}, {r52221, 5, 12, 6, 6}, {r553111, 6, 16, 8, 15}, {r6551111, 7, 20, 9, 35}, {r84333111, 8, 24, 12, 100}, {rbig, 8, 32, 32, 500}, {r48, 8, 32, 32, 0}, {rlast, 8, 32, 32, 918}, {r311, 2, 32, 31, 15}, {r32, 1, 32, 32, 0}};
  for (auto& e : rex) {
    if (ipart_rank(e.p, e.k, e.n, e.m, &out) != IpResult::Ok || out != e.r) ++bad;
    u8 buf[33];
    for (auto& b : buf) b = 0xA5;
    if (ipart_unrank(e.n, e.k, e.m, e.r, buf) != IpResult::Ok) ++bad;
    for (u32 j = 0; j < e.k; ++j)
      if (buf[j] != e.p[j]) ++bad;
  }
  u8 dummy = 0x77;
  if (ipart_rank(&dummy, 0, 0, 1, &out) != IpResult::Ok || out != 0) ++bad;  // empty partition, rank 0
  {
    u8 buf[4] = {0xA5, 0xA5, 0xA5, 0xA5};
    if (ipart_unrank(0, 0, 1, 0, buf) != IpResult::Ok) ++bad;
    for (u8 b : buf)
      if (b != 0xA5) ++bad;  // no byte written
  }
  // Header BadParts examples.
  const u8 b1[] = {1, 3}, b2[] = {4, 1}, b3[] = {4, 0}, b4[] = {3, 2, 1}, b5[] = {2, 3, 2}, b6[] = {2, 2, 1};
  const struct {
    const u8* p;
    u32 k, n, m;
  } bex[] = {{b1, 2, 4, 3}, {b2, 2, 5, 3}, {b3, 2, 4, 4}, {b4, 3, 6, 2}, {b5, 3, 7, 3}, {b6, 3, 6, 4}, {&dummy, 0, 1, 3}};
  for (auto& e : bex) {
    out = 999;
    if (ipart_rank(e.p, e.k, e.n, e.m, &out) != IpResult::BadParts || out != 999) ++bad;
  }
  // Header next and NoNext examples.
  {
    u8 a1[] = {2, 2}, w1[] = {3, 1}, a2[] = {3, 3, 2, 2}, w2[] = {3, 3, 3, 1}, a3[] = {3, 3, 3, 1}, w3[] = {4, 2, 2, 2}, a4[] = {4, 4, 1, 1}, w4[] = {5, 2, 2, 1}, a5[] = {4, 4, 4, 4, 4, 4, 4, 4}, w5[] = {5, 4, 4, 4, 4, 4, 4, 3};
    const struct {
      u8* a;
      const u8* w;
      u32 k, n, m;
    } nex[] = {{a1, w1, 2, 4, 3}, {a2, w2, 4, 10, 5}, {a3, w3, 4, 10, 5}, {a4, w4, 4, 10, 5}, {a5, w5, 8, 32, 32}};
    for (auto& e : nex) {
      if (ipart_next(e.a, e.k, e.n, e.m) != IpResult::Ok) ++bad;
      for (u32 j = 0; j < e.k; ++j)
        if (e.a[j] != e.w[j]) ++bad;
    }
    u8 l1[] = {3, 1}, l2[] = {5, 3, 1, 1}, l3[] = {32};
    if (ipart_next(l1, 2, 4, 3) != IpResult::NoNext) ++bad;
    if (ipart_next(l2, 4, 10, 5) != IpResult::NoNext) ++bad;
    if (ipart_next(l3, 1, 32, 32) != IpResult::NoNext) ++bad;
    if (ipart_next(&dummy, 0, 0, 1) != IpResult::NoNext) ++bad;
  }
  // RankTooLarge examples, arrays untouched.
  {
    u8 buf[33];
    for (auto& b : buf) b = 0xA5;
    if (ipart_unrank(4, 2, 3, 2, buf) != IpResult::RankTooLarge) ++bad;
    if (ipart_unrank(5, 0, 3, 0, buf) != IpResult::RankTooLarge) ++bad;
    if (ipart_unrank(32, 1, 31, 0, buf) != IpResult::RankTooLarge) ++bad;
    for (u8 b : buf)
      if (b != 0xA5) ++bad;
  }
  // Nulls, also at k = 0.
  if (ipart_count(0, 0, 1, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_rank(nullptr, 0, 0, 1, &out) != IpResult::NullArgument) ++bad;
  if (ipart_rank(&dummy, 0, 0, 1, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_unrank(0, 0, 1, 0, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_next(nullptr, 0, 0, 1) != IpResult::NullArgument) ++bad;
  // Check order: a null pointer wins over BadArgument in every function.
  if (ipart_count(33, 1, 1, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_count(1, 1, 0, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_rank(nullptr, 1, 33, 1, &out) != IpResult::NullArgument) ++bad;
  if (ipart_rank(nullptr, 2, 4, 0, &out) != IpResult::NullArgument) ++bad;
  if (ipart_unrank(33, 1, 1, 0, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_unrank(1, 1, 0, 0, nullptr) != IpResult::NullArgument) ++bad;
  if (ipart_next(nullptr, 1, 33, 1) != IpResult::NullArgument) ++bad;
  if (ipart_next(nullptr, 2, 4, 0) != IpResult::NullArgument) ++bad;
  // BadArgument for 33 and 4294967295 in every argument, every function; arrays and out untouched.
  {
    u8 buf[4] = {1, 2, 3, 4};
    out = 555;
    if (ipart_rank(buf, 1, 33, 1, &out) != IpResult::BadArgument || out != 555) ++bad;
    if (ipart_rank(buf, 33, 1, 1, &out) != IpResult::BadArgument || out != 555) ++bad;
    if (ipart_rank(buf, 1, 1, 33, &out) != IpResult::BadArgument || out != 555) ++bad;
    if (ipart_rank(buf, 1, 1, 0, &out) != IpResult::BadArgument || out != 555) ++bad;
    if (ipart_rank(buf, 1, 4294967295u, 1, &out) != IpResult::BadArgument || out != 555) ++bad;
    if (ipart_unrank(33, 1, 1, 0, buf) != IpResult::BadArgument) ++bad;
    if (ipart_unrank(1, 33, 1, 0, buf) != IpResult::BadArgument) ++bad;
    if (ipart_unrank(1, 1, 33, 0, buf) != IpResult::BadArgument) ++bad;
    if (ipart_unrank(1, 1, 0, 0, buf) != IpResult::BadArgument) ++bad;
    if (ipart_unrank(1, 1, 4294967295u, 0, buf) != IpResult::BadArgument) ++bad;
    if (ipart_next(buf, 1, 33, 1) != IpResult::BadArgument) ++bad;
    if (ipart_next(buf, 33, 1, 1) != IpResult::BadArgument) ++bad;
    if (ipart_next(buf, 1, 1, 33) != IpResult::BadArgument) ++bad;
    if (ipart_next(buf, 1, 1, 0) != IpResult::BadArgument) ++bad;
    if (buf[0] != 1 || buf[1] != 2 || buf[2] != 3 || buf[3] != 4) ++bad;
  }
  // Boundaries: m = 1, k = 1, k = n, k above n, n = 32 k = m = 32.
  {
    u8 ones[33];
    if (ipart_unrank(5, 5, 1, 0, ones) != IpResult::Ok) ++bad;
    for (u32 i = 0; i < 5; ++i)
      if (ones[i] != 1) ++bad;
    if (ipart_next(ones, 5, 5, 1) != IpResult::NoNext) ++bad;
    u8 one[1];
    if (ipart_unrank(32, 1, 32, 0, one) != IpResult::Ok || one[0] != 32) ++bad;
    u8 kn[6];
    if (ipart_unrank(6, 6, 3, 0, kn) != IpResult::Ok) ++bad;
    for (u32 i = 0; i < 6; ++i)
      if (kn[i] != 1) ++bad;
    u8 mx[32];
    if (ipart_unrank(32, 32, 32, 0, mx) != IpResult::Ok) ++bad;
    for (u32 i = 0; i < 32; ++i)
      if (mx[i] != 1) ++bad;
    if (ipart_next(mx, 32, 32, 32) != IpResult::NoNext) ++bad;
    u8 kabove[3] = {1, 1, 1};
    out = 999;
    if (ipart_rank(kabove, 3, 2, 5, &out) != IpResult::BadParts) ++bad;  // k above n: the sum cannot match
  }
  CHECK(bad == 0);
}
