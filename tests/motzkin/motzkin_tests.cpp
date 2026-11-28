// Tests for core/motzkin. Expected values come from the header examples, from FNV-1a 64-bit digests made by tools/motzkin_ref.py (Python standard library only; the
// counts there use a closed form and two other formulas, the words are checked against a depth-first enumeration; see docs/motzkin.md), and from test-only oracles of
// a different method than the library: a height loop for validity, a depth-first enumeration of all words in lexicographic order for n <= 16, the three-term and the
// Catalan-sum formulas for the counts, and the order checks rank(unrank(r)) = r, next(unrank(r)) = unrank(r + 1) and unrank(r) < unrank(r + 1). Extents G1 to G9 are
// listed in docs/motzkin.md. Checks are collected in counters and asserted once per case (a loop of millions of calls is one assertion).
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "motzkin.h"

namespace {
using lumora::motzkin::MoResult;
using lumora::motzkin::motzkin_count;
using lumora::motzkin::motzkin_next;
using lumora::motzkin::motzkin_rank;
using lumora::motzkin::motzkin_unrank;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kFnv0 = 0xcbf29ce484222325ull;
constexpr u64 kSent = 0xFEEDFACECAFEBEEFull;  // never a valid output: it holds the pair 0b11 and is above every M_n

constexpr u64 kDigestG4 = 0xB4CA3E20388D901BULL;
constexpr u64 kTotalG4 = 1344379u;
constexpr u64 kDigestG5 = 0x03B96E46904487E2ULL;
constexpr u64 kTotalG5 = 1398101u;
constexpr u64 kValidG5 = 3562u;
constexpr u64 kDigestG6 = 0x1F9B9BE0336EE2E2ULL;
constexpr u64 kTotalG6 = 320572u;
constexpr u64 kDigestG9First = 0xC4869A5B67611DD0ULL;
constexpr u64 kDigestG9Last = 0x2FF47B14ED7C33A4ULL;
constexpr u64 kDigestG7 = 0x30F26FF05B8A6E7DULL;
constexpr u64 kTotalG7 = 64000u;
constexpr u64 kM[33] = {1u, 1u, 2u, 4u, 9u, 21u, 51u, 127u, 323u, 835u, 2188u, 5798u, 15511u, 41835u, 113634u, 310572u, 853467u, 2356779u, 6536382u, 18199284u, 50852019u, 142547559u, 400763223u, 1129760415u, 3192727797u, 9043402501u, 25669818476u, 73007772802u, 208023278209u, 593742784829u, 1697385471211u, 4859761676391u, 13933569346707u};
constexpr u64 kDigest_flip = 0x947952FB5D18CA8BULL;
constexpr u64 kDigest_pair = 0x86E49B37B73C345CULL;
constexpr u64 kDigest_high = 0xEEDD148B27E26439ULL;
constexpr u64 kDigest_negp = 0x287E86C3675DE856ULL;
constexpr u64 kDigest_fh1 = 0x43E2E3201C762D98ULL;
constexpr u64 kDigest_fh2 = 0x8A6155D937AC06A8ULL;
constexpr u64 kDigest_rand = 0x39F201057276A673ULL;
constexpr u32 kAtt[7][33] = {
    {0, 4000, 8000, 12000, 16000, 20000, 24000, 28000, 32000, 36000, 40000, 44000, 48000, 52000, 56000, 60000, 64000, 68000, 72000, 76000, 80000, 84000, 88000, 92000, 96000, 100000, 104000, 108000, 112000, 116000, 120000, 124000, 128000},  // flip
    {0, 2000, 4000, 6000, 8000, 10000, 12000, 14000, 16000, 18000, 20000, 22000, 24000, 26000, 28000, 30000, 32000, 34000, 36000, 38000, 40000, 42000, 44000, 46000, 48000, 50000, 52000, 54000, 56000, 58000, 60000, 62000, 64000},  // pair
    {0, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 8000, 0},  // high
    {0, 2000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000},  // negp
    {0, 2000, 4000, 6000, 8000, 10000, 12000, 14000, 16000, 18000, 20000, 22000, 24000, 26000, 28000, 30000, 32000, 34000, 36000, 38000, 40000, 42000, 44000, 46000, 48000, 50000, 52000, 54000, 56000, 58000, 60000, 62000, 64000},  // fh1
    {0, 0, 2000, 4000, 6000, 8000, 10000, 12000, 14000, 16000, 18000, 20000, 22000, 24000, 26000, 28000, 30000, 32000, 34000, 36000, 38000, 40000, 42000, 44000, 46000, 48000, 50000, 52000, 54000, 56000, 58000, 60000, 62000},  // fh2
    {0, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000},  // rand
};
constexpr u32 kVal[7][33] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // flip
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // pair
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // high
    {0, 2000, 1040, 476, 227, 93, 48, 12, 5, 1, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // negp
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // fh1
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // fh2
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},  // rand
};
constexpr u32 kDis[7][33] = {
    {0, 2, 8, 22, 63, 172, 479, 1324, 3682, 9580, 19471, 31084, 41527, 48924, 54561, 59477, 63716, 67882, 71942, 75990, 79992, 83998, 88000, 92000, 96000, 100000, 104000, 108000, 112000, 116000, 120000, 124000, 128000},  // flip
    {0, 1, 4, 12, 36, 105, 306, 889, 2568, 6777, 12880, 18414, 22596, 25337, 27706, 29925, 31952, 33966, 35982, 38000, 40000, 42000, 44000, 46000, 48000, 50000, 52000, 54000, 56000, 58000, 60000, 62000, 64000},  // pair
    {0, 2062, 2120, 2232, 2493, 2954, 3445, 3905, 4431, 5362, 6466, 7238, 7663, 7789, 7855, 7866, 7855, 7865, 7845, 7845, 7820, 7843, 7800, 7791, 7735, 7713, 7666, 7608, 7458, 7247, 6625, 4651, 0},  // high
    {0, 0, 1, 3, 8, 20, 51, 131, 340, 827, 1544, 2376, 3123, 3648, 3863, 3943, 3981, 3986, 3998, 3998, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000, 4000},  // negp
    {0, 1, 2, 5, 12, 30, 76, 196, 512, 1353, 3423, 7228, 11878, 15635, 18538, 20606, 22340, 23676, 25148, 26447, 27838, 29165, 30478, 31768, 33191, 34504, 35851, 37158, 38491, 39806, 41147, 42559, 43865},  // fh1
    {0, 0, 1, 3, 9, 25, 69, 189, 518, 1414, 3567, 7505, 12571, 17538, 21171, 23998, 26275, 28393, 30398, 32224, 34284, 36242, 38022, 40037, 41922, 43930, 45821, 47816, 49789, 51609, 53729, 55725, 57565},  // fh2
    {0, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000, 200000},  // rand
};

constexpr const char* kClassName[7] = {"flip", "pair", "high", "negp", "fh1", "fh2", "rand"};
enum Cls : u32 { kFlip = 0, kPair = 1, kHigh = 2, kNegp = 3, kFh1 = 4, kFh2 = 5, kRand = 6 };
constexpr u64 kClassDigest[7] = {kDigest_flip, kDigest_pair, kDigest_high, kDigest_negp, kDigest_fh1, kDigest_fh2, kDigest_rand};

u64 fold(u64 h, u64 w) { return (h ^ w) * 0x100000001b3ull; }
u64 sm(u64 pos) {
  u64 z = 0x9E3779B97F4A7C15ull * (pos + 1u);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// Validity by a height loop (oracle). No shift by 64: for n = 32 there is no bit above the word to test.
bool valid_oracle(u64 mask, u32 n) {
  if (n < 32u && (mask >> (2u * n)) != 0u) return false;
  int h = 0;
  for (u32 i = 0u; i < n; ++i) {
    const u32 c = static_cast<u32>((mask >> (2u * (n - 1u - i))) & 3u);
    if (c == 3u) return false;
    if (c == 0u) ++h;
    if (c == 2u) --h;
    if (h < 0) return false;
  }
  return h == 0;
}

// Calls with a guard cell on each side of the output; a failure must leave the output untouched.
struct Cell {
  u64 pre = kSent;
  u64 v = kSent;
  u64 post = kSent;
};
struct Probe {
  u64 bad = 0u;
  u64 calls = 0u;
  MoResult fin(MoResult r, const Cell& c, u64& v) {
    ++calls;
    if (c.pre != kSent || c.post != kSent) ++bad;
    if (r == MoResult::Ok) {
      v = c.v;
      if (c.v == kSent) ++bad;
    } else if (c.v != kSent) {
      ++bad;
    }
    return r;
  }
  MoResult count(u32 n, u64& v) {
    Cell c;
    return fin(motzkin_count(n, &c.v), c, v);
  }
  MoResult rank(u64 m, u32 n, u64& v) {
    Cell c;
    return fin(motzkin_rank(m, n, &c.v), c, v);
  }
  MoResult unrank(u32 n, u64 k, u64& v) {
    Cell c;
    return fin(motzkin_unrank(n, k, &c.v), c, v);
  }
  MoResult next(u64 m, u32 n, u64& v) {
    Cell c;
    return fin(motzkin_next(m, n, &c.v), c, v);
  }
};

// Mask helpers. Characters are counted from the front (the most significant used pair).
u64 insert_u(u64 mask, u32 len, u32 p) {  // a U before character p of a word of len characters (p <= len)
  const u32 lo = 2u * (len - p);
  const u64 hi = mask >> lo;
  const u64 low = lo == 0u ? 0u : (mask & ((1ull << lo) - 1u));
  return (hi == 0u ? 0u : (hi << (lo + 2u))) | low;
}
u64 reverse_word(u64 mask, u32 n) {
  u64 r = 0u;
  for (u32 i = 0u; i < n; ++i) r = (r << 2u) | ((mask >> (2u * i)) & 3u);
  return r;
}
}  // namespace

TEST_CASE("motzkin G1 header examples", "[motzkin]") {
  Probe pr;
  u64 v = 0;
  u32 fails = 0;
  const u32 cn[11] = {0, 1, 2, 3, 4, 5, 8, 10, 20, 31, 32};
  const u64 cv[11] = {1, 1, 2, 4, 9, 21, 323, 2188, 50852019ull, 4859761676391ull, 13933569346707ull};
  for (u32 i = 0u; i < 11u; ++i) {
    if (pr.count(cn[i], v) != MoResult::Ok || v != cv[i]) ++fails;
  }
  const u64 w2[2] = {2u, 5u};
  const u64 w3[4] = {6u, 9u, 18u, 21u};
  const u64 w4[9] = {10u, 22u, 25u, 34u, 37u, 70u, 73u, 82u, 85u};
  for (u32 i = 0u; i < 2u; ++i) {
    if (pr.rank(w2[i], 2u, v) != MoResult::Ok || v != i) ++fails;
    if (pr.unrank(2u, i, v) != MoResult::Ok || v != w2[i]) ++fails;
  }
  for (u32 i = 0u; i < 4u; ++i) {
    if (pr.rank(w3[i], 3u, v) != MoResult::Ok || v != i) ++fails;
    if (pr.unrank(3u, i, v) != MoResult::Ok || v != w3[i]) ++fails;
  }
  for (u32 i = 0u; i < 9u; ++i) {
    if (pr.rank(w4[i], 4u, v) != MoResult::Ok || v != i) ++fails;
    if (pr.unrank(4u, i, v) != MoResult::Ok || v != w4[i]) ++fails;
  }
  if (pr.rank(0xAAAAAAAAull, 32u, v) != MoResult::Ok || v != 0u) ++fails;
  if (pr.rank(0x5555555555555555ull, 32u, v) != MoResult::Ok || v != 13933569346706ull) ++fails;
  if (pr.rank(0u, 0u, v) != MoResult::Ok || v != 0u) ++fails;
  const u64 bm[5] = {8u, 6u, 4u, 0u, 3u};
  for (u32 i = 0u; i < 5u; ++i) {
    if (pr.rank(bm[i], 2u, v) != MoResult::BadMask) ++fails;
    if (pr.next(bm[i], 2u, v) != MoResult::BadMask) ++fails;
  }
  if (pr.rank(0x12u, 2u, v) != MoResult::BadMask) ++fails;  // 0b10010: a bit at position 4
  struct U {
    u32 n;
    u64 r;
    u64 m;
  };
  const U us[] = {{5, 10, 0x92ull},
                  {8, 100, 0x1499ull},
                  {10, 1000, 0x1920Aull},
                  {16, 12345, 0x898696ull},
                  {20, 10000000ull, 0x68141A22Aull},
                  {32, 10000000000000ull, 0x41650044AA856686ull},
                  {32, 0, 0xAAAAAAAAull},
                  {32, 13933569346706ull, 0x5555555555555555ull},
                  {0, 0, 0}};
  for (const U& u : us) {
    if (pr.unrank(u.n, u.r, v) != MoResult::Ok || v != u.m) ++fails;
  }
  if (pr.unrank(3u, 4u, v) != MoResult::RankTooLarge) ++fails;
  if (pr.unrank(0u, 1u, v) != MoResult::RankTooLarge) ++fails;
  const u64 nx[4][3] = {{10, 4, 22}, {22, 4, 25}, {82, 4, 85}, {0xAAAAAAAAull, 32, 0x16AAAAAAAull}};
  for (const auto& e : nx) {
    if (pr.next(e[0], static_cast<u32>(e[1]), v) != MoResult::Ok || v != e[2]) ++fails;
  }
  if (pr.next(0x5555555555555552ull, 32u, v) != MoResult::Ok || v != 0x5555555555555555ull) ++fails;
  if (pr.next(85u, 4u, v) != MoResult::NoNext) ++fails;
  if (pr.next(0x5555555555555555ull, 32u, v) != MoResult::NoNext) ++fails;
  if (pr.next(0u, 0u, v) != MoResult::NoNext) ++fails;
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
}

TEST_CASE("motzkin G2 counts: library, constants, three-term and Catalan-sum oracles", "[motzkin]") {
  Probe pr;
  u64 pas[33][33];
  for (u32 i = 0u; i <= 32u; ++i) {
    for (u32 j = 0u; j <= 32u; ++j) pas[i][j] = 0u;
    pas[i][0] = 1u;
    for (u32 j = 1u; j <= i; ++j) pas[i][j] = pas[i - 1u][j - 1u] + (j <= i - 1u ? pas[i - 1u][j] : 0u);
  }
  u32 fails = 0u;
  for (u32 n = 0u; n <= 32u; ++n) {
    u64 v = 0u;
    if (pr.count(n, v) != MoResult::Ok || v != kM[n]) ++fails;
    u64 cat = 0u;  // sum over k of C(n, 2k) Cat(k)
    for (u32 k = 0u; 2u * k <= n; ++k) cat += pas[n][2u * k] * (pas[2u * k][k] / (k + 1u));
    if (cat != kM[n]) ++fails;
    if (n >= 2u && (n + 2u) * kM[n] != (2u * n + 1u) * kM[n - 1u] + (3u * n - 3u) * kM[n - 2u]) ++fails;
  }
  u64 v = 0u;
  const u32 big[6] = {33u, 34u, 64u, 65u, 1000u, 0xFFFFFFFFu};
  for (u32 n : big) {
    if (pr.count(n, v) != MoResult::BadArgument) ++fails;
  }
  Cell c;
  if (motzkin_count(5u, nullptr) != MoResult::NullArgument) ++fails;
  if (motzkin_count(33u, nullptr) != MoResult::NullArgument) ++fails;
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
  CHECK(c.pre == kSent);
}

TEST_CASE("motzkin G3 check order and untouched outputs", "[motzkin]") {
  Probe pr;
  u64 v = 0u;
  u32 fails = 0u;
  const u32 ns[5] = {33u, 40u, 64u, 65u, 0xFFFFFFFFu};
  for (u32 n : ns) {
    if (motzkin_rank(0u, n, nullptr) != MoResult::NullArgument) ++fails;
    if (motzkin_unrank(n, 0u, nullptr) != MoResult::NullArgument) ++fails;
    if (motzkin_next(0u, n, nullptr) != MoResult::NullArgument) ++fails;
    if (pr.rank(0xFFFFFFFFFFFFFFFFull, n, v) != MoResult::BadArgument) ++fails;  // n before mask
    if (pr.rank(0x5555555555555555ull, n, v) != MoResult::BadArgument) ++fails;
    if (pr.next(0xFFFFFFFFFFFFFFFFull, n, v) != MoResult::BadArgument) ++fails;
    if (pr.next(0x5555555555555555ull, n, v) != MoResult::BadArgument) ++fails;
    if (pr.unrank(n, 0u, v) != MoResult::BadArgument) ++fails;  // n before rank
    if (pr.unrank(n, 0xFFFFFFFFFFFFFFFFull, v) != MoResult::BadArgument) ++fails;
  }
  // null output before every other fault, with a valid and with invalid arguments
  if (motzkin_rank(0xFFFFFFFFFFFFFFFFull, 5u, nullptr) != MoResult::NullArgument) ++fails;
  if (motzkin_next(0xFFFFFFFFFFFFFFFFull, 5u, nullptr) != MoResult::NullArgument) ++fails;
  if (motzkin_unrank(5u, 0xFFFFFFFFFFFFFFFFull, nullptr) != MoResult::NullArgument) ++fails;
  if (motzkin_rank(0x92u, 5u, nullptr) != MoResult::NullArgument) ++fails;
  // bad mask before everything after it
  if (pr.rank(0xFFFFFFFFFFFFFFFFull, 32u, v) != MoResult::BadMask) ++fails;
  if (pr.rank(0xAAAAAAAAAAAAAAAAull, 32u, v) != MoResult::BadMask) ++fails;  // all D
  if (pr.rank(0x5555555555555555ull, 31u, v) != MoResult::BadMask) ++fails;  // bits above 2n
  if (pr.rank(0x92u, 4u, v) != MoResult::BadMask) ++fails;                   // a valid 5-word read as n = 4 has a high bit
  if (pr.rank(0x92u, 6u, v) != MoResult::BadMask) ++fails;                   // the word 0x92 padded on the left with U is not balanced
  if (pr.next(0x92u, 4u, v) != MoResult::BadMask) ++fails;
  if (pr.next(1u, 0u, v) != MoResult::BadMask) ++fails;  // n = 0: only mask 0 is valid
  if (pr.rank(1u, 0u, v) != MoResult::BadMask) ++fails;
  if (pr.rank(0u, 0u, v) != MoResult::Ok || v != 0u) ++fails;
  // rank too large: M_n and above, only after n and null are fine
  for (u32 n = 0u; n <= 32u; ++n) {
    if (pr.unrank(n, kM[n], v) != MoResult::RankTooLarge) ++fails;
    if (pr.unrank(n, kM[n] + 1u, v) != MoResult::RankTooLarge) ++fails;
    if (pr.unrank(n, 0xFFFFFFFFFFFFFFFFull, v) != MoResult::RankTooLarge) ++fails;
    if (pr.unrank(n, kM[n] - 1u, v) != MoResult::Ok) ++fails;
  }
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
}

TEST_CASE("motzkin G4 every word for n = 0..16 in lexicographic order", "[motzkin]") {
  Probe pr;
  u64 digest = kFnv0;
  u64 total = 0u;
  u64 fails = 0u;
  for (u32 n = 0u; n <= 16u; ++n) {
    u64 index = 0u;
    u64 prev = 0u;
    bool have_prev = false;
    int ch[17];
    u32 h[18];
    u32 pos = 0u;
    h[0] = 0u;
    ch[0] = -1;
    bool done = false;
    while (!done) {
      u64 word = 0u;
      bool emit = false;
      if (n == 0u) {
        emit = true;
        done = true;
      } else {
        ch[pos] += 1;
        if (ch[pos] > 2) {
          if (pos == 0u) {
            done = true;
          } else {
            --pos;
          }
          continue;
        }
        const int nh = static_cast<int>(h[pos]) + (ch[pos] == 0 ? 1 : (ch[pos] == 2 ? -1 : 0));
        if (nh < 0 || static_cast<u32>(nh) > n - pos - 1u) continue;
        h[pos + 1u] = static_cast<u32>(nh);
        if (pos + 1u == n) {
          for (u32 i = 0u; i < n; ++i) word = (word << 2u) | static_cast<u64>(ch[i]);
          emit = true;
        } else {
          ++pos;
          ch[pos] = -1;
        }
      }
      if (!emit) continue;
      u64 v = 0u;
      ++total;
      digest = fold(digest, word);
      if (pr.unrank(n, index, v) != MoResult::Ok || v != word) ++fails;
      if (pr.rank(word, n, v) != MoResult::Ok || v != index) ++fails;
      if (have_prev) {
        if (!(prev < word)) ++fails;
        if (pr.next(prev, n, v) != MoResult::Ok || v != word) ++fails;
      }
      prev = word;
      have_prev = true;
      ++index;
    }
    u64 v = 0u;
    if (index != kM[n]) ++fails;
    if (pr.next(prev, n, v) != MoResult::NoNext) ++fails;
  }
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
  CHECK(total == kTotalG4);
  CHECK(digest == kDigestG4);
}

TEST_CASE("motzkin G5 every 2n-bit mask for n = 0..10", "[motzkin]") {
  Probe pr;
  u64 digest = kFnv0;
  u64 total = 0u;
  u64 nvalid = 0u;
  u64 fails = 0u;
  for (u32 n = 0u; n <= 10u; ++n) {
    u64 index = 0u;
    u64 prev = 0u;
    bool have_prev = false;
    const u64 top = 1ull << (2u * n);
    for (u64 m = 0u; m < top; ++m) {
      u64 rv = 0u;
      u64 nv = 0u;
      ++total;
      const bool ok = valid_oracle(m, n);
      const MoResult rc = pr.rank(m, n, rv);
      const MoResult nc = pr.next(m, n, nv);
      if (ok) {
        ++nvalid;
        if (rc != MoResult::Ok || rv != index) ++fails;
        if (nc != (rv == kM[n] - 1u ? MoResult::NoNext : MoResult::Ok)) ++fails;
        u64 uv = 0u;
        if (pr.unrank(n, index, uv) != MoResult::Ok || uv != m) ++fails;
        if (have_prev) {
          u64 pv = 0u;
          if (pr.next(prev, n, pv) != MoResult::Ok || pv != m) ++fails;
        }
        prev = m;
        have_prev = true;
        ++index;
        digest = fold(digest, rv | (static_cast<u64>(rc) << 32u) | (static_cast<u64>(nc) << 36u));
      } else {
        if (rc != MoResult::BadMask || nc != MoResult::BadMask) ++fails;
        digest = fold(digest, (static_cast<u64>(rc) << 32u) | (static_cast<u64>(nc) << 36u));
      }
    }
    if (index != kM[n]) ++fails;
  }
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
  CHECK(total == kTotalG5);
  CHECK(nvalid == kValidG5);
  CHECK(digest == kDigestG5);
}

TEST_CASE("motzkin G6 and G7 sampled ranks (20000 per n) and next walks for n = 17..32", "[motzkin]") {
  Probe pr;
  u64 digest = kFnv0;
  u64 wdigest = kFnv0;
  u64 total = 0u;
  u64 wtotal = 0u;
  u64 fails = 0u;
  for (u32 n = 17u; n <= 32u; ++n) {
    const u64 m = kM[n];
    std::vector<u64> fixed;
    const u64 base[8] = {0u, 1u, 2u, 3u, m - 4u, m - 3u, m - 2u, m - 1u};
    for (u64 k : base) fixed.push_back(k);
    for (u64 p = 1u; p < m; p *= 10u) {
      fixed.push_back(p - 1u);
      fixed.push_back(p);
      if (p + 1u < m) fixed.push_back(p + 1u);
    }
    std::sort(fixed.begin(), fixed.end());
    fixed.erase(std::unique(fixed.begin(), fixed.end()), fixed.end());
    std::vector<u64> ranks = fixed;
    for (u64 i = 0u; i < 20000u; ++i) ranks.push_back(sm(0x2000000ull * n + i) % m);
    const std::size_t first_seeded = fixed.size();
    for (std::size_t idx = 0u; idx < ranks.size(); ++idx) {
      const u64 k = ranks[idx];
      u64 mask = 0u;
      u64 v = 0u;
      ++total;
      if (pr.unrank(n, k, mask) != MoResult::Ok) {
        ++fails;
        continue;
      }
      digest = fold(fold(fold(digest, n), k), mask);
      if (!valid_oracle(mask, n)) ++fails;
      if (pr.rank(mask, n, v) != MoResult::Ok || v != k) ++fails;
      u64 nx = 0u;
      if (k == m - 1u) {
        if (pr.next(mask, n, nx) != MoResult::NoNext) ++fails;
      } else {
        u64 want = 0u;
        if (pr.next(mask, n, nx) != MoResult::Ok) ++fails;
        if (pr.unrank(n, k + 1u, want) != MoResult::Ok || want != nx) ++fails;
        if (!(mask < nx)) ++fails;
        if (!valid_oracle(nx, n)) ++fails;
      }
      if (idx >= first_seeded && idx < first_seeded + 100u) {  // 40 steps of next from this word
        u64 cur = mask;
        for (u64 j = 1u; j <= 40u && k + j <= m - 1u; ++j) {
          u64 nn = 0u;
          if (pr.next(cur, n, nn) != MoResult::Ok) {
            ++fails;
            break;
          }
          ++wtotal;
          wdigest = fold(wdigest, nn);
          cur = nn;
        }
      }
    }
  }
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
  CHECK(total == kTotalG6);
  CHECK(digest == kDigestG6);
  CHECK(wtotal == kTotalG7);
  CHECK(wdigest == kDigestG7);
}

namespace {
// G8: edited and random masks. One class and one n at a time; the masks are generated as docs/motzkin.md and tools/motzkin_ref.py describe.
struct ClassRun {
  Probe pr;
  u64 digest = kFnv0;
  u64 fails = 0u;
  u64 att_total = 0u;
  u64 val_total = 0u;
  u64 dis_total = 0u;
  std::vector<u64> invalid;
  u32 att = 0u;
  u32 val = 0u;
  void add(u64 m, u32 n) {
    digest = fold(digest, m);
    ++att;
    u64 v = 0u;
    u64 w = 0u;
    if (valid_oracle(m, n)) {  // an edit that stays valid is checked as a valid word
      ++val;
      u64 back = 0u;
      if (pr.rank(m, n, v) != MoResult::Ok || pr.unrank(n, v, back) != MoResult::Ok || back != m) ++fails;
      const MoResult nc = pr.next(m, n, w);
      if (nc != (v == kM[n] - 1u ? MoResult::NoNext : MoResult::Ok)) ++fails;
    } else {
      if (pr.rank(m, n, v) != MoResult::BadMask || pr.next(m, n, w) != MoResult::BadMask) ++fails;
      invalid.push_back(m);
    }
  }
  void finish_n(u32 cls, u32 n) {
    std::sort(invalid.begin(), invalid.end());
    invalid.erase(std::unique(invalid.begin(), invalid.end()), invalid.end());
    if (att != kAtt[cls][n] || val != kVal[cls][n] || invalid.size() != kDis[cls][n]) ++fails;
    att_total += att;
    val_total += val;
    dis_total += invalid.size();
    invalid.clear();
    att = 0u;
    val = 0u;
  }
};

u64 word_of(Probe& pr, u32 n, u64 base, u64 i, u64& fails) {  // the word of length n with rank sm(base + i) % M_n
  u64 v = 0u;
  if (pr.unrank(n, sm(base + i) % kM[n], v) != MoResult::Ok) ++fails;
  return v;
}

void gen(ClassRun& cr, u32 cls, u32 n) {
  const u64 nw = 2000u;
  if (cls == kFlip || cls == kPair || cls == kHigh) {
    for (u64 i = 0u; i < nw; ++i) {
      const u64 m = word_of(cr.pr, n, 0x1000000ull * n, i, cr.fails);
      if (cls == kFlip) {
        for (u32 b = 0u; b < 2u * n; ++b) cr.add(m ^ (1ull << b), n);
      } else if (cls == kPair) {
        for (u32 p = 0u; p < n; ++p) cr.add(m | (3ull << (2u * p)), n);
      } else if (n <= 31u) {
        const u32 sh = 2u * n;
        cr.add(m | (1ull << sh), n);
        cr.add(m | (1ull << 63u), n);
        cr.add(m | (1ull << (sh + sm(77u + i) % (64u - sh))), n);
        cr.add(m | ((1u + sm(88u + i) % ((1ull << (64u - sh)) - 1u)) << sh), n);
      }
    }
  } else if (cls == kNegp) {
    for (u64 i = 0u; i < nw; ++i) cr.add(reverse_word(word_of(cr.pr, n, 0x3000000ull * n, i, cr.fails), n), n);
    if (n >= 2u) {
      for (u64 i = 0u; i < nw; ++i) {
        const u64 w = word_of(cr.pr, n - 2u, 0x5000000ull * n, i, cr.fails);
        cr.add((2ull << (2u * (n - 1u))) | (w << 2u), n);
      }
    }
  } else if (cls == kFh1) {
    for (u64 i = 0u; i < nw; ++i) {
      const u64 w = word_of(cr.pr, n - 1u, 0x7000000ull * n, i, cr.fails);
      for (u32 p = 0u; p < n; ++p) cr.add(insert_u(w, n - 1u, p), n);
    }
  } else if (cls == kFh2) {
    if (n >= 2u) {
      for (u64 i = 0u; i < nw; ++i) {
        const u64 w = word_of(cr.pr, n - 2u, 0x9000000ull * n, i, cr.fails);
        for (u32 p = 0u; p + 1u < n; ++p) {
          const u64 t = insert_u(w, n - 2u, p);
          const u32 q = static_cast<u32>(sm(1234u + i * 64u + p) % n);
          cr.add(insert_u(t, n - 1u, q), n);
        }
      }
    }
  } else {
    for (u64 i = 0u; i < 200000u; ++i) cr.add(sm(0x5000000000ull + n * 1000000ull + i), n);
  }
}

void run_class(u32 cls) {
  ClassRun cr;
  for (u32 n = 1u; n <= 32u; ++n) {
    gen(cr, cls, n);
    cr.finish_n(cls, n);
  }
  u64 att = 0u;
  u64 val = 0u;
  u64 dis = 0u;
  bool floor_ok = true;  // every n from 11 to 32 reaches 100 distinct invalid masks in every class that exists there
  for (u32 n = 1u; n <= 32u; ++n) {
    att += kAtt[cls][n];
    val += kVal[cls][n];
    dis += kDis[cls][n];
    if (n >= 11u && !(cls == kHigh && n == 32u) && kDis[cls][n] < 100u) floor_ok = false;
  }
  INFO(kClassName[cls]);
  CHECK(cr.fails == 0u);
  CHECK(cr.pr.bad == 0u);
  CHECK(cr.att_total == att);
  CHECK(cr.val_total == val);
  CHECK(cr.dis_total == dis);
  CHECK(floor_ok);
  CHECK(cr.digest == kClassDigest[cls]);
}
}  // namespace

TEST_CASE("motzkin G8a single bit flips", "[motzkin]") { run_class(kFlip); }
TEST_CASE("motzkin G8b pair 0b11 set", "[motzkin]") { run_class(kPair); }
TEST_CASE("motzkin G8c bits at or above 2n", "[motzkin]") { run_class(kHigh); }
TEST_CASE("motzkin G8d negative prefix (reversed words, D first)", "[motzkin]") { run_class(kNegp); }
TEST_CASE("motzkin G8e final height 1", "[motzkin]") { run_class(kFh1); }
TEST_CASE("motzkin G8f final height 2", "[motzkin]") { run_class(kFh2); }
TEST_CASE("motzkin G8g random 64-bit masks", "[motzkin]") { run_class(kRand); }

TEST_CASE("motzkin G9b order invariants over seeded ranks", "[motzkin]") {
  Probe pr;
  u64 fails = 0u;
  for (u32 n = 0u; n <= 32u; ++n) {
    const u64 m = kM[n];
    u64 prev = 0u;
    for (u64 i = 0u; i < 3000u; ++i) {
      const u64 k = (m - 1u > 0u) ? sm(0x6000000ull * (n + 1u) + i) % (m - 1u) : 0u;
      u64 a = 0u;
      u64 b = 0u;
      u64 back = 0u;
      u64 nx = 0u;
      if (m == 1u) {
        if (pr.unrank(n, 0u, a) != MoResult::Ok || pr.next(a, n, nx) != MoResult::NoNext) ++fails;
        continue;
      }
      if (pr.unrank(n, k, a) != MoResult::Ok || pr.unrank(n, k + 1u, b) != MoResult::Ok) ++fails;
      if (!(a < b)) ++fails;
      if (pr.rank(a, n, back) != MoResult::Ok || back != k) ++fails;
      if (pr.rank(b, n, back) != MoResult::Ok || back != k + 1u) ++fails;
      if (pr.next(a, n, nx) != MoResult::Ok || nx != b) ++fails;
      prev = a;
    }
    (void)prev;
  }
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
}

namespace {
// Smallest and largest completion of a prefix (oracles built by the plain feasibility rule, not by the library): a character is allowed when the height stays
// between 0 and the number of characters still to place.
bool extend(u64* mask, u32 n, u32 pos, u32* h, bool largest) {  // fills characters pos..n-1
  for (u32 i = pos; i < n; ++i) {
    const u32 left = n - i - 1u;
    const u32 order_small[3] = {0u, 1u, 2u};
    const u32 order_large[3] = {2u, 1u, 0u};
    bool placed = false;
    for (u32 t = 0u; t < 3u && !placed; ++t) {
      const u32 c = largest ? order_large[t] : order_small[t];
      const int nh = static_cast<int>(*h) + (c == 0u ? 1 : (c == 2u ? -1 : 0));
      if (nh < 0 || static_cast<u32>(nh) > left) continue;
      *h = static_cast<u32>(nh);
      *mask = (*mask << 2u) | c;
      placed = true;
    }
    if (!placed) return false;
  }
  return *h == 0u;
}
}  // namespace

TEST_CASE("motzkin G7b last word of each prefix and its next, every n = 1..32", "[motzkin]") {
  Probe pr;
  u64 fails = 0u;
  u64 checked = 0u;
  for (u32 n = 1u; n <= 32u; ++n) {
    // prefixes of length 1 to 3 (as many as fit in n)
    for (u32 len = 1u; len <= 3u && len <= n; ++len) {
      u32 total = 1u;
      for (u32 t = 0u; t < len; ++t) total *= 3u;
      for (u32 code = 0u; code < total; ++code) {
        u64 pre = 0u;
        u32 h = 0u;
        bool ok = true;
        u32 c = code;
        u32 digits[3] = {0u, 0u, 0u};
        for (u32 t = 0u; t < len; ++t) {
          digits[len - 1u - t] = c % 3u;
          c /= 3u;
        }
        for (u32 t = 0u; t < len && ok; ++t) {
          const int nh = static_cast<int>(h) + (digits[t] == 0u ? 1 : (digits[t] == 2u ? -1 : 0));
          if (nh < 0 || static_cast<u32>(nh) > n - t - 1u) ok = false;
          else h = static_cast<u32>(nh);
          pre = (pre << 2u) | digits[t];
        }
        if (!ok) continue;
        u64 last = pre;
        u32 hl = h;
        if (!extend(&last, n, len, &hl, true)) {
          ++fails;
          continue;
        }
        ++checked;
        u64 r = 0u;
        u64 nx = 0u;
        u64 want = 0u;
        if (pr.rank(last, n, r) != MoResult::Ok) ++fails;
        const MoResult nc = pr.next(last, n, nx);
        if (r == kM[n] - 1u) {
          if (nc != MoResult::NoNext) ++fails;
        } else {
          if (nc != MoResult::Ok || pr.unrank(n, r + 1u, want) != MoResult::Ok || want != nx) ++fails;
          if (!valid_oracle(nx, n) || !(last < nx)) ++fails;
          u64 r2 = 0u;
          if (pr.rank(nx, n, r2) != MoResult::Ok || r2 != r + 1u) ++fails;
        }
      }
    }
    // the last word that starts with U has the first word that starts with F as its next (n >= 2; n = 1 has only F)
    if (n >= 2u) {
      u64 lastu = 0u;
      u32 hu = 1u;
      lastu = 0u;  // the first character U (0b00)
      u64 firstf = 1u;
      u32 hf = 0u;
      u64 nx = 0u;
      if (!extend(&lastu, n, 1u, &hu, true) || !extend(&firstf, n, 1u, &hf, false)) ++fails;
      if (pr.next(lastu, n, nx) != MoResult::Ok || nx != firstf) ++fails;
    }
  }
  u64 v = 0u;
  // n = 32: U, D, then thirty F is the last word that starts with U (rank 9073807670315); its next starts with F
  const u64 udf = (2ull << 60u) | 0x0555555555555555ull;  // U (00), D (10), then thirty F (01)
  if (pr.rank(udf, 32u, v) != MoResult::Ok || v != 9073807670315ull) ++fails;
  if (pr.next(udf, 32u, v) != MoResult::Ok) ++fails;
  u64 want = 0u;
  if (pr.unrank(32u, 9073807670316ull, want) != MoResult::Ok || want != v || (v >> 62u) != 1u) ++fails;
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
  CHECK(checked > 0u);
}

TEST_CASE("motzkin G9 n = 32 first and last 100000 words as next chains", "[motzkin]") {
  Probe pr;
  u64 fails = 0u;
  u64 digests[2] = {kFnv0, kFnv0};
  for (u32 part = 0u; part < 2u; ++part) {
    const u64 start = part == 0u ? 0u : kM[32] - 100000u;
    u64 mask = 0u;
    if (pr.unrank(32u, start, mask) != MoResult::Ok) ++fails;
    u64 prev_rank = 0u;
    for (u64 i = 0u; i < 100000u; ++i) {
      u64 r = 0u;
      digests[part] = fold(digests[part], mask);
      if (pr.rank(mask, 32u, r) != MoResult::Ok || r != start + i) ++fails;
      if (i != 0u && !(r > prev_rank)) ++fails;
      prev_rank = r;
      u64 nx = 0u;
      const MoResult nc = pr.next(mask, 32u, nx);
      if (start + i == kM[32] - 1u) {
        if (nc != MoResult::NoNext) ++fails;
        break;
      }
      if (nc != MoResult::Ok || !(mask < nx)) {
        ++fails;
        break;
      }
      mask = nx;
    }
  }
  CHECK(fails == 0u);
  CHECK(pr.bad == 0u);
  CHECK(digests[0] == kDigestG9First);
  CHECK(digests[1] == kDigestG9Last);
}
