// Tests for core/sparsek (gap-limited subset ranking). Evidence label: unit tests only (local sanitizer runs are reported separately from CI; see docs/sparsek.md).
// Oracles in this file do not use the library: a plain popcount-and-distance validity test, a depth-first enumeration with exact-fit pruning (extent B), an increment-and-test over all masks
// (extent U), a carry description for the successor (extent E) and a full-fill Pascal table. The goldens (FNV-style digests over whole 64-bit values, tallies) come from tools/sparsek_ref.py,
// which counts with a position DP and ranks most significant position first. The in-test Pascal table shares the Pascal recurrence with the library; the independent count evidence is the reference digest.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>
#include "sparsek.h"
using namespace lumora::sparsek;
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kFnv0 = 0xcbf29ce484222325ULL;
constexpr u64 kFnvP = 0x100000001b3ULL;
constexpr u64 kSent = 0xA5A5A5A55A5A5A5AULL;
constexpr u64 kMax64 = 0xFFFFFFFFFFFFFFFFULL;
constexpr u64 kC6432 = 1832624140942590534ULL;  // C(64, 32), the largest count
constexpr u32 kLimU = 12u;       // extent U: n up to this, k 0..14, g 1..64, every mask below 2^(n+1)
constexpr u64 kLimB = 100000u;   // extent B: n above kLimU and 1 <= count <= kLimB
constexpr u64 kStepB = 64u;      // B round trips at index 0, count - 1 and every 64th index
constexpr u32 kNC = 16u;         // extent C: ranks per triple (4 anchors + 12 draws)
constexpr u32 kND = 20000u;      // extent D: ranks per triple
struct Walk { u32 nlo, nhi, klo, khi, glo, ghi; u64 digest, words; u32 triples; u64 high, wrong, gap; };
struct CGold { u64 digest; u32 triples, ranks, rej; };
struct EGold { u32 glo, ghi; u64 digest; u32 cases; };
constexpr u64 kCountDigest = 0xc1011684246509b8ULL;
constexpr u32 kDistinctCounts = 1011;
constexpr u32 kPositive = 16080, kZero = 254320;
constexpr u32 kNegT = 249883, kSmallT = 4437;
constexpr u64 kBRoundTrips = 497290;
constexpr u64 kECases = 1370383, kEJ0 = 277666, kETop = 277666, kELower = 1092717;
const Walk kWalk[13] = {
  {0, 10, 0, 14, 1, 64, 0x643366234312f99cULL, 6765, 1444, 1965120, 1834112, 124243},
  {11, 11, 0, 14, 1, 64, 0x538e08c75b0d8354ULL, 3196, 155, 1966080, 1835008, 127876},
  {12, 12, 0, 14, 1, 64, 0x507c060ae6d90354ULL, 5539, 157, 3932160, 3670016, 256605},
  {13, 26, 0, 64, 1, 64, 0xf434299972b6b7d1ULL, 3184614, 2551, 0, 0, 0},
  {27, 33, 0, 64, 1, 64, 0x110fa224dc5947bbULL, 3289965, 1444, 0, 0, 0},
  {34, 38, 0, 64, 1, 64, 0xcd33e09ff9e0707bULL, 3042975, 1092, 0, 0, 0},
  {39, 43, 0, 64, 1, 64, 0x16a9b64ba847ff7bULL, 3473210, 1134, 0, 0, 0},
  {44, 47, 0, 64, 1, 64, 0xde9c4a7a65036839ULL, 2908614, 936, 0, 0, 0},
  {48, 51, 0, 64, 1, 64, 0x4ac39ff8f5a62b27ULL, 3137455, 962, 0, 0, 0},
  {52, 55, 0, 64, 1, 64, 0x1aee4b0fb93c2282ULL, 3284053, 985, 0, 0, 0},
  {56, 58, 0, 64, 1, 64, 0xad2e6e70355385bfULL, 2553079, 758, 0, 0, 0},
  {59, 61, 0, 64, 1, 64, 0x0500f71bd8055315ULL, 2914447, 771, 0, 0, 0},
  {62, 64, 0, 64, 1, 64, 0x65ddaee72a1209b7ULL, 3078141, 783, 0, 0, 0},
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
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 13
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 14
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 15
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 16
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 17
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 18
  {0xcbf29ce484222325ULL, 0, 0, 0},  // n 19
  {0x347c71f42543725aULL, 5, 80, 0},  // n 20
  {0x4030167b1278fbb5ULL, 8, 128, 0},  // n 21
  {0x9810c7498b39805cULL, 9, 144, 0},  // n 22
  {0xb2d797317cdcbd5fULL, 12, 192, 0},  // n 23
  {0x5cb8f1e7adaf700fULL, 13, 208, 0},  // n 24
  {0x289a0801f2b8ca11ULL, 14, 224, 0},  // n 25
  {0xf0bab8f7b2057a7bULL, 15, 240, 0},  // n 26
  {0xc697be357018a09fULL, 18, 288, 0},  // n 27
  {0xb27f8afbe80b8f8cULL, 21, 336, 0},  // n 28
  {0x6f27dd24e668354aULL, 25, 400, 0},  // n 29
  {0xa6a8adfa78dfa4c7ULL, 27, 432, 0},  // n 30
  {0x672157be1acf08b7ULL, 29, 464, 0},  // n 31
  {0x6e9c94e2197e6cc2ULL, 30, 480, 0},  // n 32
  {0x247dea82071c5b73ULL, 35, 560, 0},  // n 33
  {0x4bb78e804b1e753aULL, 38, 608, 0},  // n 34
  {0x6bfcc77f5c715a13ULL, 39, 624, 0},  // n 35
  {0xe9ae0b9eaa6dc756ULL, 42, 672, 0},  // n 36
  {0xe3f8aa676629f3d2ULL, 44, 704, 0},  // n 37
  {0xc7462345fc1f1b83ULL, 48, 768, 0},  // n 38
  {0xdcc5e6ff861a8db5ULL, 51, 816, 0},  // n 39
  {0x90c0244a85235218ULL, 53, 848, 0},  // n 40
  {0xb52581dfe9fe2efbULL, 59, 944, 0},  // n 41
  {0x298702de1d5c02ffULL, 61, 976, 0},  // n 42
  {0x21aecfaff08f25ddULL, 64, 1024, 0},  // n 43
  {0x8a85feffca983d26ULL, 67, 1072, 0},  // n 44
  {0x7cd620fb4bfe3e19ULL, 72, 1152, 0},  // n 45
  {0x95ef0ffecd3d007aULL, 73, 1168, 0},  // n 46
  {0x61506c959506d952ULL, 78, 1248, 0},  // n 47
  {0xc3cef3f2640bb073ULL, 81, 1296, 0},  // n 48
  {0x99c56dfe69ee1bd2ULL, 84, 1344, 0},  // n 49
  {0x509f74b9e106802dULL, 88, 1408, 0},  // n 50
  {0xba7363ef4f04db9eULL, 91, 1456, 0},  // n 51
  {0x1e57fb6476f15948ULL, 94, 1504, 0},  // n 52
  {0xea36c729cc9eda46ULL, 100, 1600, 0},  // n 53
  {0x5dccc4b445f98a16ULL, 102, 1632, 0},  // n 54
  {0xaecca341e293937aULL, 105, 1680, 0},  // n 55
  {0x7d074da91647936dULL, 109, 1744, 0},  // n 56
  {0x0254f2b49f0293c5ULL, 113, 1808, 0},  // n 57
  {0x6190e645a6f53840ULL, 117, 1872, 0},  // n 58
  {0xe086efe1bb6cd30cULL, 119, 1904, 0},  // n 59
  {0xef18a10920034d7fULL, 124, 1984, 0},  // n 60
  {0x564e4ff8caf69e65ULL, 127, 2032, 0},  // n 61
  {0x8c0a478a6c5a74e7ULL, 131, 2096, 0},  // n 62
  {0xe703b9b668025acdULL, 134, 2144, 0},  // n 63
  {0xc96b95045d78ad26ULL, 139, 2224, 0},  // n 64
};
const u32 kDT[12][3] = {{64, 32, 1}, {64, 31, 1}, {64, 33, 1}, {64, 30, 1}, {64, 34, 1}, {64, 28, 1}, {64, 36, 1}, {64, 24, 1}, {64, 40, 1}, {63, 32, 1}, {63, 31, 1}, {62, 31, 1}};
const CGold kD[12] = {
  {0x348156ebf411073dULL, 1, 20000, 0},  // (64, 32, 1) count 1832624140942590534
  {0xdc7bf87c651192e0ULL, 1, 20000, 0},  // (64, 31, 1) count 1777090076065542336
  {0xa1d059f5e248a154ULL, 1, 20000, 0},  // (64, 33, 1) count 1777090076065542336
  {0x91c340aaf9e2002dULL, 1, 20000, 0},  // (64, 30, 1) count 1620288010530347424
  {0xcb868334ad286164ULL, 1, 20000, 0},  // (64, 34, 1) count 1620288010530347424
  {0xa2b67b5691d17fc7ULL, 1, 20000, 0},  // (64, 28, 1) count 1118770292985239888
  {0x513b6abf4cbebbcfULL, 1, 20000, 0},  // (64, 36, 1) count 1118770292985239888
  {0x25fc50c01ef92f8eULL, 1, 20000, 0},  // (64, 24, 1) count 250649105469666120
  {0xb7f5e05dd2a635b4ULL, 1, 20000, 0},  // (64, 40, 1) count 250649105469666120
  {0xf68373f5dea70923ULL, 1, 20000, 0},  // (63, 32, 1) count 916312070471295267
  {0x8d8e8a9336c80605ULL, 1, 20000, 0},  // (63, 31, 1) count 916312070471295267
  {0x01ae71673fc5a0f2ULL, 1, 20000, 0},  // (62, 31, 1) count 465428353255261088
};
const EGold kE[3] = {
  {1, 1, 0x6fec6cbcf48063edULL, 720720},
  {2, 7, 0xe5848aaff48e7783ULL, 419742},
  {8, 64, 0x73050bc67436d38fULL, 229921},
};
u64 mix(u64 h, u64 x) { return (h ^ x) * kFnvP; }
u64 xorshift(u64 x) {
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return x;
}
u64 tri_seed(u32 n, u32 k, u32 g) { return (static_cast<u64>(n) << 16) | (static_cast<u64>(k) << 8) | g; }
u64 seed_c(u32 n, u32 k, u32 g) { return tri_seed(n, k, g) * 0x9E3779B97F4A7C15ULL + 0x1234567ULL; }
u64 seed_d(u32 n, u32 k, u32 g) { return tri_seed(n, k, g) * 0xD1B54A32D192ED03ULL + 0x7654321ULL; }
u64 shl(u64 w, u32 s) { return s >= 64u ? u64{0} : (w << s); }  // test-side guard: w is 0 whenever s is 64

// Full-fill Pascal table (every cell, no triangle shortcut). Shares the recurrence with the library.
struct Pascal {
  u64 c[65][65];
  Pascal() {
    for (u32 i = 0; i <= 64u; ++i) {
      for (u32 j = 0; j <= 64u; ++j) {
        if (j == 0u) c[i][j] = 1u;
        else if (i == 0u) c[i][j] = 0u;
        else c[i][j] = c[i - 1u][j - 1u] + c[i - 1u][j];
      }
    }
  }
};
const Pascal& pascal() {
  static const Pascal p;
  return p;
}
// Expected count from the header formula, with signed t so a negative t is visible.
u64 ocount(u32 n, u32 k, u32 g) {
  if (k == 0u) return 1u;
  const long long t = static_cast<long long>(n) - static_cast<long long>(k - 1u) * static_cast<long long>(g - 1u);
  if (t < static_cast<long long>(k)) return 0u;
  return pascal().c[static_cast<u32>(t)][k];
}
// Validity by plain popcount and distance test over all 64 bits (no library, no counts).
bool ovalid(u64 mask, u32 n, u32 k, u32 g) {
  if (n < 64u && (mask >> n) != 0u) return false;
  u32 pc = 0, last = 0;
  bool have = false;
  for (u32 i = 0; i < 64u; ++i) {
    if (((mask >> i) & 1u) != 0u) {
      ++pc;
      if (have && i - last < g) return false;
      last = i;
      have = true;
    }
  }
  return pc == k;
}
// Smallest valid mask: elements at 0, g, 2g, ... Largest: elements packed against the top, n - 1, n - 1 - g, ... (requires a nonzero count).
u64 first_mask(u32 k, u32 g) {
  u64 m = 0;
  for (u32 i = 0; i < k; ++i) m |= u64{1} << (i * g);
  return m;
}
u64 last_mask(u32 n, u32 k, u32 g) {
  u64 m = 0;
  for (u32 i = 0; i < k; ++i) m |= u64{1} << (n - 1u - i * g);
  return m;
}
u64 cnt(u32 n, u32 k, u32 g) {
  u64 v = kSent;
  REQUIRE(sparsek_count(n, k, g, &v) == SkResult::Ok);
  return v;
}
bool count_is(u32 n, u32 k, u32 g, u64 want) {
  u64 v = kSent;
  return sparsek_count(n, k, g, &v) == SkResult::Ok && v == want;
}
bool rk_is(u64 mask, u32 n, u32 k, u32 g, u64 want) {
  u64 v = kSent;
  return sparsek_rank(mask, n, k, g, &v) == SkResult::Ok && v == want;
}
bool un_is(u32 n, u32 k, u32 g, u64 rank, u64 want) {
  u64 v = kSent;
  return sparsek_unrank(n, k, g, rank, &v) == SkResult::Ok && v == want;
}
bool nx_is(u64 mask, u32 n, u32 k, u32 g, u64 want) {
  u64 v = kSent;
  return sparsek_next(mask, n, k, g, &v) == SkResult::Ok && v == want;
}
bool nx_none(u64 mask, u32 n, u32 k, u32 g) {
  u64 v = kSent;
  return sparsek_next(mask, n, k, g, &v) == SkResult::NoNext && v == kSent;
}
bool rk_bad(u64 mask, u32 n, u32 k, u32 g) {
  u64 v = kSent;
  return sparsek_rank(mask, n, k, g, &v) == SkResult::BadMask && v == kSent;
}
bool nx_bad(u64 mask, u32 n, u32 k, u32 g) {
  u64 v = kSent;
  return sparsek_next(mask, n, k, g, &v) == SkResult::BadMask && v == kSent;
}
bool un_big(u32 n, u32 k, u32 g, u64 rank) {
  u64 v = kSent;
  return sparsek_unrank(n, k, g, rank, &v) == SkResult::RankTooLarge && v == kSent;
}

// Extent B oracle: depth-first enumeration of the valid masks in numeric order, from the top position down. No counts, no rank or unrank, no successor rule: a position is taken only when it
// is not blocked, and a branch is entered only when the remaining positions can still hold the remaining elements (exact-fit pruning). Every emitted word is re-tested with the plain
// popcount-and-distance test, must exceed the previous word, and the final word must be last_mask. The library next is checked against the oracle on every step.
struct Dfs {
  u32 n = 0, k = 0, g = 1;
  u64 total = 0, idx = 0, prev = 0, bad = 0, rt = 0, digest = 0, words = 0;
  bool have = false;
  void emit(u64 w) {
    if (!ovalid(w, n, k, g)) ++bad;
    if (have && w <= prev) ++bad;
    if (have && !nx_is(prev, n, k, g, w)) ++bad;
    if (idx % kStepB == 0u || idx + 1u == total) {
      ++rt;
      if (!rk_is(w, n, k, g, idx)) ++bad;
      if (!un_is(n, k, g, idx, w)) ++bad;
    }
    digest = mix(digest, w);
    prev = w;
    have = true;
    ++idx;
    ++words;
  }
  bool fits(u32 left, u32 r, u32 blocked) const { return r == 0u || left >= blocked + r + (r - 1u) * (g - 1u); }
  void go(u32 left, u32 r, u32 blocked, u64 word) {
    if (r == 0u) {
      emit(shl(word, left));
      return;
    }
    if (left == 0u) return;
    const u32 nb = blocked > 0u ? blocked - 1u : 0u;
    if (fits(left - 1u, r, nb)) go(left - 1u, r, nb, word << 1);
    if (blocked == 0u && fits(left - 1u, r - 1u, g - 1u)) go(left - 1u, r - 1u, g - 1u, (word << 1) | 1u);
  }
  void walk(u32 nn, u32 kk, u32 gg, u64 count) {
    n = nn;
    k = kk;
    g = gg;
    total = count;
    idx = 0;
    have = false;
    go(n, k, 0u, 0u);
    if (idx != total) ++bad;
    if (have && prev != last_mask_any()) ++bad;
    if (have && !nx_none(prev, n, k, g)) ++bad;
  }
  u64 last_mask_any() const { return k == 0u ? u64{0} : last_mask(n, k, g); }
};

void run_walk_group(u32 gi) {
  const Walk& w = kWalk[gi];
  u64 words = 0, bad = 0, triples = 0, high = 0, wrong = 0, gap = 0;
  u64 digest = kFnv0;
  if (w.nhi <= kLimU) {
    // Extent U: every mask below 2^(n + 1) for every (k, g), against plain increment-and-test, classes exclusive in the order high bit, wrong count, gap.
    for (u32 n = w.nlo; n <= w.nhi; ++n) {
      u64 idx[15][65], prev[15][65];
      bool have[15][65];
      std::vector<u64> seq[15][65];  // valid masks per (k, g) in the order found; folded into the digest in (k, g) order like the reference
      for (u32 k = w.klo; k <= w.khi; ++k) {
        for (u32 g = w.glo; g <= w.ghi; ++g) {
          idx[k][g] = 0;
          prev[k][g] = 0;
          have[k][g] = false;
        }
      }
      for (u64 mask = 0; mask < (u64{2} << n); ++mask) {
        const bool hi = (mask >> n) != 0u;
        u32 pc = 0, mingap = 99, last = 0;
        bool any = false;
        for (u32 i = 0; i <= n; ++i) {
          if (((mask >> i) & 1u) != 0u) {
            ++pc;
            if (any && i - last < mingap) mingap = i - last;
            last = i;
            any = true;
          }
        }
        for (u32 k = w.klo; k <= w.khi; ++k) {
          for (u32 g = w.glo; g <= w.ghi; ++g) {
            const bool wr = !hi && pc != k;
            const bool gp = !hi && !wr && k >= 2u && mingap < g;
            if (hi || wr || gp) {
              if (hi) ++high;
              else if (wr) ++wrong;
              else ++gap;
              if (!rk_bad(mask, n, k, g)) ++bad;
              if (!nx_bad(mask, n, k, g)) ++bad;
            } else {
              if (!rk_is(mask, n, k, g, idx[k][g])) ++bad;
              if (!un_is(n, k, g, idx[k][g], mask)) ++bad;
              if (have[k][g] && !nx_is(prev[k][g], n, k, g, mask)) ++bad;
              seq[k][g].push_back(mask);
              prev[k][g] = mask;
              have[k][g] = true;
              ++idx[k][g];
            }
          }
        }
      }
      for (u32 k = w.klo; k <= w.khi; ++k) {
        for (u32 g = w.glo; g <= w.ghi; ++g) {
          if (have[k][g] && !nx_none(prev[k][g], n, k, g)) ++bad;
          if (!count_is(n, k, g, idx[k][g])) ++bad;
          if (idx[k][g] > 0u) ++triples;
          for (const u64 m : seq[k][g]) digest = mix(digest, m);
          words += idx[k][g];
        }
      }
    }
    CHECK(high == w.high);
    CHECK(wrong == w.wrong);
    CHECK(gap == w.gap);
  } else {
    Dfs d;
    d.digest = kFnv0;
    u64 rt_want = 0;
    for (u32 n = w.nlo; n <= w.nhi; ++n) {
      for (u32 k = w.klo; k <= w.khi; ++k) {
        for (u32 g = w.glo; g <= w.ghi; ++g) {
          const u64 c = cnt(n, k, g);
          if (c == 0u || c > kLimB) continue;
          ++triples;
          d.walk(n, k, g, c);
          rt_want += (c + kStepB - 1u) / kStepB + (((c - 1u) % kStepB) != 0u ? 1u : 0u);
        }
      }
    }
    bad = d.bad;
    words = d.words;
    digest = d.digest;
    CHECK(d.rt == rt_want);
  }
  CHECK(bad == 0u);
  CHECK(words == w.words);
  CHECK(triples == w.triples);
  CHECK(digest == w.digest);
}

// Sampled ranks: unrank gives a valid mask, rank inverts it, next of it is unrank(rank + 1) or NoNext at the last rank.
void check_rank(u32 n, u32 k, u32 g, u64 N, u64 rk, u64* h, u64* bad) {
  u64 m = kSent;
  if (sparsek_unrank(n, k, g, rk, &m) != SkResult::Ok) {
    ++*bad;
    return;
  }
  if (!ovalid(m, n, k, g)) ++*bad;
  if (!rk_is(m, n, k, g, rk)) ++*bad;
  if (rk + 1u < N) {
    u64 nx = kSent, m2 = kSent;
    if (sparsek_next(m, n, k, g, &nx) != SkResult::Ok || sparsek_unrank(n, k, g, rk + 1u, &m2) != SkResult::Ok || nx != m2) ++*bad;
  } else if (!nx_none(m, n, k, g)) {
    ++*bad;
  }
  *h = mix(mix(*h, rk), m);
}

void run_c(u32 n0, u32 n1) {
  for (u32 n = n0; n <= n1; ++n) {
    u64 h = kFnv0, bad = 0, ranks = 0, rej = 0;
    u32 triples = 0;
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        const u64 N = cnt(n, k, g);
        if (N <= kLimB) continue;
        ++triples;
        std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
        std::set<u64> seen(rks.begin(), rks.end());
        u64 x = seed_c(n, k, g);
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
          check_rank(n, k, g, N, v, &h, &bad);
          ++ranks;
        }
      }
    }
    CHECK(bad == 0u);
    CHECK(triples == kC[n].triples);
    CHECK(ranks == kC[n].ranks);
    CHECK(rej == kC[n].rej);
    CHECK(h == kC[n].digest);
  }
}

void run_d(u32 a, u32 b) {
  for (u32 q = a; q <= b; ++q) {
    const u32 n = kDT[q][0], k = kDT[q][1], g = kDT[q][2];
    const u64 N = cnt(n, k, g);
    CHECK(N > 1000000000000000ULL);
    std::set<u64> seen;
    {  // the ranks extent C took for this triple
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      seen.insert(rks.begin(), rks.end());
      u64 x = seed_c(n, k, g);
      while (seen.size() < kNC) {
        x = xorshift(x);
        seen.insert(x % N);
      }
    }
    u64 x = seed_d(n, k, g), h = kFnv0, bad = 0, rej = 0, got = 0;
    while (got < kND) {
      x = xorshift(x);
      const u64 v = x % N;
      if (!seen.insert(v).second) {
        ++rej;
        continue;
      }
      check_rank(n, k, g, N, v, &h, &bad);
      ++got;
    }
    CHECK(bad == 0u);
    CHECK(got == kD[q].ranks);
    CHECK(rej == kD[q].rej);
    CHECK(h == kD[q].digest);
  }
}

// Extent E: the carry description. For the carry index j (the lowest element that moves) and its position p: the lower elements j - 1 down to 0 are packed against p at gap g (none of them can
// move: each is exactly g below the next), the element j + 1 sits at p + g + 1 (so element j can move by one: the gap to it is g + 1) with the elements above it at gap g, and for j = k - 1
// any p up to n - 2 works (the top element is not at n - 1). The expected next is: element j at p + 1, the elements above unchanged, the lower elements back at 0, g, 2g, ... ,
// (j - 1)g. The test checks next(mask) = expected, both masks valid, expected larger, and rank(expected) = rank(mask) + 1.
u64 run_e_one(u32 glo, u32 ghi, u64* cases, u64* badp) {
  u64 h = kFnv0, bad = 0;
  for (u32 g = glo; g <= ghi; ++g) {
    for (u32 n = 1; n <= 64u; ++n) {
      for (u32 k = 1; k <= 64u; ++k) {
        for (u32 j = 0; j < k; ++j) {
          for (u32 p = j * g; p < n; ++p) {
            u64 m = 0, want = 0;
            for (u32 i = 0; i < j; ++i) m |= u64{1} << (p - (j - i) * g);
            m |= u64{1} << p;
            if (j + 1u == k) {
              if (p + 2u > n) continue;
            } else {
              const u32 top = p + g + 1u + (k - 2u - j) * g;
              if (top > n - 1u) continue;
              for (u32 i = 0; i + j + 1u < k; ++i) {
                const u64 b = u64{1} << (p + g + 1u + i * g);
                m |= b;
                want |= b;
              }
            }
            want |= u64{1} << (p + 1u);
            for (u32 i = 0; i < j; ++i) want |= u64{1} << (i * g);
            ++*cases;
            u64 nx = kSent, a = kSent, b2 = kSent;
            if (sparsek_next(m, n, k, g, &nx) != SkResult::Ok || nx != want) ++bad;
            if (!ovalid(m, n, k, g) || !ovalid(want, n, k, g) || want <= m) ++bad;
            if (sparsek_rank(m, n, k, g, &a) != SkResult::Ok || sparsek_rank(want, n, k, g, &b2) != SkResult::Ok || b2 != a + 1u) ++bad;
            h = mix(mix(h, m), want);
          }
        }
      }
    }
  }
  *badp = bad;
  return h;
}
void run_e(u32 gi) {
  u64 cases = 0, bad = 0;
  const u64 h = run_e_one(kE[gi].glo, kE[gi].ghi, &cases, &bad);
  CHECK(bad == 0u);
  CHECK(cases == kE[gi].cases);
  CHECK(h == kE[gi].digest);
}
}  // namespace

TEST_CASE("count: every triple against the formula and the reference digest; tallies", "[sparsek][A]") {
  u64 h = kFnv0, bad = 0, maxv = 0, ones = 0, neg = 0, small = 0, zero = 0, pos = 0, k0 = 0;
  std::vector<u64> vals;
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        const u64 c = cnt(n, k, g);
        if (c != ocount(n, k, g)) ++bad;
        h = mix(h, c);
        vals.push_back(c);
        if (c > maxv) maxv = c;
        if (c == 0u) ++zero; else ++pos;
        if (k == 0u) ++k0;
        if (k >= 1u && c == 1u) ++ones;
        if (k >= 1u) {
          const long long t = static_cast<long long>(n) - static_cast<long long>(k - 1u) * static_cast<long long>(g - 1u);
          if (t < 0) ++neg;
          else if (t < static_cast<long long>(k)) ++small;
        }
      }
    }
  }
  std::sort(vals.begin(), vals.end());
  const std::size_t distinct = static_cast<std::size_t>(std::unique(vals.begin(), vals.end()) - vals.begin());
  CHECK(bad == 0u);
  CHECK(vals.size() == 270400u);
  CHECK(h == kCountDigest);
  CHECK(distinct == kDistinctCounts);
  CHECK(pos == kPositive);
  CHECK(zero == kZero);
  CHECK(neg == kNegT);
  CHECK(small == kSmallT);
  CHECK(k0 == 4160u);
  CHECK(ones == 337u);
  CHECK(maxv == kC6432);
}

TEST_CASE("Pascal bound: every entry of the table is at most C(64, 32), and the largest count is reached only at (64, 32, 1)", "[sparsek][A]") {
  u64 maxe = 0, bad = 0, at = 0;
  for (u32 i = 0; i <= 64u; ++i) {
    for (u32 j = 0; j <= 64u; ++j) {
      if (pascal().c[i][j] > maxe) maxe = pascal().c[i][j];
      if (j > i && pascal().c[i][j] != 0u) ++bad;
    }
  }
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        if (cnt(n, k, g) == kC6432) {
          ++at;
          if (n != 64u || k != 32u || g != 1u) ++bad;
        }
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(maxe == kC6432);
  CHECK(at == 1u);
}

TEST_CASE("no wrap, no shift by 64: negative t, the u32 guard and k, g near 64", "[sparsek][A]") {
  // need = k + (k - 1)(g - 1) is at most 64 + 63 * 63 = 4033 and t = n - (k - 1)(g - 1) is negative for most (k, g) near 64: both are exact in u32 and signed arithmetic, never wrapped.
  u64 bad = 0, zeros = 0;
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 k = 56; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        const u64 want = ocount(n, k, g);
        if (!count_is(n, k, g, want)) ++bad;
        if (want == 0u) {
          ++zeros;
          if (!un_big(n, k, g, 0) || !un_big(n, k, g, kMax64) || !rk_bad(kMax64, n, k, g) || !rk_bad(0, n, k, g) || !nx_bad(kMax64, n, k, g)) ++bad;
        }
      }
    }
    for (u32 k = 1; k <= 64u; ++k) {
      for (u32 g = 56; g <= 64u; ++g) {
        if (!count_is(n, k, g, ocount(n, k, g))) ++bad;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(zeros > 0u);
  CHECK(count_is(64, 64, 64, 0));
  CHECK(count_is(64, 64, 1, 1));
  CHECK(count_is(64, 63, 1, 64));
  CHECK(count_is(64, 2, 64, 0));
  CHECK(count_is(64, 2, 63, 1));
  CHECK(un_big(64, 64, 64, 0));
  CHECK(un_big(64, 64, 64, kMax64));
  CHECK(rk_bad(kMax64, 64, 64, 64));
  CHECK(nx_bad(kMax64, 64, 64, 64));
  // n = 64 tests: bit 63 is the top position, nothing is shifted by 64.
  CHECK(count_is(64, 32, 1, kC6432));
  CHECK(count_is(63, 32, 1, 916312070471295267ULL));
  CHECK(count_is(64, 21, 3, 2024u));
  CHECK(count_is(64, 22, 3, 1u));
  CHECK(un_is(64, 32, 1, 0, 0xFFFFFFFFULL));
  CHECK(un_is(64, 32, 1, kC6432 - 1u, 0xFFFFFFFF00000000ULL));
  CHECK(un_is(63, 32, 1, 916312070471295266ULL, 0x7FFFFFFF80000000ULL));
  CHECK(un_is(64, 21, 3, 2023, 0x9249249249249248ULL));
  CHECK(un_is(64, 22, 3, 0, 0x9249249249249249ULL));
  CHECK(rk_is(0xFFFFFFFF00000000ULL, 64, 32, 1, kC6432 - 1u));
  CHECK(rk_is(0x9249249249249248ULL, 64, 21, 3, 2023));
  CHECK(rk_is(0x9249249249249249ULL, 64, 22, 3, 0));
  CHECK(rk_is(kMax64, 64, 64, 1, 0));
  CHECK(nx_none(kMax64, 64, 64, 1));
  CHECK(nx_none(0xFFFFFFFF00000000ULL, 64, 32, 1));
  CHECK(nx_none(0x9249249249249249ULL, 64, 22, 3));
  CHECK(nx_none(0x9249249249249248ULL, 64, 21, 3));
  CHECK(nx_is(0xFFFFFFFFULL, 64, 32, 1, 0x17FFFFFFFULL));
  CHECK(rk_bad(0x7FFFFFFF80000000ULL, 64, 32, 1) == false);
  CHECK(rk_bad(0x8000000000000000ULL, 63, 1, 1));
  CHECK(rk_bad(0x8000000000000001ULL, 63, 2, 1));
  CHECK(rk_is(0x8000000000000000ULL, 64, 1, 1, 63));
  CHECK(rk_bad(0x8000000000000000ULL, 64, 1, 64) == false);
}

TEST_CASE("order: numeric order of masks, the highest set bit dominates; header examples pin it", "[sparsek][A]") {
  const u64 w833[4] = {0x49, 0x89, 0x91, 0x92};
  for (u32 i = 0; i < 4u; ++i) {
    CHECK(un_is(8, 3, 3, i, w833[i]));
    CHECK(rk_is(w833[i], 8, 3, 3, i));
    if (i + 1u < 4u) CHECK(nx_is(w833[i], 8, 3, 3, w833[i + 1u]));
  }
  CHECK(nx_none(0x92, 8, 3, 3));
  const u64 w522[6] = {0x5, 0x9, 0xA, 0x11, 0x12, 0x14};
  for (u32 i = 0; i < 6u; ++i) CHECK(un_is(5, 2, 2, i, w522[i]));
  const u64 w632[4] = {0x15, 0x25, 0x29, 0x2A};
  for (u32 i = 0; i < 4u; ++i) CHECK(un_is(6, 3, 2, i, w632[i]));
  // first and last masks of large triples: the first has elements 0, g, 2g, ...; the last is packed against the top.
  u64 bad = 0, large = 0;
  for (u32 n = 13; n <= 64u; ++n) {
    for (u32 k = 1; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        const u64 N = ocount(n, k, g);
        if (N <= kLimB) continue;
        ++large;
        if (!un_is(n, k, g, 0, first_mask(k, g)) || !un_is(n, k, g, N - 1u, last_mask(n, k, g))) ++bad;
        if (!rk_is(first_mask(k, g), n, k, g, 0) || !rk_is(last_mask(n, k, g), n, k, g, N - 1u)) ++bad;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(large == 2908u - 0u);
}

TEST_CASE("header examples: count", "[sparsek][A]") {
  CHECK(count_is(0, 0, 1, 1));
  CHECK(count_is(5, 0, 3, 1));
  CHECK(count_is(4, 2, 1, 6));
  CHECK(count_is(5, 2, 2, 6));
  CHECK(count_is(6, 3, 2, 4));
  CHECK(count_is(10, 3, 3, 20));
  CHECK(count_is(7, 3, 3, 1));
  CHECK(count_is(8, 3, 3, 4));
  CHECK(count_is(12, 3, 4, 20));
  CHECK(count_is(12, 3, 5, 4));
  CHECK(count_is(12, 4, 4, 0));
  CHECK(count_is(20, 5, 3, 792));
  CHECK(count_is(30, 6, 4, 5005));
  CHECK(count_is(40, 7, 5, 11440));
  CHECK(count_is(64, 1, 64, 64));
  CHECK(count_is(64, 2, 63, 1));
  CHECK(count_is(64, 2, 64, 0));
  CHECK(count_is(64, 16, 4, 969));
  CHECK(count_is(64, 8, 8, 6435));
  CHECK(count_is(64, 21, 3, 2024));
  CHECK(count_is(64, 22, 3, 1));
  CHECK(count_is(64, 32, 1, kC6432));
  CHECK(count_is(63, 32, 1, 916312070471295267ULL));
  CHECK(count_is(64, 33, 2, 0));
  CHECK(count_is(64, 64, 1, 1));
  CHECK(count_is(64, 0, 64, 1));
  CHECK(count_is(5, 6, 1, 0));
  CHECK(count_is(3, 2, 5, 0));
}

TEST_CASE("header examples: rank, unrank, next", "[sparsek][A]") {
  CHECK(rk_is(0x5, 5, 2, 2, 0));
  CHECK(rk_is(0x12, 5, 2, 2, 4));
  CHECK(rk_is(0x14, 5, 2, 2, 5));
  CHECK(rk_is(0x15, 6, 3, 2, 0));
  CHECK(rk_is(0x2A, 6, 3, 2, 3));
  CHECK(rk_is(0x49, 8, 3, 3, 0));
  CHECK(rk_is(0x92, 8, 3, 3, 3));
  CHECK(rk_is(0x9, 4, 2, 3, 0));
  CHECK(rk_is(0x0, 5, 0, 3, 0));
  CHECK(rk_is(0x8000000000000001ULL, 64, 2, 63, 0));
  CHECK(rk_is(kMax64, 64, 64, 1, 0));
  CHECK(rk_is(0xFFFFFFFFULL, 64, 32, 1, 0));
  CHECK(rk_bad(0x3, 2, 2, 2));
  CHECK(rk_bad(0x6, 4, 2, 2));
  CHECK(rk_bad(0x9, 4, 2, 4));
  CHECK(rk_bad(0x1, 0, 0, 1));
  CHECK(rk_bad(0x0, 4, 1, 1));
  CHECK(rk_bad(0x100, 8, 1, 1));
  CHECK(rk_bad(kMax64, 64, 64, 2));
  CHECK(rk_bad(0x8000000000000001ULL, 64, 2, 64));
  CHECK(un_is(10, 3, 3, 5, 0x111));
  CHECK(un_is(12, 3, 4, 2, 0x221));
  CHECK(un_is(40, 7, 5, 5000, 0x4108210021ULL));
  CHECK(un_is(64, 21, 3, 1000, 0x9244924921249249ULL));
  CHECK(un_is(64, 21, 3, 5, 0x2492249249249249ULL));
  CHECK(un_is(64, 32, 1, 100000000000000000ULL, 0xF83E3B2BEA04D87ULL));
  CHECK(un_is(64, 2, 63, 0, 0x8000000000000001ULL));
  CHECK(un_is(64, 1, 64, 0, 0x1));
  CHECK(un_is(64, 1, 64, 63, 0x8000000000000000ULL));
  CHECK(un_is(64, 64, 1, 0, kMax64));
  CHECK(un_is(64, 0, 64, 0, 0));
  CHECK(un_big(4, 2, 1, 6));
  CHECK(un_big(64, 2, 64, 0));
  CHECK(un_big(5, 6, 1, 0));
  CHECK(un_big(7, 3, 3, 1));
  CHECK(nx_is(0x5, 5, 2, 2, 0x9));
  CHECK(nx_is(0x9, 5, 2, 2, 0xA));
  CHECK(nx_is(0xA, 5, 2, 2, 0x11));
  CHECK(nx_is(0x12, 5, 2, 2, 0x14));
  CHECK(nx_none(0x14, 5, 2, 2));
  CHECK(nx_is(0x49, 8, 3, 3, 0x89));
  CHECK(nx_is(0x91, 8, 3, 3, 0x92));
  CHECK(nx_none(0x92, 8, 3, 3));
  CHECK(nx_is(0xFFFFFFFFULL, 64, 32, 1, 0x17FFFFFFFULL));
  CHECK(nx_none(0x8000000000000001ULL, 64, 2, 63));
  CHECK(nx_none(0x0, 5, 0, 3));
  CHECK(nx_none(kMax64, 64, 64, 1));
  CHECK(nx_is(0x2492249249249249ULL, 64, 21, 3, 0x2492449249249249ULL));
}

TEST_CASE("errors: check order, null output, bad arguments, nothing written on failure", "[sparsek][F]") {
  const u32 vals[7] = {0u, 1u, 2u, 63u, 64u, 65u, 4294967295u};
  u64 bad = 0;
  for (const u32 n : vals) {
    for (const u32 k : vals) {
      for (const u32 g : vals) {
        const bool argbad = n > 64u || k > 64u || g == 0u || g > 64u;
        u64 v = kSent;
        if (sparsek_count(n, k, g, nullptr) != SkResult::NullArgument) ++bad;
        if (sparsek_rank(0, n, k, g, nullptr) != SkResult::NullArgument) ++bad;
        if (sparsek_unrank(n, k, g, 0, nullptr) != SkResult::NullArgument) ++bad;
        if (sparsek_next(0, n, k, g, nullptr) != SkResult::NullArgument) ++bad;
        const SkResult c = sparsek_count(n, k, g, &v);
        if (argbad ? (c != SkResult::BadArgument || v != kSent) : (c != SkResult::Ok || v != ocount(n, k, g))) ++bad;
        v = kSent;
        const SkResult a = sparsek_rank(kMax64, n, k, g, &v);  // a bad mask with bad arguments: BadArgument first
        if (argbad ? (a != SkResult::BadArgument || v != kSent) : (ovalid(kMax64, n, k, g) ? (a != SkResult::Ok) : (a != SkResult::BadMask || v != kSent))) ++bad;
        v = kSent;
        const SkResult b = sparsek_unrank(n, k, g, kMax64, &v);
        if (argbad ? (b != SkResult::BadArgument || v != kSent) : (b != SkResult::RankTooLarge || v != kSent)) ++bad;
        v = kSent;
        const SkResult d = sparsek_next(kMax64, n, k, g, &v);
        if (argbad ? (d != SkResult::BadArgument || v != kSent) : (ovalid(kMax64, n, k, g) ? (d != SkResult::NoNext || v != kSent) : (d != SkResult::BadMask || v != kSent))) ++bad;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(nx_bad(0x7, 3, 3, 1) == false);
  CHECK(nx_bad(0x3, 3, 2, 2));
  CHECK(nx_bad(1, 0, 0, 5));
  CHECK(nx_bad(0x1, 1, 0, 1));
  CHECK(un_big(5, 3, 1, 10));
  CHECK(un_is(5, 3, 1, 9, 0x1C));
  CHECK(un_big(5, 3, 1, 11));
}

TEST_CASE("boundaries: k = 0, k = 1, g = 1, k above n, bit n, n = 64", "[sparsek][F]") {
  u64 bad = 0;
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 g = 1; g <= 64u; ++g) {  // k = 0: the empty set only
      if (!count_is(n, 0, g, 1u) || !rk_is(0, n, 0, g, 0) || !un_is(n, 0, g, 0, 0) || !un_big(n, 0, g, 1) || !nx_none(0, n, 0, g)) ++bad;
      if (n < 64u && (!rk_bad(u64{1} << n, n, 0, g) || !nx_bad(u64{1} << n, n, 0, g))) ++bad;
      if (n > 0u && (!rk_bad(1, n, 0, g) || !nx_bad(1, n, 0, g))) ++bad;
      if (n > 0u) {  // k = 1: every single bit below n, rank = position, the distance rule is empty
        if (!count_is(n, 1, g, n)) ++bad;
        const u32 ps[3] = {0u, n / 2u, n - 1u};
        for (const u32 p : ps) {
          if (!rk_is(u64{1} << p, n, 1, g, p) || !un_is(n, 1, g, p, u64{1} << p)) ++bad;
          if (p + 1u < n ? !nx_is(u64{1} << p, n, 1, g, u64{1} << (p + 1u)) : !nx_none(u64{1} << p, n, 1, g)) ++bad;
        }
        if (!un_big(n, 1, g, n) || !rk_bad(0, n, 1, g) || !rk_bad(3, n, 1, g)) ++bad;
        if (n < 64u && !rk_bad(u64{1} << n, n, 1, g)) ++bad;
      }
    }
  }
  CHECK(bad == 0u);
  // g = 1: adjacent bits allowed, the count is C(n, k), the largest mask packs the top k bits.
  u64 bad1 = 0;
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 k = 0; k <= 64u; ++k) {
      if (!count_is(n, k, 1, k > n ? u64{0} : pascal().c[n][k])) ++bad1;
    }
  }
  CHECK(bad1 == 0u);
  // k above n: count 0, every mask is BadMask, every rank is RankTooLarge.
  u64 bad2 = 0;
  for (u32 n = 0; n <= 63u; ++n) {
    for (u32 k = n + 1u; k <= 64u; k += (k < 5u ? 1u : 11u)) {
      for (u32 g = 1; g <= 64u; g += 9u) {
        if (!count_is(n, k, g, 0u) || !un_big(n, k, g, 0) || !rk_bad(0, n, k, g) || !rk_bad((u64{1} << n) - 1u, n, k, g) || !nx_bad(0, n, k, g)) ++bad2;
      }
    }
  }
  CHECK(bad2 == 0u);
  // Bit n for n below 64 is invalid for every k and g; bit 63 is the top position for n = 64.
  u64 bad3 = 0;
  for (u32 n = 0; n < 64u; ++n) {
    for (u32 k = 0; k <= 64u; k += 3u) {
      for (u32 g = 1; g <= 64u; g += 7u) {
        if (!rk_bad(u64{1} << n, n, k, g) || !nx_bad(kMax64, n, k, g) || !rk_bad(kMax64 << n, n, k, g)) ++bad3;
      }
    }
  }
  CHECK(bad3 == 0u);
  CHECK(rk_is(u64{1} << 63, 64, 1, 1, 63));
  CHECK(rk_is((u64{1} << 63) | 1u, 64, 2, 63, 0));
  CHECK(rk_bad((u64{1} << 63) | 1u, 64, 2, 64));
  CHECK(nx_is(0x7FFFFFFFFFFFFFFEULL, 64, 63, 1, 0x7FFFFFFFFFFFFFFFULL) == false);
  CHECK(nx_is(0x7FFFFFFFFFFFFFFFULL, 64, 63, 1, 0xBFFFFFFFFFFFFFFFULL));
}

TEST_CASE("first, last and one before last of every positive triple; RankTooLarge at count, 2^64 - 1 and count + 1", "[sparsek][F]") {
  u64 bad = 0, triples = 0, prevs = 0, beyond = 0, zeros = 0;
  for (u32 n = 0; n <= 64u; ++n) {
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        const u64 N = cnt(n, k, g);
        if (N == 0u) {
          ++zeros;
          if (!un_big(n, k, g, 0) || !un_big(n, k, g, 1) || !un_big(n, k, g, kMax64)) ++bad;
          continue;
        }
        ++triples;
        const u64 first = k == 0u ? u64{0} : first_mask(k, g);
        const u64 last = k == 0u ? u64{0} : last_mask(n, k, g);
        if (!ovalid(first, n, k, g) || !ovalid(last, n, k, g)) ++bad;
        if (!un_is(n, k, g, 0, first) || !rk_is(first, n, k, g, 0)) ++bad;
        if (!un_is(n, k, g, N - 1u, last) || !rk_is(last, n, k, g, N - 1u) || !nx_none(last, n, k, g)) ++bad;
        if (N >= 2u) {
          ++prevs;
          u64 pm = kSent;
          if (sparsek_unrank(n, k, g, N - 2u, &pm) != SkResult::Ok || !ovalid(pm, n, k, g) || !rk_is(pm, n, k, g, N - 2u) || !nx_is(pm, n, k, g, last)) ++bad;
          u64 one = kSent;
          if (sparsek_unrank(n, k, g, 1, &one) != SkResult::Ok || !nx_is(first, n, k, g, one)) ++bad;
        } else if (!nx_none(first, n, k, g)) {
          ++bad;
        }
        if (!un_big(n, k, g, N) || !un_big(n, k, g, kMax64)) ++bad;
        if (N < kMax64) {
          ++beyond;
          if (!un_big(n, k, g, N + 1u)) ++bad;
        }
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(triples == kPositive);
  CHECK(zeros == kZero);
  CHECK(beyond == kPositive);
  CHECK(prevs == kPositive - 4160u - 337u + 0u * 1u);
}

TEST_CASE("extent U: n 0 to 10, k 0 to 14, every g, every mask below 2^(n + 1)", "[sparsek][U]") { run_walk_group(0); }
TEST_CASE("extent U: n 11", "[sparsek][U]") { run_walk_group(1); }
TEST_CASE("extent U: n 12", "[sparsek][U]") { run_walk_group(2); }
TEST_CASE("extent B: walks n 13 to 26", "[sparsek][B]") { run_walk_group(3); }
TEST_CASE("extent B: walks n 27 to 33", "[sparsek][B]") { run_walk_group(4); }
TEST_CASE("extent B: walks n 34 to 38", "[sparsek][B]") { run_walk_group(5); }
TEST_CASE("extent B: walks n 39 to 43", "[sparsek][B]") { run_walk_group(6); }
TEST_CASE("extent B: walks n 44 to 47", "[sparsek][B]") { run_walk_group(7); }
TEST_CASE("extent B: walks n 48 to 51", "[sparsek][B]") { run_walk_group(8); }
TEST_CASE("extent B: walks n 52 to 55", "[sparsek][B]") { run_walk_group(9); }
TEST_CASE("extent B: walks n 56 to 58", "[sparsek][B]") { run_walk_group(10); }
TEST_CASE("extent B: walks n 59 to 61", "[sparsek][B]") { run_walk_group(11); }
TEST_CASE("extent B: walks n 62 to 64", "[sparsek][B]") { run_walk_group(12); }

TEST_CASE("extent U and B: bookkeeping of the walk groups and the round trip count", "[sparsek][B]") {
  u64 uwords = 0, utri = 0, bwords = 0, btri = 0, hi = 0, wr = 0, gp = 0, rt = 0;
  for (u32 q = 0; q < 13u; ++q) {
    if (kWalk[q].nhi <= kLimU) {
      uwords += kWalk[q].words;
      utri += kWalk[q].triples;
      hi += kWalk[q].high;
      wr += kWalk[q].wrong;
      gp += kWalk[q].gap;
    } else {
      bwords += kWalk[q].words;
      btri += kWalk[q].triples;
    }
  }
  for (u32 n = kLimU + 1u; n <= 64u; ++n) {
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 g = 1; g <= 64u; ++g) {
        const u64 c = ocount(n, k, g);
        if (c > 0u && c <= kLimB) rt += (c + kStepB - 1u) / kStepB + (((c - 1u) % kStepB) != 0u ? 1u : 0u);
      }
    }
  }
  CHECK(rt == kBRoundTrips);
  CHECK(btri == 11416u);
  CHECK(bwords == 30866553u);
  CHECK(utri == 1756u);
  CHECK(hi + wr + gp + uwords == 15726720u);
  CHECK(uwords == 15500u);
  CHECK(hi == 7863360u);
  CHECK(wr == 7339136u);
  CHECK(gp == 508724u);
}

TEST_CASE("extent C: 16 ranks for each triple with n above 12 and count above 100000, n 13 to 30", "[sparsek][C]") { run_c(13, 30); }
TEST_CASE("extent C: n 31 to 45", "[sparsek][C]") { run_c(31, 45); }
TEST_CASE("extent C: n 46 to 64", "[sparsek][C]") { run_c(46, 64); }

TEST_CASE("extent D: 20000 ranks for each of 3 large-count triples, (64, 32, 1) to (64, 33, 1)", "[sparsek][D]") { run_d(0, 2); }
TEST_CASE("extent D: (64, 30, 1) to (64, 28, 1)", "[sparsek][D]") { run_d(3, 5); }
TEST_CASE("extent D: (64, 36, 1) to (63, 32, 1)", "[sparsek][D]") { run_d(6, 9); }
TEST_CASE("extent D: (63, 31, 1) and (62, 31, 1)", "[sparsek][D]") { run_d(10, 11); }

TEST_CASE("extent E: every carry case, g 1", "[sparsek][E]") { run_e(0); }
TEST_CASE("extent E: g 2 to 7", "[sparsek][E]") { run_e(1); }
TEST_CASE("extent E: g 8 to 64", "[sparsek][E]") { run_e(2); }

TEST_CASE("extent E: case tallies, named cases", "[sparsek][E]") {
  u64 cases = 0, j0 = 0, top = 0, low = 0, k1 = 0, g1 = 0, topn = 0;
  for (u32 g = 1; g <= 64u; ++g) {
    for (u32 n = 1; n <= 64u; ++n) {
      for (u32 k = 1; k <= 64u; ++k) {
        for (u32 j = 0; j < k; ++j) {
          for (u32 p = j * g; p < n; ++p) {
            if (j + 1u == k ? (p + 2u > n) : (p + g + 1u + (k - 2u - j) * g > n - 1u)) continue;
            ++cases;
            if (j == 0u) ++j0;
            if (j + 1u == k) ++top;
            if (j >= 1u) ++low;  // a lower element is rejected for the distance rule while a higher one is accepted
            if (k == 1u) ++k1;
            if (g == 1u) ++g1;
            if (p + 1u == n) ++topn;
          }
        }
      }
    }
  }
  CHECK(cases == kECases);
  CHECK(j0 == kEJ0);
  CHECK(top == kETop);
  CHECK(low == kELower);
  CHECK(k1 > 0u);
  CHECK(g1 == kE[0].cases);
  CHECK(topn == 0u);  // the top position n - 1 never takes the carry: it can only be an element that stays
  CHECK(kE[0].cases + kE[1].cases + kE[2].cases == kECases);
}
