// Tests for core/norun (run-limited binary word ranking). Evidence label: unit tests only (local sanitizer runs are reported separately from CI; see docs/norun.md).
// Oracles in this file do not use the library: a naive-sum count table per r (no sliding window), a validity test by shifted ANDs, a recursive depth-first enumeration of the valid words
// in numeric order (extent B) and a plain increment-and-test over all masks (extent U). The goldens (FNV-style digests over whole 64-bit values, tallies) come from tools/norun_ref.py,
// which counts with a run-state automaton DP and ranks most significant symbol first. The naive-sum table shares the window recurrence with the library, so the independent count
// evidence is the reference digest.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>
#include "norun.h"
using namespace lumora::norun;
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kFnv0 = 0xcbf29ce484222325ULL;
constexpr u64 kFnvP = 0x100000001b3ULL;
constexpr u64 kSent = 0xA5A5A5A55A5A5A5AULL;
constexpr u64 kMax64 = 0xFFFFFFFFFFFFFFFFULL;
constexpr u32 kLimU = 17u;        // extent U: n up to this, every r, every mask below 2^(n+1)
constexpr u64 kLimB = 300000u;    // extent B: n above kLimU and count at most this
constexpr u64 kStepB = 64u;       // B round trips at index 0, count - 1 and every 64th index
constexpr u32 kNC = 16u;          // extent C: ranks per pair (4 anchors + 12 draws)
constexpr u32 kND = 20000u;       // extent D: ranks per pair
struct Walk { u32 nlo, nhi, rlo, rhi; u64 digest, words; u32 pairs; u64 run; };
struct CGold { u64 digest; u32 pairs, ranks, rej; };
constexpr u64 kCountDigest = 0xe8d46b185c6f6c4eULL;
constexpr u32 kDistinctCounts = 2077;
// max over all pairs of N(j, r) + N(j - 1 - r, r), j > r: 18446744073709551614 (below 2^64 = 18446744073709551616)
constexpr u64 kMaxPreSub = 18446744073709551614ULL;
constexpr u64 kBRoundTrips = 265170;
constexpr u64 kECases = 2162160, kEBelow = 349184, kETop = 4032;
const Walk kWalk[15] = {
  {0, 13, 1, 64, 0x3ea7497369442ef7ULL, 998891, 896, 49621},
  {14, 14, 1, 64, 0x69e2df338c20b301ULL, 995408, 64, 53168},
  {15, 15, 1, 64, 0x88598d1a40389066ULL, 1987771, 64, 109381},
  {16, 16, 1, 64, 0x49a8fca3921aa9adULL, 3969823, 64, 224481},
  {17, 17, 1, 32, 0xddf5efc6f595fc36ULL, 3734562, 32, 459742},
  {17, 17, 33, 64, 0x2c0ef30946622325ULL, 4194304, 32, 0},
  {18, 18, 1, 15, 0x83ecd0aa4639fb69ULL, 2992300, 15, 0},
  {18, 18, 16, 26, 0xf46831985dc83e65ULL, 2883572, 11, 0},
  {18, 18, 27, 37, 0xafe9e2bafc5e2325ULL, 2883584, 11, 0},
  {18, 18, 38, 48, 0xafe9e2bafc5e2325ULL, 2883584, 11, 0},
  {18, 18, 49, 59, 0xafe9e2bafc5e2325ULL, 2883584, 11, 0},
  {18, 18, 60, 64, 0xaa57f0402f262325ULL, 1310720, 5, 0},
  {19, 20, 1, 64, 0x8faf34a26d891ae1ULL, 657344, 7, 0},
  {21, 25, 1, 64, 0x8aca754d81204896ULL, 467866, 10, 0},
  {26, 64, 1, 64, 0x414059b9ff607e27ULL, 39, 39, 0},
};
const CGold kC[65] = {
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0, 0, 0, 0},
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 18
  {0xfb7e27c369a885c9ULL, 60, 960, 0},  // n 19
  {0x1f18803aa355e558ULL, 61, 976, 0},  // n 20
  {0x5847556499ac7407ULL, 62, 992, 0},  // n 21
  {0x3e8716f5e00ba223ULL, 62, 992, 0},  // n 22
  {0xbf244b76a6eacd13ULL, 62, 992, 0},  // n 23
  {0xaf094a770c5730cfULL, 62, 992, 0},  // n 24
  {0xb026b9aa42a19d3eULL, 62, 992, 0},  // n 25
  {0xd3911a1ef3a6f025ULL, 63, 1008, 0},  // n 26
  {0x52f86b69eda7819cULL, 63, 1008, 0},  // n 27
  {0x07a1e34b965ce285ULL, 63, 1008, 0},  // n 28
  {0xc031b7eeaf48a38bULL, 63, 1008, 0},  // n 29
  {0xef9ce08a3bc341f4ULL, 63, 1008, 0},  // n 30
  {0x6a360715eeb461a9ULL, 63, 1008, 0},  // n 31
  {0xd6b92aebe469bc1bULL, 63, 1008, 0},  // n 32
  {0x48057d3072ebab53ULL, 63, 1008, 0},  // n 33
  {0x9a4aa39dd58564cfULL, 63, 1008, 0},  // n 34
  {0x5b7260f7ecd915a0ULL, 63, 1008, 0},  // n 35
  {0xa785b78ed8447d10ULL, 63, 1008, 0},  // n 36
  {0x979b177b1c785ae9ULL, 63, 1008, 0},  // n 37
  {0x5ce1b0a745dd4400ULL, 63, 1008, 0},  // n 38
  {0xfe89bdccba7ade3fULL, 63, 1008, 0},  // n 39
  {0x240957aefe3a8e05ULL, 63, 1008, 0},  // n 40
  {0xa7d9cccb815c7130ULL, 63, 1008, 0},  // n 41
  {0x9359b02bc2f521ceULL, 63, 1008, 0},  // n 42
  {0x1f45aa43b87262adULL, 63, 1008, 0},  // n 43
  {0x4c3e76bb88daae7fULL, 63, 1008, 0},  // n 44
  {0x051e3d837a8a046dULL, 63, 1008, 0},  // n 45
  {0xb49e607ba6d86b0eULL, 63, 1008, 0},  // n 46
  {0xf6255fe0e21bd99fULL, 63, 1008, 0},  // n 47
  {0x989a14ccfc6cfd25ULL, 63, 1008, 0},  // n 48
  {0x83f58fa337d6ced4ULL, 63, 1008, 0},  // n 49
  {0x6f599489585f829eULL, 63, 1008, 0},  // n 50
  {0xe51643a344cae698ULL, 63, 1008, 0},  // n 51
  {0xced122a64d5b38beULL, 63, 1008, 0},  // n 52
  {0x52faa96343ffd2c4ULL, 63, 1008, 0},  // n 53
  {0xd14da52a9e4516f3ULL, 63, 1008, 0},  // n 54
  {0x36ca19202e5862d6ULL, 63, 1008, 0},  // n 55
  {0x99d087a903a9a11aULL, 63, 1008, 0},  // n 56
  {0xa9a288173e446ffcULL, 63, 1008, 0},  // n 57
  {0x0dbb3f7aa45852a2ULL, 63, 1008, 0},  // n 58
  {0x6a09b0eb841370a0ULL, 63, 1008, 0},  // n 59
  {0x00a41f055179c719ULL, 63, 1008, 0},  // n 60
  {0xc6deef551ae4b70fULL, 63, 1008, 0},  // n 61
  {0xa2e0987c0692d22aULL, 63, 1008, 0},  // n 62
  {0xd069ec615d9d7c8aULL, 63, 1008, 0},  // n 63
  {0xb3539b96f2b568d3ULL, 63, 1008, 0},  // n 64
};
const u32 kDPairs[12][2] = {{64, 3}, {64, 4}, {64, 8}, {64, 16}, {64, 32}, {64, 63}, {64, 64}, {63, 5}, {62, 10}, {61, 20}, {60, 40}, {60, 6}};
const CGold kD[12] = {
  {0xb05004b5d0021489ULL, 1, 20000, 0},  // (64, 3) count 98513851446415969
  {0x9ee1cc2b406cf7adULL, 1, 20000, 0},  // (64, 4) count 1899425365020742591
  {0xe141c533dc02cdcaULL, 1, 20000, 0},  // (64, 8) count 16441645170264743808
  {0x2d217cada2268433ULL, 1, 20000, 0},  // (64, 16) count 18439707800580653056
  {0x6527b7f2d4fbd18cULL, 1, 20000, 0},  // (64, 32) count 18446744000695107584
  {0xc069da9bce986126ULL, 1, 20000, 0},  // (64, 63) count 18446744073709551613
  {0x0c9a4a988d46f1c3ULL, 1, 20000, 0},  // (64, 64) count 18446744073709551615
  {0x6a332e75865aa7eeULL, 1, 20000, 0},  // (63, 5) count 3306249823176533408
  {0x7c0b94ac59dce89cULL, 1, 20000, 0},  // (62, 10) count 4491124674245723392
  {0xd76a442d9e431edfULL, 1, 20000, 0},  // (61, 20) count 2305795730345820160
  {0x903a7d40bc8d6a34ULL, 1, 20000, 0},  // (60, 40) count 1152921504595312640
  {0x5952f1d1e6d6b87dULL, 1, 20000, 0},  // (60, 6) count 727699576741806576
};
const u64 kE[65] = {
  0, 0,
  0x680e4b48008995a7ULL,  // r 2
  0x1559cf94fb21a02cULL,  // r 3
  0x1c4ee678175eaf77ULL,  // r 4
  0x65f057b24e725ef1ULL,  // r 5
  0xf1734034a45b790fULL,  // r 6
  0x4e79530e0303c99cULL,  // r 7
  0x1545a7e58e9a5757ULL,  // r 8
  0xa414f37029c90604ULL,  // r 9
  0x26a46525f4c88d57ULL,  // r 10
  0x74eec0d95657a084ULL,  // r 11
  0x0d37db9a07c3f30eULL,  // r 12
  0x4fb4c1bfd7b306b1ULL,  // r 13
  0x5e9c8bc52962bd53ULL,  // r 14
  0xa85ce9acb53e59d2ULL,  // r 15
  0xb2644a4fe0b7b017ULL,  // r 16
  0xc31dbb1fb0a5953cULL,  // r 17
  0x3e3fa38d78c89f86ULL,  // r 18
  0x5002a3c8a5fddcdfULL,  // r 19
  0x2f61a5c1dc1fe106ULL,  // r 20
  0xa6dc3cac87f88cc4ULL,  // r 21
  0x963213b07566267fULL,  // r 22
  0xa48eaaffd8b56d25ULL,  // r 23
  0x2d5175723ce82553ULL,  // r 24
  0xa4ceb390d3e57542ULL,  // r 25
  0xc405fdc08854217fULL,  // r 26
  0x8b3d963612c8c6d5ULL,  // r 27
  0x8e6c08bcc9ddee1bULL,  // r 28
  0x190c25b8a3087782ULL,  // r 29
  0x555d75e10ee91a7fULL,  // r 30
  0x2e55f43202f3e3b5ULL,  // r 31
  0x1431beb03c923d17ULL,  // r 32
  0x102ddb55c40b680bULL,  // r 33
  0xc98258c1b092d66aULL,  // r 34
  0x6ede00d1286c8dd4ULL,  // r 35
  0x97bbf667b2f7fcceULL,  // r 36
  0x7975b50f75b1909bULL,  // r 37
  0x9266bfcb5132bb6aULL,  // r 38
  0x9a95f65c7e76f994ULL,  // r 39
  0xbc0afd4b58719636ULL,  // r 40
  0x24972763e7770dcbULL,  // r 41
  0x367559cb695a378aULL,  // r 42
  0xd7e46dfa3671d434ULL,  // r 43
  0x78f64fd99de386beULL,  // r 44
  0xdae49e61edb523dbULL,  // r 45
  0x38c3241d223fae0aULL,  // r 46
  0x69115268d07551b4ULL,  // r 47
  0x58ab80a2ed96e3e6ULL,  // r 48
  0x91f98caf16366d4bULL,  // r 49
  0x83bb2377f635bc2aULL,  // r 50
  0x00882f1457ae3d94ULL,  // r 51
  0xe9030451cfcf2faeULL,  // r 52
  0x96367de5355323dbULL,  // r 53
  0xa87a0d2c409801aaULL,  // r 54
  0x1970d5a9b1ae5c54ULL,  // r 55
  0x95df5fd3c01a7a16ULL,  // r 56
  0x239ca052399d9c0bULL,  // r 57
  0x3796ee169abd6ecaULL,  // r 58
  0x22280e7938f8f5f4ULL,  // r 59
  0x2fe977e847623a5eULL,  // r 60
  0x969ed91989a811bbULL,  // r 61
  0x24d92fbb8a50a39aULL,  // r 62
  0x6261c75d558a846cULL,  // r 63
  0x4e449fa9925465caULL,  // r 64
};
u64 mix(u64 h, u64 x) { return (h ^ x) * kFnvP; }
u64 xorshift(u64 x) {
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return x;
}
u64 seed_c(u32 n, u32 r) { return ((static_cast<u64>(n) << 8 | r) * 0x9E3779B97F4A7C15ULL) + 0x1234567ULL; }
u64 seed_d(u32 n, u32 r) { return ((static_cast<u64>(n) << 8 | r) * 0xD1B54A32D192ED03ULL) + 0x7654321ULL; }
// Naive count table for one r: t[j] = 2^j below r, otherwise the plain sum of the r terms before it (no window, no subtraction). Shares the recurrence with the library.
void naive_table(u32 r, u64* t) {
  for (u32 j = 0; j <= 64u; ++j) {
    if (j < r) {
      t[j] = u64{1} << j;
    } else {
      u64 s = 0;
      for (u32 i = 1; i <= r; ++i) s += t[j - i];
      t[j] = s;
    }
  }
}
// Validity by shifted ANDs: y has bit i set iff bits i .. i + r - 1 of the mask are all set. Different from the library's run counter.
bool ovalid(u64 mask, u32 n, u32 r) {
  if (n < 64u && (mask >> n) != 0u) return false;
  u64 y = mask;
  for (u32 k = 1; k < r; ++k) y &= mask >> k;
  return y == 0u;
}
// The largest valid word of length n: runs of r - 1 ones separated by single zeros, from the top bit.
u64 largest(u32 n, u32 r) {
  u64 m = 0;
  u32 run = 0;
  for (u32 i = n; i > 0u; --i) {
    if (run + 1u < r) {
      m |= u64{1} << (i - 1u);
      ++run;
    } else {
      run = 0;
    }
  }
  return m;
}
u64 cnt(u32 n, u32 r) {
  u64 v = kSent;
  REQUIRE(norun_count(n, r, &v) == NrResult::Ok);
  return v;
}
bool rk_is(u64 mask, u32 n, u32 r, u64 want) {
  u64 v = kSent;
  return norun_rank(mask, n, r, &v) == NrResult::Ok && v == want;
}
bool un_is(u32 n, u32 r, u64 rank, u64 want) {
  u64 v = kSent;
  return norun_unrank(n, r, rank, &v) == NrResult::Ok && v == want;
}
bool nx_is(u64 mask, u32 n, u32 r, u64 want) {
  u64 v = kSent;
  return norun_next(mask, n, r, &v) == NrResult::Ok && v == want;
}
bool nx_none(u64 mask, u32 n, u32 r) {
  u64 v = kSent;
  return norun_next(mask, n, r, &v) == NrResult::NoNext && v == kSent;
}
bool rk_bad(u64 mask, u32 n, u32 r) {
  u64 v = kSent;
  return norun_rank(mask, n, r, &v) == NrResult::BadMask && v == kSent;
}
bool nx_bad(u64 mask, u32 n, u32 r) {
  u64 v = kSent;
  return norun_next(mask, n, r, &v) == NrResult::BadMask && v == kSent;
}
bool un_big(u32 n, u32 r, u64 rank) {
  u64 v = kSent;
  return norun_unrank(n, r, rank, &v) == NrResult::RankTooLarge && v == kSent;
}
bool count_is(u32 n, u32 r, u64 want) {
  u64 v = kSent;
  return norun_count(n, r, &v) == NrResult::Ok && v == want;
}

// Depth-first enumeration of the valid words in numeric order (no counts, no successor rule). Checks the library on every word.
struct Dfs {
  u32 n = 0, r = 0;
  u64 total = 0, idx = 0, prev = 0, bad = 0, rt = 0, digest = 0, words = 0;
  bool have = false;
  void emit(u64 w) {
    if (have && !nx_is(prev, n, r, w)) ++bad;
    if (idx % kStepB == 0u || idx + 1u == total) {
      ++rt;
      if (!rk_is(w, n, r, idx)) ++bad;
      if (!un_is(n, r, idx, w)) ++bad;
    }
    digest = mix(digest, w);
    prev = w;
    have = true;
    ++idx;
    ++words;
  }
  void go(u32 left, u32 run, u64 word) {
    if (left == 0u) {
      emit(word);
      return;
    }
    go(left - 1u, 0u, word << 1);
    if (run + 1u < r) go(left - 1u, run + 1u, (word << 1) | 1u);
  }
  void walk(u32 nn, u32 rr, u64 count) {
    n = nn;
    r = rr;
    total = count;
    idx = 0;
    have = false;
    go(n, 0u, 0u);
    if (idx != total) ++bad;
    if (!nx_none(prev, n, r)) ++bad;
  }
};

void run_walk_group(u32 gi) {
  const Walk& g = kWalk[gi];
  u64 words = 0, bad = 0, pairs = 0, runbad = 0, high = 0;
  u64 digest = kFnv0;
  if (g.nhi <= kLimU) {
    // Extent U: every mask below 2^(n + 1) against plain increment-and-test.
    for (u32 n = g.nlo; n <= g.nhi; ++n) {
      for (u32 r = g.rlo; r <= g.rhi; ++r) {
        ++pairs;
        u64 idx = 0, prev = 0;
        bool have = false;
        const u64 top = u64{2} << n;
        for (u64 mask = 0; mask < top; ++mask) {
          if (ovalid(mask, n, r)) {
            if (!rk_is(mask, n, r, idx)) ++bad;
            if (!un_is(n, r, idx, mask)) ++bad;
            if (have && !nx_is(prev, n, r, mask)) ++bad;
            digest = mix(digest, mask);
            prev = mask;
            have = true;
            ++idx;
          } else {
            if (!rk_bad(mask, n, r)) ++bad;
            if (!nx_bad(mask, n, r)) ++bad;
            if ((mask >> n) != 0u) ++high; else ++runbad;
          }
        }
        if (!nx_none(prev, n, r)) ++bad;
        if (!count_is(n, r, idx)) ++bad;
        words += idx;
      }
    }
    u64 high_want = 0;
    for (u32 n = g.nlo; n <= g.nhi; ++n) high_want += (u64{1} << n) * (g.rhi - g.rlo + 1u);
    CHECK(high == high_want);
    CHECK(runbad == g.run);
  } else {
    // Extent B: complete walks of every pair in the group with count at most kLimB.
    Dfs d;
    d.digest = kFnv0;
    u64 rt_want = 0;
    for (u32 n = g.nlo; n <= g.nhi; ++n) {
      for (u32 r = g.rlo; r <= g.rhi; ++r) {
        const u64 c = cnt(n, r);
        if (c > kLimB) continue;
        ++pairs;
        d.walk(n, r, c);
        rt_want += (c + kStepB - 1u) / kStepB + (((c - 1u) % kStepB) != 0u ? 1u : 0u);
      }
    }
    bad = d.bad;
    words = d.words;
    digest = d.digest;
    CHECK(d.rt == rt_want);
  }
  CHECK(bad == 0u);
  CHECK(words == g.words);
  CHECK(pairs == g.pairs);
  CHECK(digest == g.digest);
}

// Sampled ranks: unrank gives a valid mask, rank inverts it, next of it is unrank(rank + 1) or NoNext at the last rank.
u64 check_rank(u32 n, u32 r, u64 N, u64 rk, u64* h, u64* bad) {
  u64 m = kSent;
  if (norun_unrank(n, r, rk, &m) != NrResult::Ok) {
    ++*bad;
    return 0;
  }
  if (!ovalid(m, n, r)) ++*bad;
  if (!rk_is(m, n, r, rk)) ++*bad;
  if (rk + 1u < N) {
    u64 nx = kSent, m2 = kSent;
    if (norun_next(m, n, r, &nx) != NrResult::Ok || norun_unrank(n, r, rk + 1u, &m2) != NrResult::Ok || nx != m2) ++*bad;
  } else if (!nx_none(m, n, r)) {
    ++*bad;
  }
  *h = mix(mix(*h, rk), m);
  return m;
}

void run_c(u32 n0, u32 n1) {
  for (u32 n = n0; n <= n1; ++n) {
    u64 h = kFnv0, bad = 0, ranks = 0, rej = 0;
    u32 pairs = 0;
    for (u32 r = 1; r <= 64u; ++r) {
      const u64 N = cnt(n, r);
      if (N <= kLimB) continue;
      ++pairs;
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      std::set<u64> seen(rks.begin(), rks.end());
      u64 x = seed_c(n, r);
      while (rks.size() < kNC) {
        x = xorshift(x);
        const u64 v = x % N;
        if (!seen.insert(v).second) {
          ++rej;
          continue;
        }
        rks.push_back(v);
      }
      for (const u64 v : rks) {
        check_rank(n, r, N, v, &h, &bad);
        ++ranks;
      }
    }
    CHECK(bad == 0u);
    CHECK(pairs == kC[n].pairs);
    CHECK(ranks == kC[n].ranks);
    CHECK(rej == kC[n].rej);
    CHECK(h == kC[n].digest);
  }
}

// The carry case for (n, r, p, u): a zero at p, u ones above it, zeros above that, and below p the largest valid word of length p (so p is the lowest zero that can take a one).
void run_e(u32 r0, u32 r1) {
  for (u32 r = r0; r <= r1; ++r) {
    u64 h = kFnv0, bad = 0;
    for (u32 n = 1; n <= 64u; ++n) {
      for (u32 p = 0; p < n; ++p) {
        for (u32 u = 0; u <= r - 2u && u + p + 1u <= n; ++u) {
          u64 m = largest(p, r);
          for (u32 k = 1; k <= u; ++k) m |= u64{1} << (p + k);
          const u64 want = ((p + 1u < 64u) ? ((m >> (p + 1u)) << (p + 1u)) : u64{0}) | (u64{1} << p);
          u64 nx = kSent, r0v = kSent, r1v = kSent;
          if (norun_next(m, n, r, &nx) != NrResult::Ok || nx != want) ++bad;
          if (!ovalid(m, n, r) || !ovalid(want, n, r) || want <= m) ++bad;
          if (norun_rank(m, n, r, &r0v) != NrResult::Ok || norun_rank(want, n, r, &r1v) != NrResult::Ok || r1v != r0v + 1u) ++bad;
          h = mix(mix(h, m), nx);
        }
      }
    }
    CHECK(bad == 0u);
    CHECK(h == kE[r]);
  }
}
}  // namespace

TEST_CASE("count: every pair against the naive table and the reference digest", "[norun][A]") {
  u64 h = kFnv0, bad = 0, small = 0, big = 0, maxv = 0, minv = kMax64;
  std::vector<u64> vals;
  for (u32 r = 1; r <= 64u; ++r) {
    u64 t[65];
    naive_table(r, t);
    for (u32 n = 0; n <= 64u; ++n) {
      if (!count_is(n, r, t[n])) ++bad;
      if (n < r) {
        ++small;
        if (t[n] != (u64{1} << n)) ++bad;
      } else if (n < 64u && t[n] >= (u64{1} << n)) {
        ++bad;
      }
      if (t[n] > maxv) maxv = t[n];
      if (t[n] < minv) minv = t[n];
      if (t[n] == kMax64) ++big;
    }
  }
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 r = 1; r <= 64u; ++r) {
      const u64 c = cnt(n, r);
      h = mix(h, c);
      vals.push_back(c);
    }
  }
  std::sort(vals.begin(), vals.end());
  const std::size_t distinct = static_cast<std::size_t>(std::unique(vals.begin(), vals.end()) - vals.begin());
  CHECK(bad == 0u);
  CHECK(h == kCountDigest);
  CHECK(distinct == kDistinctCounts);
  CHECK(small == 2080u);
  CHECK(vals.size() == 4160u);
  CHECK(maxv == kMax64);
  CHECK(big == 1u);
  CHECK(minv == 1u);
}

TEST_CASE("count: the window never wraps (pre-subtraction bound) and the largest counts are exact", "[norun][A]") {
  // For every r and every j above r the window before the subtraction is N(j) + N(j - 1 - r); it must be at most 2^64 - 1 (checked here without wrapping, as N(j - 1 - r) <= max - N(j)).
  u64 bad = 0, maxpre = 0;
  for (u32 r = 1; r <= 64u; ++r) {
    u64 t[65];
    naive_table(r, t);
    for (u32 j = r + 1u; j <= 64u; ++j) {
      if (t[j - 1u - r] > kMax64 - t[j]) ++bad;
      else if (t[j] + t[j - 1u - r] > maxpre) maxpre = t[j] + t[j - 1u - r];
    }
    for (u32 j = 0; j < r && j <= 64u; ++j) {
      if (t[j] != (u64{1} << j)) ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(maxpre == kMaxPreSub);
  CHECK(maxpre < kMax64);
  CHECK(count_is(64, 64, kMax64));
  CHECK(count_is(64, 63, 18446744073709551613ULL));
  CHECK(count_is(64, 62, 18446744073709551608ULL));
  CHECK(count_is(64, 61, 18446744073709551596ULL));
  CHECK(count_is(63, 63, 9223372036854775807ULL));
  CHECK(count_is(63, 64, u64{1} << 63));
  CHECK(count_is(0, 64, 1u));
  CHECK(count_is(64, 1, 1u));
  CHECK(count_is(64, 2, 27777890035288ULL));
}

TEST_CASE("count: the header examples", "[norun][A]") {
  const u64 fib[12] = {1, 2, 3, 5, 8, 13, 21, 34, 55, 89, 144, 233};
  const u64 trib[12] = {1, 2, 4, 7, 13, 24, 44, 81, 149, 274, 504, 927};
  u64 bad = 0;
  for (u32 n = 0; n < 12u; ++n) {
    if (!count_is(n, 2, fib[n])) ++bad;
    if (!count_is(n, 3, trib[n])) ++bad;
  }
  for (u32 r = 1; r <= 64u; ++r) {
    if (!count_is(0, r, 1u)) ++bad;
  }
  CHECK(bad == 0u);
  CHECK(count_is(5, 1, 1u));
  CHECK(count_is(3, 2, 5u));
  CHECK(count_is(4, 2, 8u));
  CHECK(count_is(5, 3, 24u));
  CHECK(count_is(8, 3, 149u));
  CHECK(count_is(10, 4, 773u));
  CHECK(count_is(12, 5, 3525u));
  CHECK(count_is(16, 3, 19513u));
  CHECK(count_is(20, 4, 547337u));
  CHECK(count_is(32, 2, 5702887u));
  CHECK(count_is(32, 5, 2621810068ULL));
  CHECK(count_is(40, 3, 43844049029ULL));
  CHECK(count_is(63, 2, 17167680177565ULL));
  CHECK(count_is(63, 63, 9223372036854775807ULL));
  CHECK(count_is(64, 1, 1u));
  CHECK(count_is(64, 2, 27777890035288ULL));
  CHECK(count_is(64, 3, 98513851446415969ULL));
  CHECK(count_is(64, 10, 17946873250902489088ULL));
  CHECK(count_is(64, 32, 18446744000695107584ULL));
  CHECK(count_is(64, 63, 18446744073709551613ULL));
  CHECK(count_is(64, 64, kMax64));
}

TEST_CASE("rank, unrank and next: the header examples", "[norun][A]") {
  CHECK(rk_is(0x5, 4, 2, 4));
  CHECK(rk_is(0xA, 4, 2, 7));
  CHECK(rk_is(0x0, 4, 2, 0));
  CHECK(rk_is(0x1B, 5, 3, 23));
  CHECK(rk_is(0x6, 3, 3, 6));
  CHECK(rk_is(0xAAAAAAAAAAAAAAAAULL, 64, 2, 27777890035287ULL));
  CHECK(rk_is(0x0, 64, 64, 0));
  CHECK(rk_is(0x7FFFFFFFFFFFFFFFULL, 64, 64, 9223372036854775807ULL));
  CHECK(rk_is(0xFFFFFFFFFFFFFFFEULL, 64, 64, 18446744073709551614ULL));
  CHECK(rk_is(0x0, 0, 1, 0));
  CHECK(rk_is(0x0, 5, 1, 0));
  CHECK(rk_bad(0x7, 3, 3));
  CHECK(rk_bad(0x3, 2, 2));
  CHECK(rk_bad(0xB, 4, 2));
  CHECK(rk_bad(0x8, 3, 2));
  CHECK(rk_bad(0x1, 0, 1));
  CHECK(rk_bad(0x1, 1, 1));
  CHECK(rk_bad(0xFFFFFFFFFFFFFFFFULL, 64, 64));
  CHECK(rk_bad(0xFFFFFFFFFFFFFFFEULL, 64, 63));
  CHECK(un_is(4, 2, 4, 0x5));
  CHECK(un_is(4, 2, 7, 0xA));
  CHECK(un_is(3, 3, 6, 0x6));
  CHECK(un_is(5, 3, 23, 0x1B));
  CHECK(un_is(10, 4, 100, 0x70));
  CHECK(un_is(16, 3, 10000, 0x6918));
  CHECK(un_is(20, 4, 300000, 0x85D24));
  CHECK(un_is(32, 5, 10000000, 0xD3C0EC));
  CHECK(un_is(40, 3, 1000000, 0x510DAA));
  CHECK(un_is(64, 3, 1000000000ULL, 0x319A2C305ULL));
  CHECK(un_is(64, 10, 1000000000000000ULL, 0x39FA04AEA47B7ULL));
  CHECK(un_is(64, 64, 0, 0));
  CHECK(un_is(64, 64, 1, 1));
  CHECK(un_is(64, 64, 2, 2));
  CHECK(un_is(64, 64, 18446744073709551614ULL, 0xFFFFFFFFFFFFFFFEULL));
  CHECK(un_is(64, 2, 27777890035287ULL, 0xAAAAAAAAAAAAAAAAULL));
  CHECK(un_is(64, 1, 0, 0));
  CHECK(un_is(0, 1, 0, 0));
  CHECK(un_big(4, 2, 8));
  CHECK(un_big(64, 64, kMax64));
  CHECK(un_big(0, 5, 1));
  CHECK(un_big(64, 1, 1));
  CHECK(nx_is(0x5, 4, 2, 0x8));
  CHECK(nx_is(0x0, 4, 2, 0x1));
  CHECK(nx_none(0xA, 4, 2));
  CHECK(nx_is(0xFFFFFFFFFFFFFFFDULL, 64, 64, 0xFFFFFFFFFFFFFFFEULL));
  CHECK(nx_none(0xFFFFFFFFFFFFFFFEULL, 64, 64));
  CHECK(nx_is(0x7FFFFFFFFFFFFFFEULL, 64, 64, 0x7FFFFFFFFFFFFFFFULL));
  CHECK(nx_none(0x6, 3, 3));
  CHECK(nx_is(0x3, 3, 3, 0x4));
  CHECK(nx_none(0, 0, 1));
  CHECK(nx_none(0, 5, 1));
  CHECK(nx_none(0xAAAAAAAAAAAAAAAAULL, 64, 2));
}

TEST_CASE("errors: check order, null output, bad arguments, bad masks, nothing written on failure", "[norun][F]") {
  const u32 vals[7] = {0u, 1u, 2u, 63u, 64u, 65u, 4294967295u};
  u64 bad = 0;
  for (const u32 n : vals) {
    for (const u32 r : vals) {
      const bool argbad = n > 64u || r == 0u || r > 64u;
      u64 v = kSent;
      if (norun_count(n, r, nullptr) != NrResult::NullArgument) ++bad;
      if (norun_rank(0, n, r, nullptr) != NrResult::NullArgument) ++bad;
      if (norun_unrank(n, r, 0, nullptr) != NrResult::NullArgument) ++bad;
      if (norun_next(0, n, r, nullptr) != NrResult::NullArgument) ++bad;
      const NrResult c = norun_count(n, r, &v);
      if (argbad ? (c != NrResult::BadArgument || v != kSent) : (c != NrResult::Ok)) ++bad;
      v = kSent;
      const NrResult a = norun_rank(kMax64, n, r, &v);  // a bad mask with bad arguments: BadArgument first
      if (argbad ? (a != NrResult::BadArgument || v != kSent) : (a != NrResult::BadMask || v != kSent)) ++bad;
      v = kSent;
      const NrResult b = norun_unrank(n, r, kMax64, &v);
      if (argbad ? (b != NrResult::BadArgument || v != kSent) : (b != NrResult::RankTooLarge || v != kSent)) ++bad;
      v = kSent;
      const NrResult d = norun_next(kMax64, n, r, &v);
      if (argbad ? (d != NrResult::BadArgument || v != kSent) : (d != NrResult::BadMask || v != kSent)) ++bad;
    }
  }
  CHECK(bad == 0u);
  // A bad mask beats NoNext and RankTooLarge never applies to rank or next; a rank past the end is checked after the arguments.
  CHECK(nx_bad(0x7, 3, 3));
  CHECK(nx_bad(1, 0, 5));
  CHECK(nx_bad(0x1, 1, 1));
  CHECK(un_big(5, 3, 24));
  CHECK(un_is(5, 3, 23, 0x1B));
  CHECK(un_big(5, 3, 25));
  CHECK(un_big(63, 63, 9223372036854775807ULL));
  CHECK(un_is(63, 63, 9223372036854775806ULL, 0x7FFFFFFFFFFFFFFEULL));
}

TEST_CASE("boundaries: n = 0, r = 1, n below r, n equal to r, n and r at 64, bit n and bit 63", "[norun][F]") {
  u64 bad = 0;
  for (u32 r = 1; r <= 64u; ++r) {  // n = 0
    if (!count_is(0, r, 1u) || !rk_is(0, 0, r, 0) || !un_is(0, r, 0, 0) || !un_big(0, r, 1) || !nx_none(0, 0, r)) ++bad;
    if (!rk_bad(1, 0, r) || !nx_bad(1, 0, r) || !rk_bad(kMax64, 0, r)) ++bad;
  }
  for (u32 n = 0; n <= 64u; ++n) {  // r = 1: only the mask 0
    if (!count_is(n, 1, 1u) || !rk_is(0, n, 1, 0) || !un_is(n, 1, 0, 0) || !un_big(n, 1, 1) || !nx_none(0, n, 1)) ++bad;
    if (n > 0u && n < 64u && (!rk_bad(1, n, 1) || !rk_bad((u64{1} << n) - 1u, n, 1) || !nx_bad(1, n, 1))) ++bad;
    if (n > 0u && (!rk_bad(u64{1} << (n - 1u), n, 1))) ++bad;
  }
  for (u32 n = 1; n <= 64u; ++n) {  // n = r: count 2^r - 1, the all-ones mask is invalid, the last word is 2^r - 2
    const u64 all = (n < 64u) ? ((u64{1} << n) - 1u) : kMax64;
    const u64 c = (n < 64u) ? ((u64{1} << n) - 1u) : kMax64;
    if (!count_is(n, n, c) || !rk_bad(all, n, n) || !nx_bad(all, n, n)) ++bad;
    if (!rk_is(all - 1u, n, n, c - 1u) || !un_is(n, n, c - 1u, all - 1u) || !nx_none(all - 1u, n, n)) ++bad;
    if (n >= 2u && !nx_is(all - 2u, n, n, all - 1u)) ++bad;
  }
  for (u32 n = 0; n < 64u; ++n) {  // n below r: every mask below 2^n is valid, rank is the identity
    for (u32 r = n + 1u; r <= 64u; r += (r < 8u ? 1u : 9u)) {
      const u64 c = u64{1} << n;
      if (!count_is(n, r, c)) ++bad;
      const u64 probes[4] = {0u, 1u, c / 2u, c - 1u};
      for (const u64 m : probes) {
        if (m >= c) continue;
        if (!rk_is(m, n, r, m) || !un_is(n, r, m, m)) ++bad;
        if (m + 1u < c ? !nx_is(m, n, r, m + 1u) : !nx_none(m, n, r)) ++bad;
      }
      if (!un_big(n, r, c) || !rk_bad(c, n, r)) ++bad;
    }
  }
  CHECK(bad == 0u);
  // Bit n of the mask for n below 64 is invalid for every r; for n = 64 the same bit pattern (bit 63) is the top symbol and is valid for r of at least 2.
  u64 bad2 = 0;
  for (u32 n = 0; n < 64u; ++n) {
    for (u32 r = 1; r <= 64u; ++r) {
      if (!rk_bad(u64{1} << n, n, r) || !nx_bad(u64{1} << n, n, r) || !rk_bad(kMax64, n, r)) ++bad2;
    }
  }
  CHECK(bad2 == 0u);
  // Bits above position n (with bit n clear) are invalid too, alone or combined with a valid word: for every n below 63 and every r.
  u64 bad3 = 0;
  for (u32 n = 0; n < 63u; ++n) {
    for (u32 r = 1; r <= 64u; ++r) {
      const u64 hi[4] = {u64{1} << (n + 1u), u64{1} << 63, kMax64 << (n + 1u), largest(n, r) | (u64{1} << (n + 2u > 63u ? 63u : n + 2u))};
      for (const u64 m : hi) {
        if (!rk_bad(m, n, r) || !nx_bad(m, n, r)) ++bad3;
      }
    }
  }
  CHECK(bad3 == 0u);
  CHECK(rk_bad(u64{1} << 63, 64, 1));
  CHECK(rk_is(u64{1} << 63, 64, 2, 17167680177565ULL));
  CHECK(rk_is(u64{1} << 63, 64, 63, 9223372036854775807ULL));
  CHECK(rk_is(u64{1} << 63, 64, 64, u64{1} << 63));
  CHECK(un_is(64, 64, u64{1} << 63, u64{1} << 63));
  CHECK(un_is(64, 63, 9223372036854775807ULL, u64{1} << 63));
  CHECK(nx_is(0x7FFFFFFFFFFFFFFEULL, 64, 64, 0x7FFFFFFFFFFFFFFFULL));
  CHECK(nx_is(0x7FFFFFFFFFFFFFFFULL, 64, 64, u64{1} << 63));
  CHECK(nx_is(u64{1} << 63, 64, 64, (u64{1} << 63) | 1u));
  CHECK(nx_is(0xFFFFFFFFFFFFFFFCULL, 64, 64, 0xFFFFFFFFFFFFFFFDULL));
  CHECK(nx_bad(0x7FFFFFFFFFFFFFFFULL, 64, 63));
}

TEST_CASE("first, last and one before last of every pair; RankTooLarge where the rank is representable", "[norun][F]") {
  u64 bad = 0, pairs = 0, prevs = 0, beyond = 0;
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 r = 1; r <= 64u; ++r) {
      ++pairs;
      const u64 N = cnt(n, r);
      const u64 last = largest(n, r);
      if (!ovalid(last, n, r)) ++bad;
      if (!un_is(n, r, 0, 0) || !rk_is(0, n, r, 0)) ++bad;
      if (!un_is(n, r, N - 1u, last) || !rk_is(last, n, r, N - 1u) || !nx_none(last, n, r)) ++bad;
      if (N >= 2u) {
        ++prevs;
        u64 pm = kSent;
        if (norun_unrank(n, r, N - 2u, &pm) != NrResult::Ok || !ovalid(pm, n, r) || !rk_is(pm, n, r, N - 2u) || !nx_is(pm, n, r, last)) ++bad;
        u64 one = kSent;
        if (norun_unrank(n, r, 1, &one) != NrResult::Ok || !nx_is(0, n, r, one)) ++bad;
      } else if (!nx_none(0, n, r)) {
        ++bad;
      }
      if (!un_big(n, r, N) || !un_big(n, r, kMax64)) ++bad;
      if (N < kMax64) {
        ++beyond;
        if (!un_big(n, r, N + 1u)) ++bad;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(pairs == 4160u);
  CHECK(beyond == 4159u);
  CHECK(prevs == 4032u);  // 4160 pairs minus the 128 pairs with count 1 (n = 0 or r = 1)
}

TEST_CASE("extent U: every mask below 2^(n + 1), n 0 to 13, every r", "[norun][U]") { run_walk_group(0); }
TEST_CASE("extent U: n 14", "[norun][U]") { run_walk_group(1); }
TEST_CASE("extent U: n 15", "[norun][U]") { run_walk_group(2); }
TEST_CASE("extent U: n 16", "[norun][U]") { run_walk_group(3); }
TEST_CASE("extent U: n 17, r 1 to 32", "[norun][U]") { run_walk_group(4); }
TEST_CASE("extent U: n 17, r 33 to 64", "[norun][U]") { run_walk_group(5); }
TEST_CASE("extent B: walks n 18, r 1 to 15", "[norun][B]") { run_walk_group(6); }
TEST_CASE("extent B: walks n 18, r 16 to 26", "[norun][B]") { run_walk_group(7); }
TEST_CASE("extent B: walks n 18, r 27 to 37", "[norun][B]") { run_walk_group(8); }
TEST_CASE("extent B: walks n 18, r 38 to 48", "[norun][B]") { run_walk_group(9); }
TEST_CASE("extent B: walks n 18, r 49 to 59", "[norun][B]") { run_walk_group(10); }
TEST_CASE("extent B: walks n 18, r 60 to 64", "[norun][B]") { run_walk_group(11); }
TEST_CASE("extent B: walks n 19 to 20", "[norun][B]") { run_walk_group(12); }
TEST_CASE("extent B: walks n 21 to 25", "[norun][B]") { run_walk_group(13); }
TEST_CASE("extent B: walks n 26 to 64", "[norun][B]") { run_walk_group(14); }

TEST_CASE("extent B and U: bookkeeping of the walk groups and the round trip count", "[norun][B]") {
  u64 words = 0, pairs = 0, urun = 0, uwords = 0, rt = 0;
  for (u32 g = 0; g < 15u; ++g) {
    if (kWalk[g].nhi <= kLimU) {
      uwords += kWalk[g].words;
    } else {
      words += kWalk[g].words;
      pairs += kWalk[g].pairs;
    }
    urun += kWalk[g].run;
  }
  for (u32 n = kLimU + 1u; n <= 64u; ++n) {
    for (u32 r = 1; r <= 64u; ++r) {
      const u64 c = cnt(n, r);
      if (c <= kLimB) rt += (c + kStepB - 1u) / kStepB + (((c - 1u) % kStepB) != 0u ? 1u : 0u);
    }
  }
  CHECK(words == 16962593u);
  CHECK(pairs == 120u);
  CHECK(rt == kBRoundTrips);
  CHECK(urun == 896393u);
  CHECK(uwords == 15880759u);
}

TEST_CASE("extent C: 16 ranks for each pair with n above 17 and count above 300000, n 18 to 20", "[norun][C]") { run_c(18, 20); }
TEST_CASE("extent C: n 21 to 30", "[norun][C]") { run_c(21, 30); }
TEST_CASE("extent C: n 31 to 45", "[norun][C]") { run_c(31, 45); }
TEST_CASE("extent C: n 46 to 64", "[norun][C]") { run_c(46, 64); }

TEST_CASE("extent D: 20000 ranks for each of 12 large-count pairs", "[norun][D]") {
  for (u32 k = 0; k < 12u; ++k) {
    const u32 n = kDPairs[k][0], r = kDPairs[k][1];
    const u64 N = cnt(n, r);
    CHECK(N > 1000000000000000ULL);
    std::set<u64> seen;
    {  // the ranks extent C took for this pair
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      seen.insert(rks.begin(), rks.end());
      u64 x = seed_c(n, r);
      while (seen.size() < kNC) {
        x = xorshift(x);
        seen.insert(x % N);
      }
    }
    u64 x = seed_d(n, r), h = kFnv0, bad = 0, rej = 0, got = 0;
    while (got < kND) {
      x = xorshift(x);
      const u64 v = x % N;
      if (!seen.insert(v).second) {
        ++rej;
        continue;
      }
      check_rank(n, r, N, v, &h, &bad);
      ++got;
    }
    CHECK(bad == 0u);
    CHECK(got == kD[k].ranks);
    CHECK(rej == kD[k].rej);
    CHECK(h == kD[k].digest);
  }
}

TEST_CASE("extent E: every carry case, r 2 to 6", "[norun][E]") { run_e(2, 6); }
TEST_CASE("extent E: r 7 to 14", "[norun][E]") { run_e(7, 14); }
TEST_CASE("extent E: r 15 to 30", "[norun][E]") { run_e(15, 30); }
TEST_CASE("extent E: r 31 to 64", "[norun][E]") { run_e(31, 64); }

TEST_CASE("extent E: case tallies, infeasible subcases named", "[norun][E]") {
  u64 cases = 0, below = 0, top = 0, topu = 0, r1 = 0, rbad = 0;
  for (u32 r = 2; r <= 64u; ++r) {
    u64 below_r = 0;
    for (u32 n = 1; n <= 64u; ++n) {
      for (u32 p = 0; p < n; ++p) {
        for (u32 u = 0; u <= r - 2u && u + p + 1u <= n; ++u) {
          ++cases;
          if (p >= r) {
            ++below;
            ++below_r;
          }
          if (p + 1u == n) {
            ++top;
            if (u > 0u) ++topu;
          }
        }
      }
    }
    // A lower zero rejected while a higher zero is accepted needs p of at least r (the lower word then holds a full run of r - 1 ones above a zero): possible for r up to 63, impossible for r = 64.
    if ((r < 64u) != (below_r > 0u)) ++rbad;
  }
  // r = 1 has no raisable zero at all: every nonzero mask is invalid and the only word, 0, has no next.
  for (u32 n = 0; n <= 64u; ++n) {
    if (nx_none(0, n, 1)) ++r1;
  }
  CHECK(cases == kECases);
  CHECK(below == kEBelow);
  CHECK(top == kETop);
  CHECK(topu == 0u);  // a one above the top position does not exist
  CHECK(r1 == 65u);
  CHECK(rbad == 0u);
}
