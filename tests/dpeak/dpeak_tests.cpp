// Tests for core/dpeak (Narayana Dyck word ranking). Evidence label: unit tests only (local sanitizer runs are reported separately from CI; see docs/dpeak.md).
// Oracles in this file do not use the library: the Narayana closed form for the counts, a plain prefix scan for validity, a depth-first enumeration pruned with a reachable-peak-set table
// (extents U and B), an increment over all masks (extent U), and the carry description for the successor (extent E). The goldens (FNV-style digests over whole 64-bit values, tallies)
// come from tools/dpeak_ref.py, which counts runs (u^a d^b blocks) instead of characters with a last-character flag. The reachable-peak-set table in this file and the library table
// share the idea of a character DP over (remaining characters, height, last character), so the independent evidence is the reference digests and the closed form.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "dpeak.h"
using namespace lumora::dpeak;
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kFnv0 = 0xcbf29ce484222325ULL;
constexpr u64 kFnvP = 0x100000001b3ULL;
constexpr u64 kSent = 0xA5A5A5A55A5A5A5AULL;
constexpr u64 kMax64 = 0xFFFFFFFFFFFFFFFFULL;
constexpr u64 kC4020 = 137846528820ULL;       // C(40, 20): bound of every table entry
constexpr u64 kCat20 = 6564120420ULL;         // C_20: the largest filled entry (cell (40, 0), peaks not restricted)
constexpr u32 kLimU = 9u;                     // extent U: n up to this, k 0..20, every mask below 2^(2n + 1)
constexpr u64 kLimB = 300000u;                // extent B: n above kLimU and 1 <= count <= kLimB
// Policy constants of extent B (the peak-free walk visits every word; the library is called on the subsets below).
constexpr u64 kNextAllMax = 10000u;           // next on every word of a pair whose count is at most this
constexpr u64 kNextStride = 32u;              // above that: next on every 32nd word, and on every word whose carry is in the top 8 characters
constexpr u64 kRtStride = 64u;                // rank/unrank round trips at index 0, count - 1 and every 64th index
constexpr u32 kNC = 16u;                      // extent C: ranks per pair (4 anchors + 12 draws)
constexpr u32 kDChunks = 20u;                 // extent D: chunks of 1000 ranks per pair, 20 = 20,000 ranks per pair
struct WalkGold { u32 nlo, nhi; u64 digest, words; u32 pairs; };
struct EGold { u64 cases, nonext, cls[4], anyMore, anyFew, both, gaps, top8, second; };
struct DGold { u32 n, k; u64 rej; u64 chunk[20]; };
constexpr u64 kCountDigest = 0x239f8815561fdc6cULL;
constexpr u32 kPositive = 211, kZero = 230, kDistinct = 90, kOnes = 40;
constexpr u64 kUDigest = 0xa076f7580549c5c7ULL;
constexpr u64 kUHigh = 7340025, kUNeg = 5949888, kUFin = 1244859, kUWrong = 138360, kUValid = 6918, kUWords = 6918;
constexpr u64 kCDigest = 0x1e12cd4d061eeb36ULL;
constexpr u32 kCPairs = 59, kCRanks = 944, kCRej = 0;
constexpr u64 kBNextChecked = 227959, kBNextUnchecked = 3394347, kBRoundTrips = 56822, kBTop8Extra = 2027;
const WalkGold kWalk[5] = {
  {10, 12, 0x3cf79475e534393dULL, 283594, 33},
  {13, 13, 0x0bbc8119c0e03dd5ULL, 742900, 13},
  {14, 15, 0x80f290f5ff1b8582ULL, 979192, 20},
  {16, 18, 0x4a37c85066aa6e80ULL, 629216, 24},
  {19, 20, 0xb41f5089c9dd0af9ULL, 987510, 16},
};
const EGold kEB[5] = {
  // 10,12
  {283561, 33, {203147, 0, 0, 80414}, 0, 80414, 0, 0, 1263, 27},
  // 13,13
  {742887, 13, {534887, 0, 0, 208000}, 0, 208000, 0, 0, 559, 11},
  // 14,15
  {979172, 20, {673244, 0, 0, 305928}, 0, 305928, 0, 0, 710, 16},
  // 16,18
  {629192, 24, {402530, 0, 0, 226662}, 0, 226662, 0, 0, 678, 18},
  // 19,20
  {987494, 16, {619146, 0, 0, 368348}, 0, 368348, 0, 0, 452, 12},
};
const EGold kEU = {6872, 46, {4853, 0, 0, 2019}, 0, 2019, 0, 0, 776, 28};
const DGold kD[12] = {
  {20, 10, 0, {0xb5392172af392bafULL, 0x795045533f6cbc59ULL, 0x989f88ca3484a4a7ULL, 0x80d8ccbfa65c3e79ULL, 0x9f63d5d236cb219dULL, 0xc39f2e21d5d01128ULL, 0x029b9a4d789bdff7ULL, 0x49c4d3ce193f1846ULL, 0x7f0dc439f4cdd172ULL, 0xcffde48800efdf1bULL, 0x40ac979e63c9b0dfULL, 0xa7c55d4abd88a192ULL, 0x980c5e8893dcf51fULL, 0x9bb69036a261b59bULL, 0x76dc2fc64539d81fULL, 0x718048ccd3738c35ULL, 0xe92a96858f2f53f6ULL, 0x394b71f65a1fd92bULL, 0xec62268ec77706d3ULL, 0x3904630068eb5ce9ULL}},
  {20, 11, 0, {0xded5b62955a5c3b2ULL, 0xcb85404715b07419ULL, 0xb4d7754525b0bc50ULL, 0x506b198687edd345ULL, 0xadc056db18b3fb4aULL, 0x1f6d22a5e20d685dULL, 0xe3ee3c62338bf05fULL, 0x20e347c9c030f210ULL, 0x3e71e782894b473bULL, 0xafa48c5bdeaf271bULL, 0x656f93c34e88d025ULL, 0x7a400f5bff4d113bULL, 0xf8c7f3860d18db63ULL, 0xcacbeb384a79ec5cULL, 0x9781bf26a73d1bd2ULL, 0x3660d98499d939f6ULL, 0xe9692e5eec95df63ULL, 0xe2463145113ef4dcULL, 0xadddd67a1922143bULL, 0xbd3f6da3eb9bf618ULL}},
  {20, 9, 0, {0x1256042257bf29d6ULL, 0x78434c366121365fULL, 0xaa4adb925b63a1a6ULL, 0x771e32be8f30bc02ULL, 0x9e9dc1c71abf4588ULL, 0xa3da515f95344c00ULL, 0x1fb5bc0c6e9416e0ULL, 0xe98526db6b3b21b8ULL, 0xd67c3719a1416191ULL, 0x6c28575eff176b08ULL, 0x6938cc514191f045ULL, 0x793cc3e7359aa2dfULL, 0x11c113bad061939cULL, 0x010911a2b1b4ddcaULL, 0x603bdae368e73533ULL, 0xac104c20d87f2c04ULL, 0x69004c39302e801eULL, 0x07d60fdb74806cd6ULL, 0xd75453c1b414e4aaULL, 0x6215c07ba11705b1ULL}},
  {20, 12, 0, {0x299b4d54ef62d585ULL, 0x7cdd0fec0af233cfULL, 0x4f3e23174c10f197ULL, 0xefb069bd440214d5ULL, 0xc14206741d6c36a9ULL, 0xad16bdd1b7cab372ULL, 0xffd9c35da28f1420ULL, 0xaa74dc89ea1037a6ULL, 0x228bc5006d47f355ULL, 0x42f66d9fea798877ULL, 0x8ab8e4e36f43207cULL, 0x27fe182575505876ULL, 0x65f23adb7afa47e4ULL, 0x384d66218b6d194eULL, 0x19f50d6743d7061bULL, 0x3a3e1d2e2d6f8c6dULL, 0x320287b15a223e19ULL, 0x3acfdbdc531faf29ULL, 0x599b2e37018268edULL, 0x186a7b894cc1ec60ULL}},
  {20, 8, 0, {0xcfbd55e6c96ac879ULL, 0x755ec2c6cc47446bULL, 0x2f03e1d1457d019bULL, 0x66290ee08393bf10ULL, 0xf71e90cc19f93c78ULL, 0xabc7eef4682d3341ULL, 0x8e81c2d982008a16ULL, 0x7e9203f9041049d8ULL, 0xc6f321d0b72b3a0fULL, 0x194f96b7699caa23ULL, 0xc7b796bf602b695aULL, 0xe3da41cbb0473e37ULL, 0x0bea0c3e773136bfULL, 0xfd3f790a0b244d19ULL, 0xae750303299a8e06ULL, 0x1ca84bd9bfeaed0fULL, 0x5f0e288b4e2e6cf1ULL, 0x88b02142fae022a8ULL, 0xdf14c0db7621ca82ULL, 0x967e31916e9f27b5ULL}},
  {20, 13, 1, {0x6a80efbb0d495a82ULL, 0x623a1f72e6efce05ULL, 0x1944b17874212280ULL, 0x2ca4b400ef12c503ULL, 0x53fff87cf68dc9b3ULL, 0xc347bb24639b818bULL, 0x4df51c7b8677084aULL, 0x3d7c3d7a63bc4630ULL, 0x99410eace115b560ULL, 0xb70f4e5e44330027ULL, 0xc54b1a1f57622ff3ULL, 0x5fe201bd24b7b963ULL, 0xdd742d1860df18cdULL, 0xd8ebb4b1ce6031d8ULL, 0xb6e9dea98aee98eaULL, 0xabec26cce8c52262ULL, 0x5b67c10edd269220ULL, 0x0ad821054b19ef76ULL, 0xa0fcb6169d3868acULL, 0xc6eed0a65f9ef8b4ULL}},
  {19, 10, 1, {0x47a7367e6ab5931fULL, 0xbd9f5e5e5100596cULL, 0xd24abf42416dab2bULL, 0x52794270bc8e1aa0ULL, 0x4dcc996b3578f921ULL, 0xf913b666d6b74efcULL, 0x78a6741fb04315dbULL, 0xc5da57ffad6d0dfcULL, 0xd6e23298f59ddd79ULL, 0x10140d32ac24ab6cULL, 0x991c30153873e7a2ULL, 0x779816b49717d829ULL, 0x55af62389381ab81ULL, 0x982e9cf11e3ee892ULL, 0x7b08d6fb46321787ULL, 0x201b6cef00451d0dULL, 0x02ff0bcf77bddfb4ULL, 0x9b63f3ac744404c7ULL, 0x838c4a2105e7b13bULL, 0x9521a0a4c040738eULL}},
  {19, 9, 1, {0x18929c56786b85a2ULL, 0x02bd99f9e8794846ULL, 0x2b15e9a58c59f6abULL, 0x890cdd61c29e626bULL, 0x8bd53bcf3a8af5f9ULL, 0xf3882083ce465bb1ULL, 0xf4b1ab5edc8f7d7cULL, 0xb09b137cd1d96bf3ULL, 0xa988fdb52ecf422dULL, 0xe6a285a19a7d109bULL, 0x86ddc0fcb58178f6ULL, 0x883f294f0a155113ULL, 0x68275e60cd10466dULL, 0x153c96bbbb25ffe5ULL, 0x76e4e86e31e80300ULL, 0x875195de500dd03fULL, 0x6ad82840c5e8d6e2ULL, 0x3410124ff4ecba82ULL, 0xe340a49527f1cee6ULL, 0x11090f762c6e61b1ULL}},
  {19, 11, 1, {0xdbaa876fab893c85ULL, 0x1764c44ceb130b18ULL, 0xe29cee285426b5a6ULL, 0x07dd384a0d30ebe7ULL, 0x04584f6a44176c6dULL, 0x701e2c342868965aULL, 0xa8b118b42d00f1b9ULL, 0x8d0a9a38aafabc44ULL, 0x07952021c56592bdULL, 0x1c2d94b019ddd9c3ULL, 0x90887d5b547516a0ULL, 0x8d5a515e6b798851ULL, 0x5a14159e242234b0ULL, 0x270adabc7eea8a22ULL, 0xff406e6c5d55f08cULL, 0x8baa43aba76100e6ULL, 0xb05db3aad30a4ca4ULL, 0x21f365790a727262ULL, 0x28240c7c08f77e1cULL, 0x141bddca8186ebb5ULL}},
  {19, 8, 1, {0xd1c2f0bf8397ef66ULL, 0xfdea3f760297c6fcULL, 0xfaa3f67c828d8e8aULL, 0xc13a444014d31364ULL, 0xe7d92529e8fb8648ULL, 0x31b7514e4906a521ULL, 0x1276b57665ecd4b5ULL, 0x69be7715cbdacc50ULL, 0x4383084eb1ef3334ULL, 0xb0ec47042666c6ffULL, 0x9d1d8caa78928464ULL, 0x291ca093ff4e7ee0ULL, 0x3e48fbb397b0532aULL, 0x6c06c029e05a89a9ULL, 0xbce89c90ff29b3e2ULL, 0xc3cdb8facc455f6dULL, 0xfd713c0f888136d8ULL, 0x7694ce4a188f540eULL, 0x9610f806891661c0ULL, 0x4a15f2e74db2fb00ULL}},
  {19, 12, 0, {0x233b3641ce233901ULL, 0x9ee689f1fe08438dULL, 0x390a3fe21fd2568aULL, 0xf1c95e535b42e02dULL, 0x2535a74e56f922c3ULL, 0x601608e9126f8722ULL, 0x0ba9f2c9aaea7fe5ULL, 0x9c01c154428c4d80ULL, 0x2f8a210c4e480d80ULL, 0x9b1a977b96b58113ULL, 0xe253da7f9f9704c1ULL, 0x293edb95ec526774ULL, 0x50fa79164c0c5f78ULL, 0x61474f98d8436abaULL, 0x92ac01a033f46591ULL, 0x4cc47d5c3d6930d3ULL, 0x64eb54ef42a8bb97ULL, 0xe5d1576b9493f8e5ULL, 0xb780342ea208ecd0ULL, 0x26a74f70896ef6acULL}},
  {18, 9, 3, {0xe484bd03ca869973ULL, 0x03959801c34c4625ULL, 0x94aebda206f73f96ULL, 0x99505085cbfea365ULL, 0xe5e60cad0dff2e3bULL, 0x0413b4eea95bfe84ULL, 0xa81e2d9a511cc2adULL, 0x55790311b0207159ULL, 0xc7aebffa05c4b5c2ULL, 0x35c3116f4334b40aULL, 0x48ee4d173893bfe2ULL, 0x17a3e48895ccf12eULL, 0xb2ea37f0a699c2a6ULL, 0xde859253fae41597ULL, 0xa4ea0058d04450dbULL, 0x34aef0624168ab9cULL, 0x2aa2f7b586c6dcdaULL, 0xa2d76cfc2ded886dULL, 0xc3f8c0938a6ae0e9ULL, 0xfb4a3e81bae81652ULL}},
};
const u32 kDP[12][2] = {{20, 10}, {20, 11}, {20, 9}, {20, 12}, {20, 8}, {20, 13}, {19, 10}, {19, 9}, {19, 11}, {19, 8}, {19, 12}, {18, 9}};

u64 mix(u64 h, u64 x) { return (h ^ x) * kFnvP; }
u64 xorshift(u64 x) {
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return x;
}
u64 tri_seed(u32 n, u32 k) {
  const u64 s = 0x9E3779B97F4A7C15ULL * (static_cast<u64>(n) * 64u + k + 1u);
  return s == 0u ? 1u : s;
}
u64 seed_c(u32 n, u32 k) { return tri_seed(n, k) ^ 0x1234567ULL; }
u64 seed_d(u32 n, u32 k) { return tri_seed(n, k) ^ 0x7654321ULL; }

u64 binom(u32 a, u32 b) {
  u64 r = 1;
  for (u32 i = 0; i < b; ++i) r = r * (a - i) / (i + 1u);
  return r;
}
// The closed form (header): C(n, k) C(n, k - 1) / n for 1 <= k <= n, the n = 0 rule, 0 elsewhere.
u64 cnt(u32 n, u32 k) {
  if (n == 0u) return k == 0u ? 1u : 0u;
  if (k < 1u || k > n) return 0;
  return binom(n, k) * binom(n, k - 1u) / n;
}

// The reachable peak sets: bit q of s[r][y][f] is set when r more characters from height y (previous character '(' when f = 1) can end at height 0 with exactly q more peaks.
struct Feas {
  u32 s[41][43][2];
  Feas() {
    std::memset(s, 0, sizeof s);
    s[0][0][0] = 1u;
    s[0][0][1] = 1u;
    for (u32 r = 1; r <= 40u; ++r) {
      for (u32 y = 0; y <= 41u; ++y) {
        for (u32 f = 0; f < 2u; ++f) {
          u32 v = s[r - 1u][y + 1u][1];
          if (y >= 1u) v |= s[r - 1u][y - 1u][0] << f;
          s[r][y][f] = v;
        }
      }
    }
  }
};
const Feas& feas() {
  static const Feas f;
  return f;
}
bool has(u32 set, u32 q) { return q < 32u && ((set >> q) & 1u) != 0u; }
u32 lowest(u32 set) {
  u32 q = 0;
  while (((set >> q) & 1u) == 0u) ++q;
  return q;
}
u32 highest(u32 set) {
  u32 q = 31;
  while (((set >> q) & 1u) == 0u) --q;
  return q;
}

// Plain validity: no bit at 2n or above, prefix heights at least 0, final height 0, exactly k peaks ('(' directly followed by ')').
bool ovalid(u64 mask, u32 n, u32 k) {
  if (n > 20u) return false;
  if ((mask >> (2u * n)) != 0u) return false;
  int y = 0;
  u32 peaks = 0;
  bool prev_open = false;
  for (u32 j = 0; j < 2u * n; ++j) {
    const bool close = ((mask >> (2u * n - 1u - j)) & 1u) != 0u;
    if (close) {
      if (y == 0) return false;
      if (prev_open) ++peaks;
      --y;
      prev_open = false;
    } else {
      ++y;
      prev_open = true;
    }
  }
  return y == 0 && peaks == k;
}

// Depth-first enumeration of the valid words of (n, k) in numeric order, pruned with the peak sets. It uses no counts and no library call.
template <class F>
struct Walker {
  const Feas& fe;
  u32 n;
  F& f;
  void go(u32 i, u32 y, u32 q, u32 prev_open, u64 acc) {
    if (i == 2u * n) {
      if (q == 0u) f(acc);
      return;
    }
    const u32 rem = 2u * n - i - 1u;
    if (has(fe.s[rem][y + 1u][1], q)) go(i + 1u, y + 1u, q, 1u, acc << 1);
    if (y >= 1u && q >= prev_open && has(fe.s[rem][y - 1u][0], q - prev_open)) go(i + 1u, y - 1u, q - prev_open, 0u, (acc << 1) | 1u);
  }
};
template <class F>
void walk(u32 n, u32 k, F&& f) {
  Walker<F> w{feas(), n, f};
  w.go(0, 0, k, 0, 0);
}

// The carry description of the successor. Scan the characters from the right; a candidate is a '(' whose prefix height is at least 1. Flipping it to ')' leaves a tail of the
// remaining characters that must hold exactly the missing peaks (k minus the peaks of the prefix, minus one when the flipped character follows a '('). The first candidate whose tail
// can hold them is the carry; the tail is then the smallest word with that many peaks. Classes in precedence order (first match wins): 0 A0 (accepted at the first candidate),
// 1 MIXED (a rejection for too many peaks needed and one for too few before the carry), 2 MORE only (rejections for too many needed only), 3 FEW only (rejections for too few only).
// A rejection with the needed number between the smallest and the largest tail peak counts is a gap (never seen, tallied).
struct Carry {
  bool has;
  u64 next;
  u32 cand;
  u32 cls;
  bool more, few;
  u32 gaps;
};
Carry carry(u64 mask, u32 n, u32 k) {
  const Feas& fe = feas();
  u32 hy[41], hp[41], hf[41];
  {
    u32 y = 0, peaks = 0, f = 0;
    for (u32 j = 0; j < 2u * n; ++j) {
      const u32 i = 2u * n - j;
      hy[i] = y;
      hp[i] = peaks;
      hf[i] = f;
      if (((mask >> (i - 1u)) & 1u) != 0u) {
        if (f == 1u) ++peaks;
        --y;
        f = 0;
      } else {
        ++y;
        f = 1;
      }
    }
  }
  Carry c{false, 0, 0, 0, false, false, 0};
  bool first = true;
  for (u32 i = 1; i <= 2u * n; ++i) {
    if (((mask >> (i - 1u)) & 1u) != 0u || hy[i] < 1u) continue;
    const u32 used = hp[i] + hf[i];
    const u32 set = fe.s[i - 1u][hy[i] - 1u][0];
    if (used <= k && has(set, k - used)) {
      u64 next = (mask >> i) << i;
      next |= u64{1} << (i - 1u);
      u32 y = hy[i] - 1u, q = k - used, f = 0;
      for (u32 rem = i - 1u; rem > 0u; --rem) {
        if (has(fe.s[rem - 1u][y + 1u][1], q)) {
          ++y;
          f = 1;
        } else {
          next |= u64{1} << (rem - 1u);
          q -= f;
          --y;
          f = 0;
        }
      }
      c.has = true;
      c.next = next;
      c.cand = i;
      c.cls = first ? 0u : (c.more && c.few) ? 1u : c.more ? 2u : 3u;
      return c;
    }
    first = false;
    if (used > k || k - used < lowest(set)) {
      c.few = true;
    } else if (k - used > highest(set)) {
      c.more = true;
    } else {
      ++c.gaps;
    }
  }
  return c;
}

bool rank_is(u64 mask, u32 n, u32 k, u64 want) {
  u64 v = kSent;
  return dpeak_rank(mask, n, k, &v) == DpResult::Ok && v == want;
}
bool unrank_is(u32 n, u32 k, u64 rank, u64 want) {
  u64 v = kSent;
  return dpeak_unrank(n, k, rank, &v) == DpResult::Ok && v == want;
}
bool next_is(u64 mask, u32 n, u32 k, u64 want) {
  u64 v = kSent;
  return dpeak_next(mask, n, k, &v) == DpResult::Ok && v == want;
}
bool count_is(u32 n, u32 k, u64 want) {
  u64 v = kSent;
  return dpeak_count(n, k, &v) == DpResult::Ok && v == want;
}
bool rank_fails(u64 mask, u32 n, u32 k, DpResult want) {
  u64 v = kSent;
  return dpeak_rank(mask, n, k, &v) == want && v == kSent;
}
bool unrank_fails(u32 n, u32 k, u64 rank, DpResult want) {
  u64 v = kSent;
  return dpeak_unrank(n, k, rank, &v) == want && v == kSent;
}
bool next_fails(u64 mask, u32 n, u32 k, DpResult want) {
  u64 v = kSent;
  return dpeak_next(mask, n, k, &v) == want && v == kSent;
}
bool count_fails(u32 n, u32 k, DpResult want) {
  u64 v = kSent;
  return dpeak_count(n, k, &v) == want && v == kSent;
}

// The first and the last valid word of a positive pair, by the peak sets (no counts).
u64 first_word(u32 n, u32 k) {
  const Feas& fe = feas();
  u64 acc = 0;
  u32 y = 0, q = k, f = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (has(fe.s[i - 1u][y + 1u][1], q)) {
      ++y;
      f = 1;
      acc <<= 1;
    } else {
      q -= f;
      --y;
      f = 0;
      acc = (acc << 1) | 1u;
    }
  }
  return acc;
}
u64 last_word(u32 n, u32 k) {
  const Feas& fe = feas();
  u64 acc = 0;
  u32 y = 0, q = k, f = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (y >= 1u && q >= f && has(fe.s[i - 1u][y - 1u][0], q - f)) {
      q -= f;
      --y;
      f = 0;
      acc = (acc << 1) | 1u;
    } else {
      ++y;
      f = 1;
      acc <<= 1;
    }
  }
  return acc;
}

// Tallies of the successor cases (extent E), summed over the extents U and B.
struct ETally {
  u64 cases = 0, nonext = 0, cls[4] = {0, 0, 0, 0}, anyMore = 0, anyFew = 0, both = 0, gaps = 0, top8 = 0, second = 0;
  u64 bad = 0;
};
void add_case(ETally* t, const Carry& c, u32 n) {
  ++t->cases;
  ++t->cls[c.cls];
  if (c.more) ++t->anyMore;
  if (c.few) ++t->anyFew;
  if (c.more && c.few) ++t->both;
  t->gaps += c.gaps;
  if (2u * n - c.cand < 8u) ++t->top8;
  if (c.cand == 2u * n - 1u) ++t->second;
}
bool etally_matches(const ETally& t, const EGold& g) {
  return t.bad == 0u && t.cases == g.cases && t.nonext == g.nonext && t.cls[0] == g.cls[0] && t.cls[1] == g.cls[1] && t.cls[2] == g.cls[2] && t.cls[3] == g.cls[3] &&
         t.anyMore == g.anyMore && t.anyFew == g.anyFew && t.both == g.both && t.gaps == g.gaps && t.top8 == g.top8 && t.second == g.second &&
         t.cls[0] + t.cls[1] + t.cls[2] + t.cls[3] == t.cases;
}

// Extent U: every mask below 2^(2n + 1) against every k.
struct UTally {
  u64 high = 0, neg = 0, fin = 0, wrong = 0, valid = 0, bad = 0;
};
UTally g_u;
ETally g_eu;
bool g_u_done[10];
void run_u(u32 nlo, u32 nhi) {
  if (g_u_done[nlo]) return;  // the bookkeeping case runs every group itself, so the result does not depend on the order of the test cases
  g_u_done[nlo] = true;
  for (u32 n = nlo; n <= nhi; ++n) {
    u64 prevv[21];
    bool hasprev[21];
    u64 idxk[21];
    for (u32 k = 0; k <= 20u; ++k) {
      prevv[k] = 0;
      hasprev[k] = false;
      idxk[k] = 0;
    }
    const u64 lim = u64{1} << (2u * n + 1u);
    for (u64 mask = 0; mask < lim; ++mask) {
      u32 kind = 0, peaks = 0;  // 1 high, 2 negative prefix, 3 final height, 4 valid shape
      if ((mask >> (2u * n)) != 0u) {
        kind = 1;
      } else {
        int y = 0;
        bool prev_open = false;
        for (u32 j = 0; j < 2u * n && kind == 0u; ++j) {
          if (((mask >> (2u * n - 1u - j)) & 1u) != 0u) {
            if (y == 0) {
              kind = 2;
            } else {
              if (prev_open) ++peaks;
              --y;
              prev_open = false;
            }
          } else {
            ++y;
            prev_open = true;
          }
        }
        if (kind == 0u) kind = (y == 0) ? 4u : 3u;
      }
      for (u32 k = 0; k <= 20u; ++k) {
        if (kind == 4u && k == peaks) {
          ++g_u.valid;
          const u64 idx = idxk[k]++;
          if (!ovalid(mask, n, k)) ++g_u.bad;
          if (!rank_is(mask, n, k, idx)) ++g_u.bad;
          if (!unrank_is(n, k, idx, mask)) ++g_u.bad;
          if (hasprev[k]) {
            const Carry c = carry(prevv[k], n, k);
            if (!c.has || c.next != mask) {
              ++g_eu.bad;
            } else {
              add_case(&g_eu, c, n);
            }
            if (!next_is(prevv[k], n, k, mask)) ++g_eu.bad;
          }
          prevv[k] = mask;
          hasprev[k] = true;
        } else {
          if (kind == 1u) ++g_u.high;
          else if (kind == 2u) ++g_u.neg;
          else if (kind == 3u) ++g_u.fin;
          else ++g_u.wrong;
          if (ovalid(mask, n, k)) ++g_u.bad;
          if (!rank_fails(mask, n, k, DpResult::BadMask)) ++g_u.bad;
          if (!next_fails(mask, n, k, DpResult::BadMask)) ++g_u.bad;
        }
      }
    }
    for (u32 k = 0; k <= 20u; ++k) {
      if (idxk[k] != cnt(n, k)) ++g_u.bad;
      if (hasprev[k]) {
        if (carry(prevv[k], n, k).has) ++g_eu.bad;
        if (!next_fails(prevv[k], n, k, DpResult::NoNext)) ++g_eu.bad;
        ++g_eu.nonext;
      }
    }
  }
}

// Extent B: the depth-first walk visits every word of every pair; the library is called on the subsets named by the policy constants.
struct BTally {
  u64 words = 0, pairs = 0, digest = kFnv0, nextChecked = 0, nextUnchecked = 0, rtChecked = 0, rtUnchecked = 0;
  ETally e;
};
BTally g_b[5];
u64 g_top8_checked = 0;
bool g_b_done[5];
void run_b(u32 gi) {
  if (g_b_done[gi]) return;
  g_b_done[gi] = true;
  const WalkGold& g = kWalk[gi];
  BTally& t = g_b[gi];
  for (u32 n = g.nlo; n <= g.nhi; ++n) {
    for (u32 k = 0; k <= 20u; ++k) {
      const u64 N = cnt(n, k);
      if (N < 1u || N > kLimB) continue;
      ++t.pairs;
      u64 idx = 0, prev = 0;
      walk(n, k, [&](u64 w) {
        const u64 i = idx++;
        t.digest = mix(mix(mix(t.digest, n), k), w);
        if (i > 0u && w <= prev) ++t.e.bad;
        if (!ovalid(w, n, k)) ++t.e.bad;
        if (i > 0u) {
          const Carry c = carry(prev, n, k);
          if (!c.has || c.next != w) {
            ++t.e.bad;
          } else {
            add_case(&t.e, c, n);
          }
          const bool top8 = c.has && (2u * n - c.cand < 8u);
          if (N <= kNextAllMax || ((i - 1u) % kNextStride) == 0u || top8 || i + 1u == N) {  // i + 1 == N: the last-but-one word is given to next
            if (!next_is(prev, n, k, w)) ++t.e.bad;
            ++t.nextChecked;
            if (top8 && N > kNextAllMax && ((i - 1u) % kNextStride) != 0u && i + 1u != N) ++g_top8_checked;
          } else {
            ++t.nextUnchecked;
          }
        }
        if ((i % kRtStride) == 0u || i == N - 1u || i + 2u == N) {  // index 0, count - 1, every 64th, and count - 2
          if (!rank_is(w, n, k, i)) ++t.e.bad;
          if (!unrank_is(n, k, i, w)) ++t.e.bad;
          ++t.rtChecked;
        } else {
          ++t.rtUnchecked;
        }
        prev = w;
      });
      t.words += idx;
      if (idx != N) ++t.e.bad;
      if (carry(prev, n, k).has) ++t.e.bad;
      if (!next_fails(prev, n, k, DpResult::NoNext)) ++t.e.bad;
      ++t.e.nonext;
    }
  }
}
}  // namespace

TEST_CASE("count: every pair against the closed form and the reference digest; tallies", "[dpeak][A]") {
  u64 dg = kFnv0, pos = 0, zero = 0, ones = 0, bad = 0, mx = 0;
  std::set<u64> distinct;
  u32 zn0 = 0, zk0 = 0, zkn = 0;
  for (u32 n = 0; n <= 20u; ++n) {
    for (u32 k = 0; k <= 20u; ++k) {
      u64 v = kSent;
      if (dpeak_count(n, k, &v) != DpResult::Ok || v != cnt(n, k)) ++bad;
      dg = mix(mix(mix(dg, n), k), v);
      if (v > 0u) {
        ++pos;
        distinct.insert(v);
        if (v == 1u) ++ones;
        mx = std::max(mx, v);
      } else {
        ++zero;
        if (n == 0u) ++zn0;
        else if (k == 0u) ++zk0;
        else if (k > n) ++zkn;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(dg == kCountDigest);
  CHECK(pos == kPositive);
  CHECK(zero == kZero);
  CHECK(distinct.size() == kDistinct);
  CHECK(ones == kOnes);
  CHECK(mx == 1551580888ULL);
  CHECK(zn0 == 20u);   // n = 0, k >= 1
  CHECK(zk0 == 20u);   // k = 0, n >= 1
  CHECK(zkn == 190u);  // k above n, n >= 1
  CHECK(zn0 + zk0 + zkn == zero);
}

TEST_CASE("table bound: every filled entry is at most C(40, 20); the largest is C_20", "[dpeak][A]") {
  // The library entries count paths of at most 40 steps that end at height 0 with a peak constraint, so they are at most the unconstrained counts below, over the cells the
  // library fills (y <= r, y <= 2n - r, y of the parity of r, n <= 20).
  u64 t[41][43];
  std::memset(t, 0, sizeof t);
  t[0][0] = 1;
  u64 mx = 0;
  for (u32 r = 1; r <= 40u; ++r) {
    for (u32 y = 0; y <= 41u; ++y) {
      u64 v = t[r - 1u][y + 1u];
      if (y >= 1u) v += t[r - 1u][y - 1u];
      t[r][y] = v;
      const u32 lim = std::min(r, 40u - r);
      if (y <= lim && ((r - y) % 2u) == 0u) mx = std::max(mx, v);
    }
  }
  CHECK(mx == kCat20);
  CHECK(mx <= kC4020);
  CHECK(binom(40, 20) == kC4020);
  u64 big = 0;
  for (u32 n = 0; n <= 20u; ++n) {
    for (u32 k = 0; k <= 20u; ++k) big = std::max(big, cnt(n, k));
  }
  CHECK(big <= kCat20);
}

TEST_CASE("header examples: count", "[dpeak][A]") {
  CHECK(count_is(0, 0, 1));
  CHECK(count_is(0, 1, 0));
  CHECK(count_is(1, 0, 0));
  CHECK(count_is(1, 1, 1));
  CHECK(count_is(2, 1, 1));
  CHECK(count_is(2, 2, 1));
  CHECK(count_is(3, 1, 1));
  CHECK(count_is(3, 2, 3));
  CHECK(count_is(3, 3, 1));
  CHECK(count_is(4, 2, 6));
  CHECK(count_is(5, 3, 20));
  CHECK(count_is(6, 3, 50));
  CHECK(count_is(8, 4, 490));
  CHECK(count_is(10, 5, 5292));
  CHECK(count_is(12, 6, 60984));
  CHECK(count_is(16, 8, 9202050));
  CHECK(count_is(20, 10, 1551580888ULL));
  CHECK(count_is(20, 0, 0));
  CHECK(count_is(20, 1, 1));
  CHECK(count_is(20, 2, 190));
  CHECK(count_is(20, 19, 190));
  CHECK(count_is(20, 20, 1));
  const u64 n4[6] = {0, 1, 6, 6, 1, 0}, n5[7] = {0, 1, 10, 20, 10, 1, 0}, n6[8] = {0, 1, 15, 50, 50, 15, 1, 0};
  for (u32 k = 0; k < 6u; ++k) CHECK(count_is(4, k, n4[k]));
  for (u32 k = 0; k < 7u; ++k) CHECK(count_is(5, k, n5[k]));
  for (u32 k = 0; k < 8u; ++k) CHECK(count_is(6, k, n6[k]));
  const u64 n3[4] = {0, 1, 3, 1};
  for (u32 k = 0; k < 4u; ++k) CHECK(count_is(3, k, n3[k]));
}

TEST_CASE("header examples: rank, unrank, next, BadMask", "[dpeak][F]") {
  CHECK(rank_is(0xB, 3, 2, 0));
  CHECK(rank_is(0xD, 3, 2, 1));
  CHECK(rank_is(0x13, 3, 2, 2));
  CHECK(rank_is(0x7, 3, 1, 0));
  CHECK(rank_is(0x15, 3, 3, 0));
  CHECK(rank_is(0x1, 1, 1, 0));
  CHECK(rank_is(0x5, 2, 2, 0));
  CHECK(rank_is(0, 0, 0, 0));
  const u64 m42[6] = {0x17, 0x1B, 0x1D, 0x27, 0x33, 0x47};
  for (u32 i = 0; i < 6u; ++i) {
    CHECK(rank_is(m42[i], 4, 2, i));
    CHECK(unrank_is(4, 2, i, m42[i]));
    if (i < 5u) CHECK(next_is(m42[i], 4, 2, m42[i + 1u]));
  }
  CHECK(next_fails(0x47, 4, 2, DpResult::NoNext));
  CHECK(rank_is(0xFFFFF, 20, 1, 0));
  CHECK(rank_is(0x5555555555ULL, 20, 20, 0));
  CHECK(rank_is(0x5555555553ULL, 20, 19, 189));
  CHECK(rank_is(0x400007FFFFULL, 20, 2, 189));
  CHECK(rank_is(0x155557FFULL, 20, 10, 0));
  CHECK(rank_is(0x55554007FFULL, 20, 10, 1551580887ULL));
  CHECK(rank_is(0x28C89B0DF7ULL, 20, 10, 1000000000ULL));
  CHECK(rank_is(0x100F803FFFULL, 20, 3, 10000));
  CHECK(rank_fails(0xB, 3, 1, DpResult::BadMask));
  CHECK(rank_fails(0xB, 3, 3, DpResult::BadMask));
  CHECK(rank_fails(0x15, 3, 2, DpResult::BadMask));
  CHECK(rank_fails(0x7, 3, 2, DpResult::BadMask));
  CHECK(rank_fails(0x1B, 3, 2, DpResult::BadMask));
  CHECK(rank_fails(0x38, 3, 1, DpResult::BadMask));
  CHECK(rank_fails(0x3, 1, 1, DpResult::BadMask));
  CHECK(rank_fails(0x2, 1, 1, DpResult::BadMask));
  CHECK(rank_fails(0x0, 1, 1, DpResult::BadMask));
  CHECK(rank_fails(0x0, 0, 1, DpResult::BadMask));
  CHECK(rank_fails(0x1, 0, 0, DpResult::BadMask));
  CHECK(rank_fails(0xFFFFF, 20, 2, DpResult::BadMask));
  CHECK(rank_fails(0x15555555555ULL, 20, 20, DpResult::BadMask));
  CHECK(rank_fails(kMax64, 20, 20, DpResult::BadMask));
  CHECK(unrank_is(3, 2, 2, 0x13));
  CHECK(unrank_is(8, 4, 100, 0xE5B));
  CHECK(unrank_is(10, 5, 2000, 0x1663D));
  CHECK(unrank_is(12, 6, 10000, 0xA33EB));
  CHECK(unrank_is(16, 8, 1000000, 0x65B12FDULL));
  CHECK(unrank_is(20, 10, 1000000000ULL, 0x28C89B0DF7ULL));
  CHECK(unrank_is(20, 10, 0, 0x155557FFULL));
  CHECK(unrank_is(20, 10, 1551580887ULL, 0x55554007FFULL));
  CHECK(unrank_is(20, 3, 10000, 0x100F803FFFULL));
  CHECK(unrank_is(20, 15, 1000, 0x2AAB5ED55ULL));
  CHECK(unrank_is(20, 1, 0, 0xFFFFF));
  CHECK(unrank_is(20, 20, 0, 0x5555555555ULL));
  CHECK(unrank_is(20, 2, 100, 0x603FFFFULL));
  CHECK(unrank_is(20, 19, 189, 0x5555555553ULL));
  CHECK(unrank_is(0, 0, 0, 0));
  CHECK(unrank_fails(3, 2, 3, DpResult::RankTooLarge));
  CHECK(unrank_fails(1, 0, 0, DpResult::RankTooLarge));
  CHECK(unrank_fails(20, 5, 100000000ULL, DpResult::RankTooLarge));
  CHECK(unrank_fails(20, 0, 0, DpResult::RankTooLarge));
  CHECK(next_is(0x155557FFULL, 20, 10, 0x15555BFFULL));
  CHECK(next_is(0x15555BFFULL, 20, 10, 0x15555DFFULL));
  CHECK(next_is(0x28C89B0DF7ULL, 20, 10, 0x28C89B0DFBULL));
  CHECK(next_fails(0x5555555555ULL, 20, 20, DpResult::NoNext));
  CHECK(next_fails(0xFFFFF, 20, 1, DpResult::NoNext));
  CHECK(next_fails(0, 0, 0, DpResult::NoNext));
}

TEST_CASE("errors: check order, null output, bad arguments, nothing written on failure", "[dpeak][F]") {
  const u32 bads[3] = {21u, 100u, 4294967295u};
  u64 bad = 0;
  for (u32 b = 0; b < 3u; ++b) {
    const u32 v = bads[b];
    if (!count_fails(v, 3, DpResult::BadArgument)) ++bad;
    if (!count_fails(3, v, DpResult::BadArgument)) ++bad;
    if (!count_fails(v, v, DpResult::BadArgument)) ++bad;
    if (!rank_fails(0xB, v, 2, DpResult::BadArgument)) ++bad;
    if (!rank_fails(0xB, 3, v, DpResult::BadArgument)) ++bad;
    if (!rank_fails(kMax64, v, v, DpResult::BadArgument)) ++bad;  // before the mask check
    if (!unrank_fails(v, 2, 0, DpResult::BadArgument)) ++bad;
    if (!unrank_fails(3, v, 0, DpResult::BadArgument)) ++bad;
    if (!unrank_fails(v, v, kMax64, DpResult::BadArgument)) ++bad;
    if (!next_fails(0xB, v, 2, DpResult::BadArgument)) ++bad;
    if (!next_fails(kMax64, 3, v, DpResult::BadArgument)) ++bad;
    // null output: first, before the arguments
    if (dpeak_count(v, v, nullptr) != DpResult::NullArgument) ++bad;
    if (dpeak_rank(kMax64, v, v, nullptr) != DpResult::NullArgument) ++bad;
    if (dpeak_unrank(v, v, kMax64, nullptr) != DpResult::NullArgument) ++bad;
    if (dpeak_next(kMax64, v, v, nullptr) != DpResult::NullArgument) ++bad;
  }
  CHECK(bad == 0u);
  CHECK(dpeak_count(3, 2, nullptr) == DpResult::NullArgument);
  CHECK(dpeak_rank(0xB, 3, 2, nullptr) == DpResult::NullArgument);
  CHECK(dpeak_rank(0x1, 3, 2, nullptr) == DpResult::NullArgument);  // a bad mask too
  CHECK(dpeak_unrank(3, 2, 0, nullptr) == DpResult::NullArgument);
  CHECK(dpeak_unrank(3, 2, 99, nullptr) == DpResult::NullArgument);
  CHECK(dpeak_next(0xB, 3, 2, nullptr) == DpResult::NullArgument);
  CHECK(dpeak_next(0x1, 3, 2, nullptr) == DpResult::NullArgument);
  // the check order: BadArgument before BadMask, BadMask before the rest, RankTooLarge last
  CHECK(rank_fails(0, 21, 0, DpResult::BadArgument));
  CHECK(next_fails(0, 0, 21, DpResult::BadArgument));
  CHECK(rank_fails(1, 20, 20, DpResult::BadMask));
  CHECK(next_fails(1, 20, 20, DpResult::BadMask));
  CHECK(unrank_fails(20, 20, 1, DpResult::RankTooLarge));
  CHECK(unrank_fails(20, 20, kMax64, DpResult::RankTooLarge));
}

TEST_CASE("boundaries: n = 0, k = 0, k = 1, k = n, k above n, bits at 2n and above, n = 20 with top bits set", "[dpeak][F]") {
  // n = 0
  CHECK(count_is(0, 0, 1));
  CHECK(rank_is(0, 0, 0, 0));
  CHECK(unrank_is(0, 0, 0, 0));
  CHECK(next_fails(0, 0, 0, DpResult::NoNext));
  CHECK(unrank_fails(0, 0, 1, DpResult::RankTooLarge));
  for (u32 k = 1; k <= 20u; ++k) {
    CHECK(count_is(0, k, 0));
    CHECK(rank_fails(0, 0, k, DpResult::BadMask));
    CHECK(next_fails(0, 0, k, DpResult::BadMask));
    CHECK(unrank_fails(0, k, 0, DpResult::RankTooLarge));
  }
  CHECK(rank_fails(1, 0, 0, DpResult::BadMask));
  CHECK(rank_fails(kMax64, 0, 0, DpResult::BadMask));
  CHECK(next_fails(1, 0, 0, DpResult::BadMask));
  u64 bad = 0;
  for (u32 n = 1; n <= 20u; ++n) {
    const u64 all = (u64{1} << (2u * n)) - 1u;
    const u64 alt = 0x5555555555ULL & all;                       // ()()...()
    const u64 nest = (u64{1} << n) - 1u;                         // ((...))
    if (!count_is(n, 1, 1) || !rank_is(nest, n, 1, 0) || !unrank_is(n, 1, 0, nest) || !next_fails(nest, n, 1, DpResult::NoNext)) ++bad;
    if (!count_is(n, n, 1) || !rank_is(alt, n, n, 0) || !unrank_is(n, n, 0, alt) || !next_fails(alt, n, n, DpResult::NoNext)) ++bad;
    if (!ovalid(nest, n, 1) || !ovalid(alt, n, n)) ++bad;
    if (n >= 2u) {
      if (!count_is(n, n - 1u, static_cast<u64>(n) * (n - 1u) / 2u)) ++bad;
      if (!rank_fails(alt, n, n - 1u, DpResult::BadMask) || !rank_fails(nest, n, 2, DpResult::BadMask)) ++bad;
    }
    for (u32 k = n + 1u; k <= 20u; ++k) {  // k above n: no word
      if (!count_is(n, k, 0) || !rank_fails(alt, n, k, DpResult::BadMask) || !rank_fails(nest, n, k, DpResult::BadMask)) ++bad;
      if (!next_fails(alt, n, k, DpResult::BadMask) || !unrank_fails(n, k, 0, DpResult::RankTooLarge)) ++bad;
    }
    // k = 0: no word for n >= 1
    if (!count_is(n, 0, 0) || !rank_fails(nest, n, 0, DpResult::BadMask) || !rank_fails(0, n, 0, DpResult::BadMask) || !unrank_fails(n, 0, 0, DpResult::RankTooLarge)) ++bad;
    // bits at 2n and above on a valid word
    for (u32 b = 2u * n; b < 64u; ++b) {
      if (!rank_fails(alt | (u64{1} << b), n, n, DpResult::BadMask) || !next_fails(alt | (u64{1} << b), n, n, DpResult::BadMask)) ++bad;
    }
    if (!rank_fails(alt | (kMax64 << (2u * n)), n, n, DpResult::BadMask)) ++bad;
  }
  CHECK(bad == 0u);
}

TEST_CASE("first, last and one before last of every positive pair; NoNext at every pair; zero-count pairs for every function", "[dpeak][F]") {
  u64 bad = 0, pairs = 0, lasts = 0, zeros = 0;
  for (u32 n = 0; n <= 20u; ++n) {
    for (u32 k = 0; k <= 20u; ++k) {
      const u64 N = cnt(n, k);
      if (N == 0u) {
        ++zeros;
        const u64 ms[5] = {0, kMax64, (u64{1} << (2u * n)) - 1u, 0x5555555555ULL, u64{1} << (2u * n)};
        for (u32 j = 0; j < 5u; ++j) {
          if (!rank_fails(ms[j], n, k, DpResult::BadMask)) ++bad;
          if (!next_fails(ms[j], n, k, DpResult::BadMask)) ++bad;
        }
        if (n >= 1u && k != 1u) {  // a valid word of the same n with a different peak count
          if (!rank_fails(first_word(n, 1), n, k, DpResult::BadMask) || !next_fails(first_word(n, 1), n, k, DpResult::BadMask)) ++bad;
        }
        if (!count_is(n, k, 0)) ++bad;
        if (!unrank_fails(n, k, 0, DpResult::RankTooLarge) || !unrank_fails(n, k, 1, DpResult::RankTooLarge) || !unrank_fails(n, k, kMax64, DpResult::RankTooLarge)) ++bad;
        continue;
      }
      ++pairs;
      const u64 f = first_word(n, k), l = last_word(n, k);
      if (!ovalid(f, n, k) || !ovalid(l, n, k) || f > l) ++bad;
      if (!unrank_is(n, k, 0, f) || !rank_is(f, n, k, 0)) ++bad;
      if (!unrank_is(n, k, N - 1u, l) || !rank_is(l, n, k, N - 1u)) ++bad;
      if (!next_fails(l, n, k, DpResult::NoNext)) ++bad;
      ++lasts;
      if (N >= 2u) {
        const Carry cf = carry(f, n, k);
        if (!cf.has || !next_is(f, n, k, cf.next) || !rank_is(cf.next, n, k, 1)) ++bad;
        u64 ol = 0;
        if (dpeak_unrank(n, k, N - 2u, &ol) != DpResult::Ok || !ovalid(ol, n, k) || ol >= l) ++bad;
        if (!next_is(ol, n, k, l) || !rank_is(ol, n, k, N - 2u)) ++bad;
        const Carry co = carry(ol, n, k);
        if (!co.has || co.next != l) ++bad;
      } else if (f != l) {
        ++bad;
      }
      // RankTooLarge at count, count + 1, 2^64 - 1; bits at 2n and above on the last word
      if (!unrank_fails(n, k, N, DpResult::RankTooLarge) || !unrank_fails(n, k, N + 1u, DpResult::RankTooLarge) || !unrank_fails(n, k, kMax64, DpResult::RankTooLarge)) ++bad;
      if (!rank_fails(l | (u64{1} << (2u * n)), n, k, DpResult::BadMask) || !rank_fails(l | (u64{1} << 63), n, k, DpResult::BadMask)) ++bad;
      if (!next_fails(l | (u64{1} << (2u * n)), n, k, DpResult::BadMask) || !next_fails(f | (u64{1} << 63), n, k, DpResult::BadMask)) ++bad;
      if (!rank_fails(kMax64, n, k, DpResult::BadMask) || !next_fails(kMax64, n, k, DpResult::BadMask)) ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(pairs == kPositive);
  CHECK(lasts == kPositive);
  CHECK(zeros == kZero);
}

TEST_CASE("extent U: n 0 to 6, k 0 to 20, every mask below 2^(2n + 1)", "[dpeak][U]") { run_u(0, 6); }
TEST_CASE("extent U: n 7 to 8", "[dpeak][U]") { run_u(7, 8); }
TEST_CASE("extent U: n 9", "[dpeak][U]") { run_u(9, 9); }
TEST_CASE("extent U: bookkeeping, valid words by the depth-first walk and the digest", "[dpeak][U]") {
  run_u(0, 6);
  run_u(7, 8);
  run_u(9, 9);
  CHECK(g_u.bad == 0u);
  CHECK(g_u.high == kUHigh);
  CHECK(g_u.neg == kUNeg);
  CHECK(g_u.fin == kUFin);
  CHECK(g_u.wrong == kUWrong);
  CHECK(g_u.valid == kUValid);
  CHECK(g_u.high + g_u.neg + g_u.fin + g_u.wrong + g_u.valid == 14680050u);  // 21 * sum over n 0..9 of 2^(2n + 1)
  CHECK(etally_matches(g_eu, kEU));
  u64 dg = kFnv0, words = 0, bad = 0;
  for (u32 n = 0; n <= kLimU; ++n) {
    for (u32 k = 0; k <= 20u; ++k) {
      u64 got = 0;
      walk(n, k, [&](u64 w) {
        dg = mix(mix(mix(dg, n), k), w);
        ++got;
        if (!ovalid(w, n, k)) ++bad;
      });
      if (got != cnt(n, k)) ++bad;
      words += got;
    }
  }
  CHECK(bad == 0u);
  CHECK(dg == kUDigest);
  CHECK(words == kUWords);
}

TEST_CASE("extent B: walks n 10 to 12", "[dpeak][B]") { run_b(0); }
TEST_CASE("extent B: walks n 13", "[dpeak][B]") { run_b(1); }
TEST_CASE("extent B: walks n 14 to 15", "[dpeak][B]") { run_b(2); }
TEST_CASE("extent B: walks n 16 to 18", "[dpeak][B]") { run_b(3); }
TEST_CASE("extent B: walks n 19 to 20", "[dpeak][B]") { run_b(4); }
TEST_CASE("extent B: bookkeeping, digests, the checked and unchecked counts", "[dpeak][B]") {
  for (u32 gi = 0; gi < 5u; ++gi) run_b(gi);
  u64 words = 0, pairs = 0, nc = 0, nu = 0, rc = 0, ru = 0, cases = 0;
  for (u32 gi = 0; gi < 5u; ++gi) {
    const BTally& t = g_b[gi];
    CHECK(t.digest == kWalk[gi].digest);
    CHECK(t.words == kWalk[gi].words);
    CHECK(t.pairs == kWalk[gi].pairs);
    CHECK(etally_matches(t.e, kEB[gi]));
    words += t.words;
    pairs += t.pairs;
    nc += t.nextChecked;
    nu += t.nextUnchecked;
    rc += t.rtChecked;
    ru += t.rtUnchecked;
    cases += t.e.cases;
  }
  CHECK(pairs == 106u);
  CHECK(words == 3622412u);
  CHECK(cases + 106u == words);        // every word but the last of a pair has a successor
  CHECK(nc + nu == cases);
  CHECK(rc + ru == words);
  CHECK(nc == kBNextChecked);
  CHECK(nu == kBNextUnchecked);
  CHECK(rc == kBRoundTrips);
  CHECK(ru == words - kBRoundTrips);
  CHECK(g_top8_checked == kBTop8Extra);
}

TEST_CASE("extent C: 16 ranks for each pair with n above 9 and count above 300000", "[dpeak][C]") {
  u64 dg = kFnv0, bad = 0, ranks = 0, rej = 0;
  u32 pairs = 0;
  for (u32 n = 10; n <= 20u; ++n) {
    for (u32 k = 0; k <= 20u; ++k) {
      const u64 N = cnt(n, k);
      if (N <= kLimB) continue;
      ++pairs;
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      std::set<u64> seen(rks.begin(), rks.end());
      u64 x = seed_c(n, k);
      while (rks.size() < kNC) {
        x = xorshift(x);
        const u64 v = x % N;
        if (!seen.insert(v).second) {
          ++rej;
          continue;
        }
        rks.push_back(v);
      }
      for (const u64 r : rks) {
        u64 w = kSent;
        if (dpeak_unrank(n, k, r, &w) != DpResult::Ok || !ovalid(w, n, k) || !rank_is(w, n, k, r)) ++bad;
        const Carry c = carry(w, n, k);
        if (r + 1u < N) {
          if (!c.has || !next_is(w, n, k, c.next)) ++bad;
        } else if (c.has || !next_fails(w, n, k, DpResult::NoNext)) {
          ++bad;
        }
        dg = mix(mix(mix(mix(dg, n), k), r), w);
        ++ranks;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(pairs == kCPairs);
  CHECK(ranks == kCRanks);
  CHECK(rej == kCRej);
  CHECK(dg == kCDigest);
}

namespace {
void run_d(u32 a, u32 b) {
  for (u32 q = a; q <= b; ++q) {
    const u32 n = kDP[q][0], k = kDP[q][1];
    const u64 N = cnt(n, k);
    CHECK(N > 300000u);
    CHECK(n == kD[q].n);
    CHECK(k == kD[q].k);
    std::set<u64> seen;
    {  // the ranks extent C took for this pair
      std::vector<u64> rks = {0u, N - 1u, 1u, N - 2u};
      seen.insert(rks.begin(), rks.end());
      u64 x = seed_c(n, k);
      while (seen.size() < kNC) {
        x = xorshift(x);
        seen.insert(x % N);
      }
    }
    u64 x = seed_d(n, k), bad = 0, rej = 0, got = 0;
    for (u32 c = 0; c < kDChunks; ++c) {
      u64 dg = kFnv0;
      for (u32 j = 0; j < 1000u; ++j) {
        u64 r = 0;
        for (;;) {
          x = xorshift(x);
          r = x % N;
          if (seen.insert(r).second) break;
          ++rej;
        }
        u64 w = kSent, nx = kSent;
        if (dpeak_unrank(n, k, r, &w) != DpResult::Ok || !ovalid(w, n, k) || !rank_is(w, n, k, r)) ++bad;
        const Carry cc = carry(w, n, k);
        if (!cc.has || dpeak_next(w, n, k, &nx) != DpResult::Ok || nx != cc.next || !ovalid(nx, n, k) || nx <= w) ++bad;
        dg = mix(mix(mix(mix(mix(dg, n), k), r), w), nx);
        ++got;
      }
      if (dg != kD[q].chunk[c]) ++bad;
    }
    CHECK(bad == 0u);
    CHECK(got == 1000u * kDChunks);
    if (kDChunks == 20u) CHECK(rej == kD[q].rej);
  }
}
}  // namespace
TEST_CASE("extent D: pairs (20, 10) to (20, 8), ranks per pair by kDChunks", "[dpeak][D]") { run_d(0, 3); }
TEST_CASE("extent D: pairs (20, 13) to (19, 11)", "[dpeak][D]") { run_d(4, 8); }
TEST_CASE("extent D: pairs (19, 8) to (18, 9)", "[dpeak][D]") { run_d(9, 11); }
