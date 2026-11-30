// Tests for core/hdyck (height-bounded Dyck word ranking). Evidence label: unit tests only (local sanitizer runs are reported separately from CI; see docs/hdyck.md).
// Oracles in this file do not use the library: a plain prefix-height scan for validity, a depth-first enumeration with height and length pruning (extent B), an increment-and-test over all masks
// (extent U), a carry description for the successor (extent E) and a forward path-count table for the counts. The goldens (FNV-style digests over whole 64-bit values, tallies) come from
// tools/hdyck_ref.py, which counts with the reflection principle and ranks first character first. The in-test forward table and the library share the idea of counting bounded paths; the independent
// count evidence is the reference digest.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>
#include "hdyck.h"
using namespace lumora::hdyck;
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kFnv0 = 0xcbf29ce484222325ULL;
constexpr u64 kFnvP = 0x100000001b3ULL;
constexpr u64 kSent = 0xA5A5A5A55A5A5A5AULL;
constexpr u64 kMax64 = 0xFFFFFFFFFFFFFFFFULL;
constexpr u64 kC6432 = 1832624140942590534ULL;     // C(64, 32): bound of every table entry
constexpr u64 kCat32 = 55534064877048198ULL;       // C_32, the largest count
constexpr u64 kMaxEntry = 272133314509883568ULL;   // the largest w[l][y] for l up to 64 and h = 32 (reference)
constexpr u32 kLimU = 9u;        // extent U: n up to this, h 0..32, every mask below 2^(2n + 1)
constexpr u64 kLimB = 300000u;   // extent B: n above kLimU and 1 <= count <= kLimB
constexpr u64 kStepB = 64u;      // B round trips at index 0, count - 1 and every 64th index
constexpr u32 kNC = 16u;         // extent C: ranks per pair (4 anchors + 12 draws)
constexpr u32 kND = 20000u;      // extent D: ranks per pair
struct Walk { u32 nlo, nhi, hlo, hhi; u64 digest, words; u32 pairs; u64 high, neg, fin, above; };
struct CGold { u64 digest; u32 pairs, ranks, rej; };
struct EGold { u32 hlo, hhi; u64 digest; u32 cases, honly, lonly, both; };
constexpr u64 kCountDigest = 0x5a82649f063659acULL;
constexpr u32 kDistinctCounts = 498;
constexpr u32 kPositive = 1057, kZero = 32, kOnes = 96;
constexpr u64 kBRoundTrips = 141720;
constexpr u64 kECases = 246016, kECells = 128216, kEDup = 10416;
const Walk kWalk[6] = {
  {0, 6, 0, 32, 0x6479d53038312d30ULL, 5918, 225, 180213, 138138, 35574, 583},
  {7, 8, 0, 32, 0xf165c1b3b0a9c466ULL, 54431, 64, 2703360, 2165394, 476619, 6916},
  {9, 9, 0, 32, 0xc8e26b6a15ea1893ULL, 140608, 32, 8650752, 7046292, 1444014, 19838},
  {10, 11, 0, 32, 0x660da7354c1dae17ULL, 2149604, 64, 0, 0, 0, 0},
  {12, 12, 0, 32, 0xb0793b7b1a791d3bULL, 5851524, 32, 0, 0, 0, 0},
  {13, 32, 0, 32, 0x25895ace94635819ULL, 1057376, 30, 0, 0, 0, 0},
};
const CGold kC[33] = {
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
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 10
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 11
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 12
  {0x954b7f8b4d67de29ULL, 28, 448, 0},  // n 13
  {0x1808c6859c81f3a3ULL, 29, 464, 0},  // n 14
  {0xca3ff5aa952ba985ULL, 30, 480, 0},  // n 15
  {0x8e54272f6a68c037ULL, 30, 480, 0},  // n 16
  {0x5fbb83a408aac1c0ULL, 30, 480, 0},  // n 17
  {0x4de1a56afaebabebULL, 30, 480, 0},  // n 18
  {0x80f690a3364dc692ULL, 30, 480, 0},  // n 19
  {0xef4aef56776c9bdeULL, 31, 496, 0},  // n 20
  {0xe9d35dfc3016bb0eULL, 31, 496, 0},  // n 21
  {0x3a61999c3e49a3f7ULL, 31, 496, 0},  // n 22
  {0x6f2cc5ee05d7cb99ULL, 31, 496, 0},  // n 23
  {0xe5359819e910919eULL, 31, 496, 0},  // n 24
  {0xffa2134471fd2a07ULL, 31, 496, 0},  // n 25
  {0xdbb30a3215637309ULL, 31, 496, 0},  // n 26
  {0xf075f71ab7d5063dULL, 31, 496, 0},  // n 27
  {0x10bc56deda490f0cULL, 31, 496, 0},  // n 28
  {0x464628959737c0b2ULL, 31, 496, 0},  // n 29
  {0x616b7d90a5f42000ULL, 31, 496, 0},  // n 30
  {0xb6e8eeaa3e0f6d43ULL, 31, 496, 0},  // n 31
  {0xab9e3e419cefbaeaULL, 31, 496, 0},  // n 32
};
const u32 kDP[12][2] = {{32, 32}, {32, 31}, {32, 24}, {32, 20}, {32, 16}, {32, 14}, {32, 12}, {32, 10}, {31, 31}, {31, 16}, {30, 15}, {29, 15}};
const CGold kD[12] = {
  {0x41b76f40d6a91e25ULL, 1, 20000, 0},  // (32, 32) count 55534064877048198
  {0xba85bfd280b71310ULL, 1, 20000, 0},  // (32, 31) count 55534064877048197
  {0xf834e2d9d7d4ec9cULL, 1, 20000, 0},  // (32, 24) count 55534064398156230
  {0x1a8a7cd0e1b41210ULL, 1, 20000, 0},  // (32, 20) count 55533596687111494
  {0x0a3eb0f288a36080ULL, 1, 20000, 0},  // (32, 16) count 55457120418290886
  {0x49dae4ebdfc7e6daULL, 1, 20000, 0},  // (32, 14) count 54972229576061056
  {0x114e274f62dfd8c9ULL, 1, 20000, 0},  // (32, 12) count 52638194151782694
  {0xc13dafc4932d4cc5ULL, 1, 20000, 0},  // (32, 10) count 44945622129322070
  {0x72b4729d11f0a048ULL, 1, 20000, 0},  // (31, 31) count 14544636039226909
  {0xa4163afedf59a867ULL, 1, 20000, 0},  // (31, 16) count 14530013464239493
  {0x6d4f176f999ac17dULL, 1, 20000, 0},  // (30, 15) count 3806574971452729
  {0x224e75ca6dd34a4eULL, 1, 20000, 0},  // (29, 15) count 1000642532381128
};
const EGold kE[5] = {
  {1, 13, 0x693c963175596105ULL, 58942, 37284, 58942, 40742},
  {14, 19, 0x02d9fdc545df180fULL, 54032, 19317, 54032, 22072},
  {20, 24, 0x3426cdb6209f3f6dULL, 50050, 8535, 50050, 10510},
  {25, 29, 0xfcaeb0a97eea9707ULL, 51750, 2260, 51750, 3410},
  {30, 32, 0x7f5f16ca1ed26a2fULL, 31242, 29, 31242, 146},
};
u64 mix(u64 h, u64 x) { return (h ^ x) * kFnvP; }
u64 xorshift(u64 x) {
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return x;
}
u64 pair_seed(u32 n, u32 h) { return (static_cast<u64>(n) << 8) | h; }
u64 seed_c(u32 n, u32 h) { return pair_seed(n, h) * 0x9E3779B97F4A7C15ULL + 0x1234567ULL; }
u64 seed_d(u32 n, u32 h) { return pair_seed(n, h) * 0xD1B54A32D192ED03ULL + 0x7654321ULL; }

// Forward path-count table (counts from the start, a different direction from the library's table): f[i][y] = the number of prefixes of i characters ending at height y inside [0, h].
struct Fwd {
  u64 f[65][34];
  explicit Fwd(u32 h) {
    for (u32 i = 0; i <= 64u; ++i) {
      for (u32 y = 0; y <= 33u; ++y) f[i][y] = 0;
    }
    f[0][0] = 1;
    for (u32 i = 1; i <= 64u; ++i) {
      for (u32 y = 0; y <= h; ++y) {
        u64 v = 0;
        if (y >= 1u) v += f[i - 1u][y - 1u];
        if (y + 1u <= h) v += f[i - 1u][y + 1u];
        f[i][y] = v;
      }
    }
  }
};
const Fwd& fwd(u32 h) {
  static const std::vector<Fwd> t = [] {
    std::vector<Fwd> v;
    for (u32 q = 0; q <= 32u; ++q) v.emplace_back(q);
    return v;
  }();
  return t[h];
}
u64 ocount(u32 n, u32 h) { return fwd(h).f[2u * n][0]; }
// Catalan numbers by the recurrence C(i + 1) = C(i) * 2 (2i + 1) / (i + 2) (exact in u64 up to C_32).
u64 catalan(u32 n) {
  u64 c = 1;
  for (u32 i = 0; i < n; ++i) c = c * 2u * (2u * i + 1u) / (i + 2u);
  return c;
}
// Validity by a plain prefix-height scan over the 2n characters, no library.
bool ovalid(u64 mask, u32 n, u32 h) {
  if (n < 32u && (mask >> (2u * n)) != 0u) return false;
  int y = 0;
  for (int i = static_cast<int>(2u * n) - 1; i >= 0; --i) {
    y += ((mask >> i) & 1u) != 0u ? -1 : 1;
    if (y < 0 || y > static_cast<int>(h)) return false;
  }
  return y == 0;
}
// The smallest valid completion from height y with r characters left, as characters ('(' = 0 bit, ')' = 1 bit), written from the first to the last.
std::string smallest_tail(u32 y, u32 r, u32 h) {
  std::string s;
  for (u32 i = r; i > 0u; --i) {
    if (y + 1u <= h && y + 1u <= i - 1u) {
      s += '(';
      ++y;
    } else {
      s += ')';
      --y;
    }
  }
  return s;
}
u64 tomask(const std::string& s) {
  u64 m = 0;
  for (const char c : s) m = (m << 1) | (c == ')' ? u64{1} : u64{0});
  return m;
}
u64 first_mask(u32 n, u32 h) { return tomask(smallest_tail(0, 2u * n, h)); }
u64 last_mask(u32 n) {  // ()()...()
  u64 m = 0;
  for (u32 j = 0; j < n; ++j) m |= u64{1} << (2u * j);
  return m;
}
u64 cnt(u32 n, u32 h) {
  u64 v = kSent;
  REQUIRE(hdyck_count(n, h, &v) == HdResult::Ok);
  return v;
}
bool count_is(u32 n, u32 h, u64 want) {
  u64 v = kSent;
  return hdyck_count(n, h, &v) == HdResult::Ok && v == want;
}
bool rk_is(u64 mask, u32 n, u32 h, u64 want) {
  u64 v = kSent;
  return hdyck_rank(mask, n, h, &v) == HdResult::Ok && v == want;
}
bool un_is(u32 n, u32 h, u64 rank, u64 want) {
  u64 v = kSent;
  return hdyck_unrank(n, h, rank, &v) == HdResult::Ok && v == want;
}
bool nx_is(u64 mask, u32 n, u32 h, u64 want) {
  u64 v = kSent;
  return hdyck_next(mask, n, h, &v) == HdResult::Ok && v == want;
}
bool nx_none(u64 mask, u32 n, u32 h) {
  u64 v = kSent;
  return hdyck_next(mask, n, h, &v) == HdResult::NoNext && v == kSent;
}
bool rk_bad(u64 mask, u32 n, u32 h) {
  u64 v = kSent;
  return hdyck_rank(mask, n, h, &v) == HdResult::BadMask && v == kSent;
}
bool nx_bad(u64 mask, u32 n, u32 h) {
  u64 v = kSent;
  return hdyck_next(mask, n, h, &v) == HdResult::BadMask && v == kSent;
}
bool un_big(u32 n, u32 h, u64 rank) {
  u64 v = kSent;
  return hdyck_unrank(n, h, rank, &v) == HdResult::RankTooLarge && v == kSent;
}

// Extent B oracle: depth-first enumeration of the valid words in numeric order, from the first character. No counts, no rank or unrank, no successor rule: '(' (the 0 bit, tried first) only while the
// height can rise within h and the rest can still return to 0; ')' only above height 0. Every emitted word is re-tested with the plain prefix-height scan, must exceed the previous word, and the
// final word must be ()()...(). The library next is checked against the oracle on every step.
struct Dfs {
  u32 n = 0, h = 0;
  u64 total = 0, idx = 0, prev = 0, bad = 0, rt = 0, digest = 0, words = 0;
  bool have = false;
  void emit(u64 w) {
    if (!ovalid(w, n, h)) ++bad;
    if (have && w <= prev) ++bad;
    if (have && !nx_is(prev, n, h, w)) ++bad;
    if (idx % kStepB == 0u || idx + 1u == total) {
      ++rt;
      if (!rk_is(w, n, h, idx)) ++bad;
      if (!un_is(n, h, idx, w)) ++bad;
    }
    digest = mix(digest, w);
    prev = w;
    have = true;
    ++idx;
    ++words;
  }
  void go(u32 left, u32 y, u64 word) {
    if (left == 0u) {
      if (y == 0u) emit(word);
      return;
    }
    if (y + 1u <= h && y + 1u <= left - 1u) go(left - 1u, y + 1u, word << 1);
    if (y >= 1u) go(left - 1u, y - 1u, (word << 1) | 1u);
  }
  void walk(u32 nn, u32 hh, u64 count) {
    n = nn;
    h = hh;
    total = count;
    idx = 0;
    have = false;
    go(2u * n, 0u, 0u);
    if (idx != total) ++bad;
    if (have && prev != last_mask(n)) ++bad;
    if (have && !nx_none(prev, n, h)) ++bad;
  }
};

void run_walk_group(u32 gi) {
  const Walk& w = kWalk[gi];
  u64 words = 0, bad = 0, pairs = 0, high = 0, neg = 0, fin = 0, above = 0;
  u64 digest = kFnv0;
  if (w.nhi <= kLimU) {
    // Extent U: every mask below 2^(2n + 1) for every h, against increment-and-test, classes exclusive in the order bit at 2n or above, prefix below 0, final height not 0, height above h.
    for (u32 n = w.nlo; n <= w.nhi; ++n) {
      std::vector<u64> idx(33, 0), prev(33, 0);
      std::vector<bool> have(33, false);
      std::vector<std::vector<u64>> seq(33);
      for (u64 mask = 0; mask < (u64{2} << (2u * n)); ++mask) {
        const bool hi = (mask >> (2u * n)) != 0u;
        int y = 0, mn = 0, mx = 0;
        for (int i = static_cast<int>(2u * n) - 1; i >= 0; --i) {
          y += ((mask >> i) & 1u) != 0u ? -1 : 1;
          mn = std::min(mn, y);
          mx = std::max(mx, y);
        }
        for (u32 h = w.hlo; h <= w.hhi; ++h) {
          const bool cneg = !hi && mn < 0;
          const bool cfin = !hi && !cneg && y != 0;
          const bool cab = !hi && !cneg && !cfin && static_cast<int>(h) < mx;
          if (hi || cneg || cfin || cab) {
            if (hi) ++high;
            else if (cneg) ++neg;
            else if (cfin) ++fin;
            else ++above;
            if (!rk_bad(mask, n, h)) ++bad;
            if (!nx_bad(mask, n, h)) ++bad;
          } else {
            if (!rk_is(mask, n, h, idx[h])) ++bad;
            if (!un_is(n, h, idx[h], mask)) ++bad;
            if (have[h] && !nx_is(prev[h], n, h, mask)) ++bad;
            seq[h].push_back(mask);
            prev[h] = mask;
            have[h] = true;
            ++idx[h];
          }
        }
      }
      for (u32 h = w.hlo; h <= w.hhi; ++h) {
        if (have[h] && !nx_none(prev[h], n, h)) ++bad;
        if (!count_is(n, h, idx[h])) ++bad;
        if (idx[h] > 0u) ++pairs;
        for (const u64 m : seq[h]) digest = mix(digest, m);
        words += idx[h];
      }
    }
    CHECK(high == w.high);
    CHECK(neg == w.neg);
    CHECK(fin == w.fin);
    CHECK(above == w.above);
  } else {
    Dfs d;
    d.digest = kFnv0;
    u64 rt_want = 0;
    for (u32 n = w.nlo; n <= w.nhi; ++n) {
      for (u32 h = w.hlo; h <= w.hhi; ++h) {
        const u64 c = cnt(n, h);
        if (c == 0u || c > kLimB) continue;
        ++pairs;
        d.walk(n, h, c);
        rt_want += (c + kStepB - 1u) / kStepB + (((c - 1u) % kStepB) != 0u ? 1u : 0u);
      }
    }
    bad = d.bad;
    words = d.words;
    digest = d.digest;
    CHECK(d.rt == rt_want);
  }
  CHECK(bad == 0u);
  CHECK(words == w.words);
  CHECK(pairs == w.pairs);
  CHECK(digest == w.digest);
}

// Sampled ranks: unrank gives a valid mask, rank inverts it, next of it is unrank(rank + 1) or NoNext at the last rank.
void check_rank(u32 n, u32 h, u64 N, u64 rk, u64* dg, u64* bad) {
  u64 m = kSent;
  if (hdyck_unrank(n, h, rk, &m) != HdResult::Ok) {
    ++*bad;
    return;
  }
  if (!ovalid(m, n, h)) ++*bad;
  if (!rk_is(m, n, h, rk)) ++*bad;
  if (rk + 1u < N) {
    u64 nx = kSent, m2 = kSent;
    if (hdyck_next(m, n, h, &nx) != HdResult::Ok || hdyck_unrank(n, h, rk + 1u, &m2) != HdResult::Ok || nx != m2) ++*bad;
  } else if (!nx_none(m, n, h)) {
    ++*bad;
  }
  *dg = mix(mix(*dg, rk), m);
}

void run_c(u32 n0, u32 n1) {
  for (u32 n = n0; n <= n1; ++n) {
    u64 dg = kFnv0, bad = 0, ranks = 0, rej = 0;
    u32 pairs = 0;
    for (u32 h = 0; h <= 32u; ++h) {
      const u64 N = cnt(n, h);
      if (N <= kLimB) continue;
      ++pairs;
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      std::set<u64> seen(rks.begin(), rks.end());
      u64 x = seed_c(n, h);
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
        check_rank(n, h, N, v, &dg, &bad);
        ++ranks;
      }
    }
    CHECK(bad == 0u);
    CHECK(pairs == kC[n].pairs);
    CHECK(ranks == kC[n].ranks);
    CHECK(rej == kC[n].rej);
    CHECK(dg == kC[n].digest);
  }
}

void run_d(u32 a, u32 b) {
  for (u32 q = a; q <= b; ++q) {
    const u32 n = kDP[q][0], h = kDP[q][1];
    const u64 N = cnt(n, h);
    CHECK(N > 1000000000000000ULL);
    std::set<u64> seen;
    {  // the ranks extent C took for this pair
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      seen.insert(rks.begin(), rks.end());
      u64 x = seed_c(n, h);
      while (seen.size() < kNC) {
        x = xorshift(x);
        seen.insert(x % N);
      }
    }
    u64 x = seed_d(n, h), dg = kFnv0, bad = 0, rej = 0, got = 0;
    while (got < kND) {
      x = xorshift(x);
      const u64 v = x % N;
      if (!seen.insert(v).second) {
        ++rej;
        continue;
      }
      check_rank(n, h, N, v, &dg, &bad);
      ++got;
    }
    CHECK(bad == 0u);
    CHECK(got == kD[q].ranks);
    CHECK(rej == kD[q].rej);
    CHECK(dg == kD[q].digest);
  }
}

// The numerically smallest (small) or largest valid prefix of p characters that ends at height y inside [0, h].
std::string pref(u32 p, u32 y, u32 h, bool small) {
  std::string out;
  int c = 0;
  for (u32 i = 0; i < p; ++i) {
    const int q = static_cast<int>(p - i - 1u);
    const char order[2] = {small ? '(' : ')', small ? ')' : '('};
    for (const char ch : order) {
      const int nc = ch == '(' ? c + 1 : c - 1;
      if (nc < 0 || nc > static_cast<int>(h)) continue;
      const int d = std::abs(static_cast<int>(y) - nc);
      if (d <= q && (q - d) % 2 == 0) {
        out += ch;
        c = nc;
        break;
      }
    }
  }
  return out;
}

// Extent E: the carry description. The carry is the rightmost '(' whose prefix height y is at least 1, at character p (from the first): the characters after it are the largest completion from
// height y + 1 (y + 1 closing characters, then "()" pairs), so no later '(' can become ')'. The expected next keeps the prefix, turns the carry into ')' and appends the smallest completion from
// height y - 1 under the limits h and the remaining length. The prefix is the numerically smallest and the numerically largest valid prefix reaching height y at p (counted once when they agree).
// The test checks next(mask) = expected, both masks valid, expected larger, and rank(expected) = rank(mask) + 1. The tallies name the cases where only h stops the '(' of the tail, where only the
// remaining length stops it, and where both do.
void tail_flags(u32 y, u32 r, u32 h, bool* ho, bool* lo, bool* bo) {
  for (u32 i = r; i > 0u; --i) {
    const bool hb = y + 1u > h;
    const bool lb = y + 1u > i - 1u;
    if (hb && lb) *bo = true;
    else if (hb) *ho = true;
    else if (lb) *lo = true;
    if (!hb && !lb) ++y;
    else --y;
  }
}
void run_e(u32 gi) {
  const EGold& e = kE[gi];
  u64 dg = kFnv0, bad = 0, cases = 0, nho = 0, nlo = 0, nbo = 0;
  for (u32 h = e.hlo; h <= e.hhi; ++h) {
    for (u32 n = 1; n <= 32u; ++n) {
      for (u32 p = 0; p < 2u * n; ++p) {
        const u32 r = 2u * n - p - 1u;
        for (u32 y = 1; y <= std::min(p, h); ++y) {
          if ((p - y) % 2u != 0u || y + 1u > h || r < y + 1u || (r - (y + 1u)) % 2u != 0u) continue;
          std::string seen;
          for (int pass = 0; pass < 2; ++pass) {
            const std::string pf = pref(p, y, h, pass == 0);
            if (pass == 1 && pf == seen) continue;
            seen = pf;
            std::string ms = pf + "(" + std::string(y + 1u, ')');
            for (u32 i = 0; i < (r - y - 1u) / 2u; ++i) ms += "()";
            const u64 m = tomask(ms);
            const u64 want = tomask(pf + ")" + smallest_tail(y - 1u, r, h));
            ++cases;
            bool ho = false, lo = false, bo = false;
            tail_flags(y - 1u, r, h, &ho, &lo, &bo);
            if (ho) ++nho;
            if (lo) ++nlo;
            if (bo) ++nbo;
            u64 nx = kSent, a = kSent, b2 = kSent;
            if (hdyck_next(m, n, h, &nx) != HdResult::Ok || nx != want) ++bad;
            if (!ovalid(m, n, h) || !ovalid(want, n, h) || want <= m) ++bad;
            if (hdyck_rank(m, n, h, &a) != HdResult::Ok || hdyck_rank(want, n, h, &b2) != HdResult::Ok || b2 != a + 1u) ++bad;
            dg = mix(mix(dg, m), want);
          }
        }
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(cases == e.cases);
  CHECK(nho == e.honly);
  CHECK(nlo == e.lonly);
  CHECK(nbo == e.both);
  CHECK(dg == e.digest);
}
}  // namespace

TEST_CASE("count: every pair against the forward table and the reference digest; tallies", "[hdyck][A]") {
  u64 dg = kFnv0, bad = 0, maxv = 0, zero = 0, pos = 0, ones = 0;
  std::vector<u64> vals;
  for (u32 n = 0; n <= 32u; ++n) {
    for (u32 h = 0; h <= 32u; ++h) {
      const u64 c = cnt(n, h);
      if (c != ocount(n, h)) ++bad;
      if (h >= n && c != catalan(n)) ++bad;  // h at or above n: the Catalan number
      if (h == 0u && n >= 1u && c != 0u) ++bad;
      if (h == 1u && n >= 1u && c != 1u) ++bad;
      dg = mix(dg, c);
      vals.push_back(c);
      if (c > maxv) maxv = c;
      if (c == 0u) ++zero; else ++pos;
      if (c == 1u) ++ones;
    }
  }
  std::sort(vals.begin(), vals.end());
  const std::size_t distinct = static_cast<std::size_t>(std::unique(vals.begin(), vals.end()) - vals.begin());
  CHECK(bad == 0u);
  CHECK(vals.size() == 1089u);
  CHECK(dg == kCountDigest);
  CHECK(distinct == kDistinctCounts);
  CHECK(pos == kPositive);
  CHECK(zero == kZero);
  CHECK(ones == kOnes);
  CHECK(maxv == kCat32);
}

TEST_CASE("table bound: every entry is at most C(64, 32), no wrap; the limits at (32, 32), (32, 31), (31, 32)", "[hdyck][A]") {
  // Entries are path counts of at most 64 steps ending at height 0, so at most C(64, 32) < 2^64. The forward table (no wrap, checked) reaches the reference maximum for h = 32.
  u64 maxe = 0, bad = 0;
  const Fwd& t = fwd(32);
  for (u32 i = 0; i <= 64u; ++i) {
    for (u32 y = 0; y <= 32u; ++y) {
      if (t.f[i][y] > maxe) maxe = t.f[i][y];
    }
  }
  CHECK(maxe <= kC6432);
  CHECK(maxe == kMaxEntry);
  CHECK(bad == 0u);
  CHECK(count_is(32, 32, kCat32));
  CHECK(count_is(32, 31, 55534064877048197ULL));
  CHECK(count_is(31, 32, 14544636039226909ULL));  // h at or above n: C_31
  CHECK(count_is(31, 31, 14544636039226909ULL));
  CHECK(un_is(32, 32, 0, 0xFFFFFFFFULL));
  CHECK(un_is(32, 32, kCat32 - 1u, 0x5555555555555555ULL));
  CHECK(un_is(32, 31, 55534064877048196ULL, 0x5555555555555555ULL));
  CHECK(un_is(31, 32, 14544636039226908ULL, 0x1555555555555555ULL));
  CHECK(rk_is(0x5555555555555555ULL, 32, 32, kCat32 - 1u));
  CHECK(rk_is(0x5555555555555555ULL, 32, 31, 55534064877048196ULL));
  CHECK(rk_is(0x1555555555555555ULL, 31, 32, 14544636039226908ULL));
  CHECK(nx_none(0x5555555555555555ULL, 32, 32));
  CHECK(nx_none(0x1555555555555555ULL, 31, 32));
  CHECK(nx_is(0xFFFFFFFFULL, 32, 32, 0x17FFFFFFFULL));
  // n = 32 with the top bits set: bit 63 is the first character and ')' there is below height 0; n = 31 has no bit at 62 or above.
  u64 bad2 = 0;
  for (u32 h = 0; h <= 32u; ++h) {
    if (!rk_bad(u64{1} << 63, 32, h) || !nx_bad(u64{1} << 63, 32, h) || !rk_bad(kMax64, 32, h) || !rk_bad(0xC000000000000000ULL, 32, h)) ++bad2;
    if (!rk_bad(0xFFFFFFFF00000000ULL, 32, h) || !nx_bad(0xFFFFFFFF00000000ULL, 32, h)) ++bad2;
    if (!rk_bad(u64{1} << 62, 31, h) || !rk_bad(u64{1} << 63, 31, h) || !nx_bad(0x4000000000000000ULL | 0x1555555555555555ULL, 31, h)) ++bad2;
    if (!rk_bad(0x2AAAAAAAAAAAAAABULL | (u64{1} << 63), 32, h)) ++bad2;
  }
  CHECK(bad2 == 0u);
  CHECK(rk_is(0x2AAAAAAAAAAAAAABULL, 32, 2, 0));
  CHECK(rk_bad(0x2AAAAAAAAAAAAAABULL, 32, 1));
  CHECK(rk_is(0xFFFFFFFFULL, 32, 32, 0));
  CHECK(rk_bad(0xFFFFFFFFULL, 32, 31));
  CHECK(rk_bad(0xFFFFFFFFFFFFFFFFULL, 32, 32));
}

TEST_CASE("header examples: count", "[hdyck][A]") {
  CHECK(count_is(0, 0, 1));
  CHECK(count_is(0, 32, 1));
  CHECK(count_is(1, 0, 0));
  CHECK(count_is(5, 0, 0));
  CHECK(count_is(1, 1, 1));
  CHECK(count_is(2, 1, 1));
  CHECK(count_is(3, 2, 4));
  CHECK(count_is(4, 2, 8));
  CHECK(count_is(5, 3, 34));
  CHECK(count_is(6, 3, 89));
  CHECK(count_is(8, 4, 1094));
  CHECK(count_is(10, 4, 9842));
  CHECK(count_is(12, 5, 147798));
  CHECK(count_is(16, 6, 24979584));
  CHECK(count_is(20, 8, 5674201118ULL));
  CHECK(count_is(24, 10, 1213717766550ULL));
  CHECK(count_is(32, 0, 0));
  CHECK(count_is(32, 1, 1));
  CHECK(count_is(32, 2, 2147483648ULL));
  CHECK(count_is(32, 3, 6557470319842ULL));
  CHECK(count_is(32, 8, 28392225268363046ULL));
  CHECK(count_is(32, 16, 55457120418290886ULL));
  CHECK(count_is(31, 32, 14544636039226909ULL));
  CHECK(count_is(32, 31, 55534064877048197ULL));
  CHECK(count_is(32, 32, kCat32));
  const u64 n4[6] = {0, 1, 8, 13, 14, 14};
  const u64 n5[6] = {0, 1, 16, 34, 41, 42};
  for (u32 h = 0; h < 6u; ++h) {
    CHECK(count_is(4, h, n4[h]));
    CHECK(count_is(5, h, n5[h]));
  }
}

TEST_CASE("header examples: rank, unrank, next; order pinned", "[hdyck][A]") {
  const u64 w32[4] = {0xB, 0xD, 0x13, 0x15};
  for (u32 i = 0; i < 4u; ++i) {
    CHECK(rk_is(w32[i], 3, 2, i));
    CHECK(un_is(3, 2, i, w32[i]));
    if (i + 1u < 4u) CHECK(nx_is(w32[i], 3, 2, w32[i + 1u]));
  }
  CHECK(nx_none(0x15, 3, 2));
  CHECK(rk_is(0x7, 3, 3, 0));
  CHECK(rk_is(0x2B, 4, 2, 0));
  CHECK(rk_is(0x55, 4, 2, 7));
  CHECK(rk_is(0x1D5, 6, 3, 20));
  CHECK(rk_is(0x57, 5, 3, 0));
  CHECK(rk_is(0x155, 5, 3, 33));
  CHECK(rk_is(0xFFFFFFFFULL, 32, 32, 0));
  CHECK(rk_is(0x5555555555555555ULL, 32, 32, kCat32 - 1u));
  CHECK(rk_is(0x5555555555555555ULL, 32, 1, 0));
  CHECK(rk_is(0x2AAAAAAAAAAAAAABULL, 32, 2, 0));
  CHECK(rk_is(0x155555559A556957ULL, 32, 3, 1000000));
  CHECK(rk_is(0, 0, 0, 0));
  CHECK(rk_bad(0x7, 3, 2));
  CHECK(rk_bad(0x1B, 3, 3));
  CHECK(rk_bad(0x3F, 3, 3));
  CHECK(rk_bad(0x38, 3, 3));
  CHECK(rk_bad(0xB, 3, 1));
  CHECK(rk_bad(0xF, 2, 2));
  CHECK(rk_bad(0x1, 0, 1));
  CHECK(rk_bad(0x2, 1, 1));
  CHECK(rk_bad(0x2, 1, 0));
  CHECK(rk_bad(0x0, 1, 0));
  CHECK(rk_bad(kMax64, 32, 32));
  CHECK(un_is(3, 2, 2, 0x13));
  CHECK(un_is(6, 3, 20, 0x1D5));
  CHECK(un_is(8, 4, 100, 0xEB3));
  CHECK(un_is(10, 4, 200, 0xB5D5));
  CHECK(un_is(12, 5, 5000, 0x7265F));
  CHECK(un_is(16, 6, 100000, 0x2DD5D4B));
  CHECK(un_is(20, 8, 100000000, 0x1DAD48EDDULL));
  CHECK(un_is(24, 10, 100000000000ULL, 0x4B67224DE77ULL));
  CHECK(un_is(32, 3, 1000000, 0x155555559A556957ULL));
  CHECK(un_is(32, 8, 1000000000000ULL, 0xAB2DB4FA1BCCCBULL));
  CHECK(un_is(32, 16, 1000000000000000ULL, 0xDB794834DF9A3DULL));
  CHECK(un_is(32, 32, 10000000000000000ULL, 0x8F6C4AB1D384BB7ULL));
  CHECK(un_is(32, 32, 0, 0xFFFFFFFFULL));
  CHECK(un_is(32, 32, kCat32 - 1u, 0x5555555555555555ULL));
  CHECK(un_is(32, 16, 0, 0xAAAAAAAAFFFFULL));
  CHECK(un_is(32, 2, 0, 0x2AAAAAAAAAAAAAABULL));
  CHECK(un_is(32, 2, 1, 0x2AAAAAAAAAAAAAADULL));
  CHECK(un_is(32, 1, 0, 0x5555555555555555ULL));
  CHECK(un_is(0, 0, 0, 0));
  CHECK(un_big(3, 2, 4));
  CHECK(un_big(1, 0, 0));
  CHECK(un_big(5, 0, 0));
  CHECK(un_big(32, 1, 1));
  const u64 w42[8] = {0x2B, 0x2D, 0x33, 0x35, 0x4B, 0x4D, 0x53, 0x55};
  for (u32 i = 0; i < 8u; ++i) {
    CHECK(un_is(4, 2, i, w42[i]));
    if (i + 1u < 8u) CHECK(nx_is(w42[i], 4, 2, w42[i + 1u]));
  }
  CHECK(nx_none(0x55, 4, 2));
  CHECK(nx_is(0xFFFFFFFFULL, 32, 32, 0x17FFFFFFFULL));
  CHECK(nx_none(0x5555555555555555ULL, 32, 32));
  CHECK(nx_none(0x5555555555555555ULL, 32, 1));
  CHECK(nx_is(0x2AAAAAAAAAAAAAABULL, 32, 2, 0x2AAAAAAAAAAAAAADULL));
  CHECK(nx_is(0x155555559A556957ULL, 32, 3, 0x155555559A55695BULL));
  CHECK(nx_none(0, 0, 0));
}

TEST_CASE("errors: check order, null output, bad arguments, nothing written on failure", "[hdyck][F]") {
  const u32 vals[7] = {0u, 1u, 2u, 31u, 32u, 33u, 4294967295u};
  u64 bad = 0;
  for (const u32 n : vals) {
    for (const u32 h : vals) {
      const bool argbad = n > 32u || h > 32u;
      u64 v = kSent;
      if (hdyck_count(n, h, nullptr) != HdResult::NullArgument) ++bad;
      if (hdyck_rank(0, n, h, nullptr) != HdResult::NullArgument) ++bad;
      if (hdyck_unrank(n, h, 0, nullptr) != HdResult::NullArgument) ++bad;
      if (hdyck_next(0, n, h, nullptr) != HdResult::NullArgument) ++bad;
      const HdResult c = hdyck_count(n, h, &v);
      if (argbad ? (c != HdResult::BadArgument || v != kSent) : (c != HdResult::Ok || v != ocount(n, h))) ++bad;
      v = kSent;
      const HdResult a = hdyck_rank(kMax64, n, h, &v);  // a bad mask with bad arguments: BadArgument first
      if (argbad ? (a != HdResult::BadArgument || v != kSent) : (a != HdResult::BadMask || v != kSent)) ++bad;
      v = kSent;
      const HdResult b = hdyck_unrank(n, h, kMax64, &v);
      if (argbad ? (b != HdResult::BadArgument || v != kSent) : (b != HdResult::RankTooLarge || v != kSent)) ++bad;
      v = kSent;
      const HdResult d = hdyck_next(kMax64, n, h, &v);
      if (argbad ? (d != HdResult::BadArgument || v != kSent) : (d != HdResult::BadMask || v != kSent)) ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(un_big(3, 2, 4));
  CHECK(un_big(3, 2, 5));
  CHECK(nx_bad(0x7, 3, 2));
  CHECK(nx_bad(1, 0, 1));
}

TEST_CASE("boundaries: n = 0, h = 0, h = 1, h = 2, h at or above n, bit 2n", "[hdyck][F]") {
  u64 bad = 0;
  for (u32 h = 0; h <= 32u; ++h) {  // n = 0: the empty word only
    if (!count_is(0, h, 1u) || !rk_is(0, 0, h, 0) || !un_is(0, h, 0, 0) || !un_big(0, h, 1) || !nx_none(0, 0, h)) ++bad;
    if (!rk_bad(1, 0, h) || !nx_bad(1, 0, h) || !rk_bad(kMax64, 0, h)) ++bad;
  }
  for (u32 n = 1; n <= 32u; ++n) {  // h = 0: no word; every mask is BadMask, next included (zero-count pairs give BadMask, not NoNext), every rank is RankTooLarge
    const u64 probes[4] = {0u, last_mask(n), kMax64, u64{1}};
    if (!count_is(n, 0, 0u) || !un_big(n, 0, 0) || !un_big(n, 0, 1) || !un_big(n, 0, kMax64)) ++bad;
    for (const u64 m : probes) {
      if (!rk_bad(m, n, 0) || !nx_bad(m, n, 0)) ++bad;
    }
    // h = 1: the single word ()()...(), rank 0 and NoNext
    if (!count_is(n, 1, 1u) || !un_is(n, 1, 0, last_mask(n)) || !rk_is(last_mask(n), n, 1, 0) || !nx_none(last_mask(n), n, 1) || !un_big(n, 1, 1)) ++bad;
    if (n >= 2u && (!rk_bad(first_mask(n, 2), n, 1) || !nx_bad(first_mask(n, 2), n, 1))) ++bad;
    // h = 2: the first word is ()... with the tail pattern, count 2^(n - 1)
    if (!count_is(n, 2, u64{1} << (n - 1u))) ++bad;
    // h at or above n: Catalan, the first word is n opening characters then n closing ones (mask 2^n - 1 pattern)
    for (u32 h = n; h <= 32u; h += (h < 31u ? 7u : 1u)) {
      if (!count_is(n, h, catalan(n)) || !un_is(n, h, 0, (n < 32u ? (u64{1} << n) - 1u : u64{0xFFFFFFFFULL}) & ((u64{1} << n) - 1u))) ++bad;
    }
  }
  CHECK(bad == 0u);
  // Bit 2n for 2n below 64 is invalid for every h.
  u64 bad3 = 0;
  for (u32 n = 0; n < 32u; ++n) {
    for (u32 h = 0; h <= 32u; ++h) {
      if (!rk_bad(u64{1} << (2u * n), n, h) || !nx_bad(u64{1} << (2u * n), n, h) || !rk_bad(last_mask(n) | (u64{1} << (2u * n)), n, h)) ++bad3;
    }
  }
  CHECK(bad3 == 0u);
}

TEST_CASE("first, last and one before last of every positive pair; NoNext at every pair; RankTooLarge at count, 2^64 - 1 and count + 1", "[hdyck][F]") {
  u64 bad = 0, pairs = 0, prevs = 0, zeros = 0, nonext = 0;
  for (u32 n = 0; n <= 32u; ++n) {
    for (u32 h = 0; h <= 32u; ++h) {
      const u64 N = cnt(n, h);
      if (N == 0u) {
        ++zeros;
        if (!un_big(n, h, 0) || !un_big(n, h, kMax64) || !nx_bad(last_mask(n), n, h)) ++bad;
        continue;
      }
      ++pairs;
      const u64 first = first_mask(n, h);
      const u64 last = last_mask(n);
      if (!ovalid(first, n, h) || !ovalid(last, n, h)) ++bad;
      if (!un_is(n, h, 0, first) || !rk_is(first, n, h, 0)) ++bad;
      if (!un_is(n, h, N - 1u, last) || !rk_is(last, n, h, N - 1u)) ++bad;
      if (nx_none(last, n, h)) ++nonext;
      if (N >= 2u) {
        ++prevs;
        u64 pm = kSent, one = kSent;
        if (hdyck_unrank(n, h, N - 2u, &pm) != HdResult::Ok || !ovalid(pm, n, h) || !rk_is(pm, n, h, N - 2u) || !nx_is(pm, n, h, last)) ++bad;
        if (hdyck_unrank(n, h, 1, &one) != HdResult::Ok || !nx_is(first, n, h, one)) ++bad;
      } else if (!nx_none(first, n, h)) {
        ++bad;
      }
      if (!un_big(n, h, N) || !un_big(n, h, kMax64) || !un_big(n, h, N + 1u)) ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(pairs == kPositive);
  CHECK(zeros == kZero);
  CHECK(nonext == kPositive);
  CHECK(prevs == kPositive - kOnes);
}

TEST_CASE("extent U: n 0 to 6, h 0 to 32, every mask below 2^(2n + 1)", "[hdyck][U]") { run_walk_group(0); }
TEST_CASE("extent U: n 7 to 8", "[hdyck][U]") { run_walk_group(1); }
TEST_CASE("extent U: n 9", "[hdyck][U]") { run_walk_group(2); }
TEST_CASE("extent B: walks n 10 to 11", "[hdyck][B]") { run_walk_group(3); }
TEST_CASE("extent B: walks n 12", "[hdyck][B]") { run_walk_group(4); }
TEST_CASE("extent B: walks n 13 to 32", "[hdyck][B]") { run_walk_group(5); }

TEST_CASE("extent U and B: bookkeeping of the walk groups and the round trip count", "[hdyck][B]") {
  u64 uwords = 0, upairs = 0, bwords = 0, bpairs = 0, hi = 0, ng = 0, fn = 0, ab = 0, rt = 0;
  for (u32 q = 0; q < 6u; ++q) {
    if (kWalk[q].nhi <= kLimU) {
      uwords += kWalk[q].words;
      upairs += kWalk[q].pairs;
      hi += kWalk[q].high;
      ng += kWalk[q].neg;
      fn += kWalk[q].fin;
      ab += kWalk[q].above;
    } else {
      bwords += kWalk[q].words;
      bpairs += kWalk[q].pairs;
    }
  }
  for (u32 n = kLimU + 1u; n <= 32u; ++n) {
    for (u32 h = 0; h <= 32u; ++h) {
      const u64 c = ocount(n, h);
      if (c > 0u && c <= kLimB) rt += (c + kStepB - 1u) / kStepB + (((c - 1u) % kStepB) != 0u ? 1u : 0u);
    }
  }
  CHECK(rt == kBRoundTrips);
  CHECK(rt == 141720u);
  CHECK(bpairs == 126u);
  CHECK(bwords == 9058504u);
  CHECK(upairs == 321u);
  CHECK(uwords == 200957u);
  CHECK(hi + ng + fn + ab + uwords == 23068650u);
}

TEST_CASE("extent C: 16 ranks for each pair with n above 9 and count above 300000, n 10 to 20", "[hdyck][C]") { run_c(10, 20); }
TEST_CASE("extent C: n 21 to 32", "[hdyck][C]") { run_c(21, 32); }

TEST_CASE("extent D: 20000 ranks for each of 4 large-count pairs, (32, 32) to (32, 20)", "[hdyck][D]") { run_d(0, 3); }
TEST_CASE("extent D: (32, 16) to (32, 10)", "[hdyck][D]") { run_d(4, 7); }
TEST_CASE("extent D: (31, 31) to (29, 15)", "[hdyck][D]") { run_d(8, 11); }

TEST_CASE("extent E: every carry case, h 1 to 13", "[hdyck][E]") { run_e(0); }
TEST_CASE("extent E: h 14 to 19", "[hdyck][E]") { run_e(1); }
TEST_CASE("extent E: h 20 to 24", "[hdyck][E]") { run_e(2); }
TEST_CASE("extent E: h 25 to 29", "[hdyck][E]") { run_e(3); }
TEST_CASE("extent E: h 30 to 32", "[hdyck][E]") { run_e(4); }

TEST_CASE("extent E: cell tallies, named cases", "[hdyck][E]") {
  u64 cells = 0, dup = 0, topn = 0, h1 = 0, h2 = 0, ycells = 0, ybound = 0, total = 0;
  for (u32 h = 1; h <= 32u; ++h) {
    for (u32 n = 1; n <= 32u; ++n) {
      for (u32 p = 0; p < 2u * n; ++p) {
        const u32 r = 2u * n - p - 1u;
        for (u32 y = 1; y <= std::min(p, h); ++y) {
          if ((p - y) % 2u != 0u || y + 1u > h || r < y + 1u || (r - (y + 1u)) % 2u != 0u) continue;
          ++cells;
          if (pref(p, y, h, true) == pref(p, y, h, false)) ++dup;
          if (p + 1u == 2u * n) ++topn;
          if (h == 1u) ++h1;
          if (h == 2u) ++h2;
          if (y == 1u) ++ycells;
          if (y + 1u == h) ++ybound;
        }
      }
    }
  }
  for (u32 q = 0; q < 5u; ++q) total += kE[q].cases;
  CHECK(cells == kECells);
  CHECK(dup == kEDup);
  CHECK(total == kECases);
  CHECK(total == 2u * cells - dup);
  CHECK(topn == 0u);  // the last character is always ')': the top position never carries
  CHECK(h1 == 0u);    // h = 1: one word, NoNext, no carry
  CHECK(h2 == 496u);
  CHECK(ycells > 0u);
  CHECK(ybound > 0u);
  u64 honly = 0, lonly = 0, both = 0;
  for (u32 q = 0; q < 5u; ++q) {
    honly += kE[q].honly;
    lonly += kE[q].lonly;
    both += kE[q].both;
  }
  CHECK(honly > 0u);
  CHECK(lonly == total);  // the tail always ends with the length stopping the last characters
  CHECK(both > 0u);
}
