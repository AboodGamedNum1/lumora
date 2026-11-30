// Tests for core/dret (Dyck words with exactly d returns to the axis, the ballot words). Evidence label: unit tests only (local sanitizer runs are reported separately from CI; see docs/dret.md).
// In this file the variable k is the return count d of the header. Oracles in this file do not use the library: the ballot closed form for the counts, a plain prefix scan for validity, a
// depth-first enumeration pruned with a reachable-return-set table (extents U and B), an increment over all masks (extent U), and the carry description for the successor (extent E). The goldens
// (FNV-style digests over whole 64-bit values, tallies) come from tools/dret_ref.py, which counts runs (u^a d^b blocks) and uses the ballot formula and the primitive-component convolution instead of
// a character table. The reachable-return-set table in this file and the library table share the idea of a character DP over (remaining characters, height), so the independent evidence is the
// reference digests and the closed form.
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>
#include "dret.h"
using namespace lumora::dret;
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kFnv0 = 0xcbf29ce484222325ULL;
constexpr u64 kFnvP = 0x100000001b3ULL;
constexpr u64 kSent = 0xA5A5A5A55A5A5A5AULL;
constexpr u64 kMax64 = 0xFFFFFFFFFFFFFFFFULL;
constexpr u64 kC4824 = 32247603683100ULL;     // C(48, 24): bound of every table entry
constexpr u64 kCat24 = 1289904147324ULL;      // C_24: the largest unconstrained filled entry (cell (48, 0))
constexpr u64 kMaxCount = 343059613650ULL;    // C_23: the largest count, R(24, 1) = R(24, 2)
constexpr u32 kN = 24u;                       // n and d at most this
constexpr u32 kLimU = 9u;                     // extent U: n up to this, d 0..24, every mask below 2^(2n + 1)
constexpr u64 kLimB = 300000u;                // extent B: n above kLimU and 1 <= count <= kLimB
// Policy constants of extent B (the walk visits every word; the library is called on the subsets below).
constexpr u64 kNextAllMax = 10000u;           // next on every word of a pair whose count is at most this
constexpr u64 kNextStride = 32u;              // above that: next on every 32nd word, and on every word whose carry is in the top 8 characters
constexpr u64 kRtStride = 64u;                // rank/unrank round trips at index 0, count - 1 and every 64th index
constexpr u32 kNC = 16u;                      // extent C: ranks per pair (4 anchors + 12 draws)
constexpr u32 kDChunks = 20u;                 // extent D: chunks of 1000 ranks per pair, 20 = 20,000 ranks per pair
constexpr u32 kNG = 6u;                       // extent B: walk groups
struct WalkGold { u32 nlo, nhi; u64 digest, words; u32 pairs; };
struct EGold { u64 cases, nonext, cls[4], anyMore, anyFew, both, gaps, top8, second; };
struct DGold { u32 n, k; u64 rej; u64 chunk[20]; };
constexpr u64 kCountDigest = 0xe5345ed8e2e9147cULL;
constexpr u32 kPositive = 301, kZero = 324, kDistinct = 240, kOnes = 26;
constexpr u64 kUDigest = 0xf8d45af8d471f854ULL;
constexpr u64 kUHigh = 8738125, kUNeg = 7083200, kUFin = 1481975, kUWrong = 166032, kUValid = 6918, kUWords = 6918;
constexpr u64 kCDigest = 0x8eb65dfb54dd6264ULL;
constexpr u32 kCPairs = 124, kCRanks = 1984, kCRej = 0;
constexpr u64 kBNextChecked = 236665, kBNextUnchecked = 3499635, kBRoundTrips = 58686, kBTop8Extra = 2720;
const WalkGold kWalk[6] = {
  {10, 12, 0x1d5d11aa8c2f2395ULL, 283594, 33},
  {13, 14, 0x9196201b035381d6ULL, 1069776, 23},
  {15, 16, 0x77620972f64aef1bULL, 634524, 18},
  {17, 18, 0x8d8e66126f177381ULL, 515108, 16},
  {19, 20, 0x256d4842512dd555ULL, 288420, 14},
  {21, 24, 0x97959744ad415f5cULL, 945009, 27},
};
const EGold kEB[6] = {
  // 10,12
  {283561, 33, {203147, 0, 0, 80414}, 0, 80414, 0, 0, 1326, 27},
  // 13,14
  {1069753, 23, {774552, 0, 0, 295201}, 0, 295201, 0, 0, 1009, 20},
  // 15,16
  {634506, 18, {476575, 0, 0, 157931}, 0, 157931, 0, 0, 720, 16},
  // 17,18
  {515092, 16, {399529, 0, 0, 115563}, 0, 115563, 0, 0, 582, 14},
  // 19,20
  {288406, 14, {231746, 0, 0, 56660}, 0, 56660, 0, 0, 444, 12},
  // 21,24
  {944982, 27, {775890, 0, 0, 169092}, 0, 169092, 0, 0, 820, 23},
};
const EGold kEU = {6872, 46, {4853, 0, 0, 2019}, 0, 2019, 0, 0, 852, 28};
const DGold kD[12] = {
  {24, 1, 0, {0x0aeb766225a04f6dULL, 0xf835953e32028a66ULL, 0x8c4bbde38985d38eULL, 0x6232aae977ab1905ULL, 0x2341940a971c6b5aULL, 0xd0b6c555bbb20251ULL, 0xd6956b3bbc66eab0ULL, 0x03e2b8673368d9f0ULL, 0xdebed0f943744458ULL, 0x9196d10680cd2a76ULL, 0x5b9e69e0cf0b9545ULL, 0x1dbf9f0c35c3968aULL, 0x40060ac2c62d3515ULL, 0xcf561d3053aa25abULL, 0xb4599937961a5bf4ULL, 0xdb8be4a5106bf9ddULL, 0xcba08ebfe5a77c60ULL, 0x3e398e210454120bULL, 0xa73ba2bec0b83c8cULL, 0xb460f1ad5a6baf3aULL}},
  {24, 2, 0, {0x6f6f53af5831ed0fULL, 0x99fc30def40a2291ULL, 0x6c3d3a453242d668ULL, 0x3167dad922b7b549ULL, 0x0ce7186775a15a3fULL, 0xed7e6825e14833c2ULL, 0x2ae8b32359a4d8c8ULL, 0x55c1826c501c7a32ULL, 0xf2b9010359bc61a7ULL, 0x6ea2991f4522c83cULL, 0x2f69a04713f77ef4ULL, 0xd80fefe7bf2c5bd2ULL, 0x4a353cd4988dde24ULL, 0x0b1fbcb660db4f31ULL, 0x7ce4b9bf090bb67aULL, 0x01e9c59985b8c7deULL, 0x80282d57ad4553d2ULL, 0x1de73cc2bbe53b4eULL, 0xe8db8b4865c7a839ULL, 0xce2d2030b95e4353ULL}},
  {24, 3, 0, {0x96012a2eae6377f4ULL, 0x648822f6d65de7e9ULL, 0x89dd24d448a1bf9bULL, 0x24ae7751c4ac7863ULL, 0x34037f0131101496ULL, 0xc655953362d3bbc3ULL, 0x8a273e38170893d9ULL, 0x56ad7890e762eeceULL, 0x30469f9b51e553e4ULL, 0x689edf47b540ab0dULL, 0xbded5ed149692346ULL, 0x57e18c9abb3054eeULL, 0x64341ee5e685e5a2ULL, 0xaa05c10bb5681aa9ULL, 0x2941c267d5cc477eULL, 0xe421e53ce1c491d1ULL, 0x4bbf39418fa3c05eULL, 0xba28707b7b6db856ULL, 0x26d780d6d9c7cd45ULL, 0x42d661bdecfc38dcULL}},
  {24, 5, 0, {0x6a11852eaa54e0b4ULL, 0x96868e20e0613a82ULL, 0x52f0069ed4898f55ULL, 0x5b02d6799ddfa04aULL, 0x62d48f4d125c9b41ULL, 0xb0a91ec6d4b4bb06ULL, 0x239203ebed10f238ULL, 0x33cf6fe324d00343ULL, 0x1d00321ce3236014ULL, 0x2366ca2fa9c325cdULL, 0x71e912c7132ca01aULL, 0x90b0b25fa080dcedULL, 0x406ed701124feec8ULL, 0x90836e281d32e25aULL, 0x00c6590f99901761ULL, 0xf3b2f84424c3370fULL, 0x850250d03b1dc534ULL, 0x99540559142f5810ULL, 0x6d1e9042f79a8058ULL, 0x92fb89990b1e32a4ULL}},
  {24, 8, 0, {0x641c2f7eedad4ccdULL, 0x4c040124f8eb4badULL, 0x75e1c333870e7a17ULL, 0xcfc921baadf9b746ULL, 0x205eac19648b4a0bULL, 0xae231752f80e918bULL, 0x84690e6e117b833fULL, 0xa0b94078d671b765ULL, 0x83d865deba67b203ULL, 0xcc0bb0e00beae982ULL, 0xeeb072fa8c764c44ULL, 0x85225ccca5798368ULL, 0xae109c3d507e16d1ULL, 0x0d0be429e2650c39ULL, 0x882cd92a1673df91ULL, 0x88192fb7749d448dULL, 0xcc668a147819e822ULL, 0x36b815ba9c172e19ULL, 0x8efba92cbc49a634ULL, 0xdd6244fe2bd174e6ULL}},
  {24, 12, 0, {0xa040f66f6d8507aeULL, 0x9144451d2d741a2cULL, 0x097d7d665a3dbc5fULL, 0x4b8f8cc6fd61868bULL, 0x70dc73f08c28b164ULL, 0xeccf79828e813a54ULL, 0x4422b2a99dbc45d5ULL, 0xfe4089d3ab43cab3ULL, 0x2b7cf4c7b44b842eULL, 0x30f371681d463c61ULL, 0x82cfb3d1b037f899ULL, 0x7e64b6071ecce460ULL, 0x885bae283b9e0277ULL, 0xd0afc5be7961ec27ULL, 0x5ae7a819191ea4f6ULL, 0x55af6f8549d3abe9ULL, 0xd5e9f64fff185418ULL, 0x6487257322b3f533ULL, 0x47f3d3a188bc11f8ULL, 0xcd79c8fedadcdfeeULL}},
  {24, 16, 33, {0xa4250bafb64e82c5ULL, 0xd924f5331859c820ULL, 0xf2abcdd8661b661dULL, 0x9532d094323b3b62ULL, 0xbb90c09007dc5929ULL, 0x298527da2d63b659ULL, 0x4e660e52e0f80af8ULL, 0xecb1a2ca041ac114ULL, 0x641ecfec882360a5ULL, 0x171d7594c0163f66ULL, 0x862ed6a51a6883bbULL, 0x0accbc3a1b46bde5ULL, 0xf89a0aa5afdc6011ULL, 0x67e9c4a9cceb2609ULL, 0x7c6cb26dfa4cba46ULL, 0x7b996aee56e98672ULL, 0xba6878d4ae9aaaf2ULL, 0x8e6d4928a0a34eb7ULL, 0x73741299216622a3ULL, 0xdcc4c71146aa9813ULL}},
  {23, 1, 0, {0x3815731cb4ddb199ULL, 0x992c6e2253477227ULL, 0xa209af717d1305d2ULL, 0x5f7eeb096a80b1c6ULL, 0x291995ab5a224591ULL, 0x5d42021c9fdf8555ULL, 0x344d334b50333de0ULL, 0x238f627ed4499a76ULL, 0x75876ad89d2c0748ULL, 0x9e124eb81569a113ULL, 0xb7524d4097eb0489ULL, 0xbf795cfa7b010bacULL, 0xfa5c4ac6eac38db2ULL, 0x3e4de4b0e1243e9bULL, 0x1c95a5420b7f5e5cULL, 0x2f7b69ed147e3cf6ULL, 0x1ecdf31dc6bfa9b5ULL, 0x20f99fa3adbb9356ULL, 0x75ca17cb57c3039aULL, 0xb0d840bdc5602870ULL}},
  {23, 3, 0, {0x32693ba823d58a79ULL, 0x2c17e1e01947fc4eULL, 0x9f961e7b168d1461ULL, 0x56cb6d47d08cb67aULL, 0x40ec01903776c937ULL, 0xc622940a8f0c1741ULL, 0xe313bd3e701b78d0ULL, 0xc439cd23e87887f0ULL, 0xbffee33dcb6f37d5ULL, 0x71ad520f21527924ULL, 0x7f7c2748da8c719cULL, 0x72ec9b4824ef36e3ULL, 0x026913f4ac79bc27ULL, 0x1e3160bd638cf471ULL, 0xde78586972c6701eULL, 0xe9f3424f169f85feULL, 0xf357fd1e65cb648eULL, 0xde1726e633f38d5eULL, 0xc2628565a3e8bdd4ULL, 0x216392051bf2be29ULL}},
  {23, 11, 0, {0x79cfed11d8468afcULL, 0x47f65099ef2a7222ULL, 0xc31c0e4bc9ccb551ULL, 0xf1eea171ee08258cULL, 0x88bd17221f95763aULL, 0x2410c42f66174dc3ULL, 0x9b3457186406bb9aULL, 0x6bb40104b4ee1b77ULL, 0x0b3934df54ab8d78ULL, 0x0c7dd85061f4a07bULL, 0x21c16f1e25bb631fULL, 0xc41639b770263379ULL, 0x283b53ed6851e5e0ULL, 0x9ca7e010e1848528ULL, 0xd7bb8110fc383715ULL, 0xf1d7b9c09002e570ULL, 0xfd732eef1efe0ce5ULL, 0x0551f894aa4114e8ULL, 0xa816eb89d6cb75d0ULL, 0xd92e2e85f1949c7cULL}},
  {22, 2, 0, {0xf781ae3c195b1bdbULL, 0x46c22801269bfbe4ULL, 0x01067b1ec752114dULL, 0x76902b4b2431d7d0ULL, 0xebf3ba6660b3c079ULL, 0x80ad7951cc6ca11eULL, 0x217ca32c714c19a0ULL, 0xb433ccd41a806fa9ULL, 0xc78ecb628c0883ebULL, 0x1fd090a2fd0fe4c4ULL, 0x22ca97c6ea52b4adULL, 0x82988b29374dc432ULL, 0xfe39fbee34851d62ULL, 0xf18538189ffc5e0aULL, 0x084467836477326dULL, 0x1919475c0e578034ULL, 0xb597f183d7fbfb19ULL, 0xb09eecebbb9f824fULL, 0x1d792756abe30c22ULL, 0x53358a5ef3bc0c36ULL}},
  {21, 10, 1, {0xecd5c008b5191f31ULL, 0xbebba51d4b5f0783ULL, 0x952ad495de674682ULL, 0x664613abc23d2e2cULL, 0x21cb637dd16bcf56ULL, 0x871319b70df69befULL, 0x426912205daa95baULL, 0x47d1547f5ba3eb20ULL, 0xf4d5b2316211bb5eULL, 0x19113477d8ab1dfdULL, 0x753f45ac135e6eecULL, 0xb396fde9f4a6ed4dULL, 0x710e47684de38c58ULL, 0xd689f4456c150819ULL, 0x9ac92b221edfcee2ULL, 0x84ef7e458924ea6cULL, 0x2027e0fb6ad26540ULL, 0xe8f8ffb8a76f1b05ULL, 0xfaaee6def2f3fca5ULL, 0x7481898398a12893ULL}},
};
const u32 kDP[12][2] = {{24, 1}, {24, 2}, {24, 3}, {24, 5}, {24, 8}, {24, 12}, {24, 16}, {23, 1}, {23, 3}, {23, 11}, {22, 2}, {21, 10}};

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
// The closed form (header): d C(2n - d, n) / (2n - d) for 1 <= d <= n, the n = 0 rule, 0 elsewhere.
u64 cnt(u32 n, u32 k) {
  if (n == 0u) return k == 0u ? 1u : 0u;
  if (k < 1u || k > n) return 0;
  return static_cast<u64>(k) * binom(2u * n - k, n) / (2u * n - k);
}

// The reachable return sets: bit q of s[r][y] is set when r more characters from height y can end at height 0 with exactly q more returns (a return is a ')' taken from height 1).
struct Feas {
  u32 s[49][52];
  Feas() {
    std::memset(s, 0, sizeof s);
    s[0][0] = 1u;
    for (u32 r = 1; r <= 48u; ++r) {
      for (u32 y = 0; y <= 50u; ++y) {
        u32 v = s[r - 1u][y + 1u];
        if (y >= 1u) v |= s[r - 1u][y - 1u] << (y == 1u ? 1u : 0u);
        s[r][y] = v;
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

// Plain validity: no bit at 2n or above, prefix heights at least 0, final height 0, exactly k returns (a ')' taken from height 1).
bool ovalid(u64 mask, u32 n, u32 k) {
  if (n > kN) return false;
  if ((mask >> (2u * n)) != 0u) return false;
  int y = 0;
  u32 rets = 0;
  for (u32 j = 0; j < 2u * n; ++j) {
    const bool close = ((mask >> (2u * n - 1u - j)) & 1u) != 0u;
    if (close) {
      if (y == 0) return false;
      if (y == 1) ++rets;
      --y;
    } else {
      ++y;
    }
  }
  return y == 0 && rets == k;
}

// Depth-first enumeration of the valid words of (n, k) in numeric order, pruned with the return sets. It uses no counts and no library call.
template <class F>
struct Walker {
  const Feas& fe;
  u32 n;
  F& f;
  void go(u32 i, u32 y, u32 q, u64 acc) {
    if (i == 2u * n) {
      if (q == 0u) f(acc);
      return;
    }
    const u32 rem = 2u * n - i - 1u;
    if (has(fe.s[rem][y + 1u], q)) go(i + 1u, y + 1u, q, acc << 1);
    const u32 ret = (y == 1u) ? 1u : 0u;
    if (y >= 1u && q >= ret && has(fe.s[rem][y - 1u], q - ret)) go(i + 1u, y - 1u, q - ret, (acc << 1) | 1u);
  }
};
template <class F>
void walk(u32 n, u32 k, F&& f) {
  Walker<F> w{feas(), n, f};
  w.go(0, 0, k, 0);
}

// The carry description of the successor. Scan the characters from the right; a candidate is a '(' whose prefix height is at least 1. Flipping it to ')' leaves a tail of the
// remaining characters that must hold exactly the missing returns (k minus the returns of the prefix, minus one when the flipped character is taken from height 1). The first candidate whose
// tail can hold them is the carry; the tail is then the smallest word with that many returns. Classes in precedence order (first match wins): 0 A0 (accepted at the first candidate),
// 1 MIXED (a rejection for too many returns needed and one for too few before the carry), 2 MORE only (rejections for too many needed only), 3 FEW only (rejections for too few only).
// A rejection with the needed number between the smallest and the largest tail return count counts is a gap (never seen, tallied).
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
  u32 hy[49], hr[49];
  {
    u32 y = 0, rets = 0;
    for (u32 j = 0; j < 2u * n; ++j) {
      const u32 i = 2u * n - j;
      hy[i] = y;
      hr[i] = rets;
      if (((mask >> (i - 1u)) & 1u) != 0u) {
        if (y == 1u) ++rets;
        --y;
      } else {
        ++y;
      }
    }
  }
  Carry c{false, 0, 0, 0, false, false, 0};
  bool first = true;
  for (u32 i = 1; i <= 2u * n; ++i) {
    if (((mask >> (i - 1u)) & 1u) != 0u || hy[i] < 1u) continue;
    const u32 used = hr[i] + (hy[i] == 1u ? 1u : 0u);
    const u32 set = fe.s[i - 1u][hy[i] - 1u];
    if (used <= k && has(set, k - used)) {
      u64 next = (mask >> i) << i;
      next |= u64{1} << (i - 1u);
      u32 y = hy[i] - 1u, q = k - used;
      for (u32 rem = i - 1u; rem > 0u; --rem) {
        if (has(fe.s[rem - 1u][y + 1u], q)) {
          ++y;
        } else {
          next |= u64{1} << (rem - 1u);
          if (y == 1u) --q;
          --y;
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
  return dret_rank(mask, n, k, &v) == DrResult::Ok && v == want;
}
bool unrank_is(u32 n, u32 k, u64 rank, u64 want) {
  u64 v = kSent;
  return dret_unrank(n, k, rank, &v) == DrResult::Ok && v == want;
}
bool next_is(u64 mask, u32 n, u32 k, u64 want) {
  u64 v = kSent;
  return dret_next(mask, n, k, &v) == DrResult::Ok && v == want;
}
bool count_is(u32 n, u32 k, u64 want) {
  u64 v = kSent;
  return dret_count(n, k, &v) == DrResult::Ok && v == want;
}
bool rank_fails(u64 mask, u32 n, u32 k, DrResult want) {
  u64 v = kSent;
  return dret_rank(mask, n, k, &v) == want && v == kSent;
}
bool unrank_fails(u32 n, u32 k, u64 rank, DrResult want) {
  u64 v = kSent;
  return dret_unrank(n, k, rank, &v) == want && v == kSent;
}
bool next_fails(u64 mask, u32 n, u32 k, DrResult want) {
  u64 v = kSent;
  return dret_next(mask, n, k, &v) == want && v == kSent;
}
bool count_fails(u32 n, u32 k, DrResult want) {
  u64 v = kSent;
  return dret_count(n, k, &v) == want && v == kSent;
}

// The first and the last valid word of a positive pair, by the return sets (no counts).
u64 first_word(u32 n, u32 k) {
  const Feas& fe = feas();
  u64 acc = 0;
  u32 y = 0, q = k;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (has(fe.s[i - 1u][y + 1u], q)) {
      ++y;
      acc <<= 1;
    } else {
      if (y == 1u) --q;
      --y;
      acc = (acc << 1) | 1u;
    }
  }
  return acc;
}
u64 last_word(u32 n, u32 k) {
  const Feas& fe = feas();
  u64 acc = 0;
  u32 y = 0, q = k;
  for (u32 i = 2u * n; i > 0u; --i) {
    const u32 ret = (y == 1u) ? 1u : 0u;
    if (y >= 1u && q >= ret && has(fe.s[i - 1u][y - 1u], q - ret)) {
      q -= ret;
      --y;
      acc = (acc << 1) | 1u;
    } else {
      ++y;
      acc <<= 1;
    }
  }
  return acc;
}
// rank(next(w)) must be the rank of w plus one: the library next output goes into the library rank.
bool next_rank_is(u64 mask, u32 n, u32 k, u64 want_rank) {
  u64 nx = kSent, r = kSent;
  return dret_next(mask, n, k, &nx) == DrResult::Ok && dret_rank(nx, n, k, &r) == DrResult::Ok && r == want_rank;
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
bool g_u_done[10][25];
u64 g_u9_masks[2];    // (mask, d) pairs visited at n = 9 per half of the time-limit split
u32 g_u9_dmask[2];    // the d values each half covers, as a bit set
void run_u(u32 nlo, u32 nhi, u32 dlo, u32 dhi) {
  if (g_u_done[nlo][dlo]) return;  // the bookkeeping case runs every group itself, so the result does not depend on the order of the test cases
  g_u_done[nlo][dlo] = true;
  for (u32 n = nlo; n <= nhi; ++n) {
    u64 prevv[25];
    bool hasprev[25];
    u64 idxk[25];
    for (u32 k = dlo; k <= dhi; ++k) {
      prevv[k] = 0;
      hasprev[k] = false;
      idxk[k] = 0;
    }
    const u64 lim = u64{1} << (2u * n + 1u);
    for (u64 mask = 0; mask < lim; ++mask) {
      u32 kind = 0, peaks = 0;  // peaks counts the returns here;  // 1 high, 2 negative prefix, 3 final height, 4 valid shape
      if ((mask >> (2u * n)) != 0u) {
        kind = 1;
      } else {
        int y = 0;
        for (u32 j = 0; j < 2u * n && kind == 0u; ++j) {
          if (((mask >> (2u * n - 1u - j)) & 1u) != 0u) {
            if (y == 0) {
              kind = 2;
            } else {
              if (y == 1) ++peaks;
              --y;
            }
          } else {
            ++y;
          }
        }
        if (kind == 0u) kind = (y == 0) ? 4u : 3u;
      }
      for (u32 k = dlo; k <= dhi; ++k) {
        if (n == 9u) {
          const u32 half = (dlo == 0u) ? 0u : 1u;
          ++g_u9_masks[half];
          g_u9_dmask[half] |= u32{1} << k;
        }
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
            if (!next_rank_is(prevv[k], n, k, idx)) ++g_eu.bad;  // rank(next(w)) = rank(w) + 1, direct calls
          }
          prevv[k] = mask;
          hasprev[k] = true;
        } else {
          if (kind == 1u) ++g_u.high;
          else if (kind == 2u) ++g_u.neg;
          else if (kind == 3u) ++g_u.fin;
          else ++g_u.wrong;
          if (ovalid(mask, n, k)) ++g_u.bad;
          if (!rank_fails(mask, n, k, DrResult::BadMask)) ++g_u.bad;
          if (!next_fails(mask, n, k, DrResult::BadMask)) ++g_u.bad;
        }
      }
    }
    for (u32 k = dlo; k <= dhi; ++k) {
      if (idxk[k] != cnt(n, k)) ++g_u.bad;
      if (hasprev[k]) {
        if (carry(prevv[k], n, k).has) ++g_eu.bad;
        if (!next_fails(prevv[k], n, k, DrResult::NoNext)) ++g_eu.bad;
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
BTally g_b[kNG];
u64 g_top8_checked = 0;
bool g_b_done[kNG];
void run_b(u32 gi) {
  if (g_b_done[gi]) return;
  g_b_done[gi] = true;
  const WalkGold& g = kWalk[gi];
  BTally& t = g_b[gi];
  for (u32 n = g.nlo; n <= g.nhi; ++n) {
    for (u32 k = 0; k <= kN; ++k) {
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
            if (!rank_is(w, n, k, i)) ++t.e.bad;  // the next output is w, so this is rank(next(prev)) = rank(prev) + 1 on every checked word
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
      if (!next_fails(prev, n, k, DrResult::NoNext)) ++t.e.bad;
      ++t.e.nonext;
    }
  }
}
}  // namespace

TEST_CASE("count: every pair against the closed form and the reference digest; tallies", "[dret][A]") {
  u64 dg = kFnv0, pos = 0, zero = 0, ones = 0, bad = 0, mx = 0;
  std::set<u64> distinct;
  u32 zn0 = 0, zk0 = 0, zkn = 0;
  for (u32 n = 0; n <= kN; ++n) {
    for (u32 k = 0; k <= kN; ++k) {
      u64 v = kSent;
      if (dret_count(n, k, &v) != DrResult::Ok || v != cnt(n, k)) ++bad;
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
  CHECK(mx == kMaxCount);
  CHECK(zn0 == 24u);    // n = 0, d >= 1
  CHECK(zk0 == 24u);    // d = 0, n >= 1
  CHECK(zkn == 276u);   // d above n, n >= 1
  CHECK(zn0 + zk0 + zkn == zero);
}

TEST_CASE("table bound: every filled entry is at most C(48, 24); the largest unconstrained entry is C_24, the largest count C_23", "[dret][A]") {
  // The library entries count paths of at most 48 steps that end at height 0 with a return constraint, so they are at most the unconstrained counts below, over the cells the
  // library fills (y <= r, y <= 2n - r, y of the parity of r, n <= 24).
  u64 t[49][52];
  std::memset(t, 0, sizeof t);
  t[0][0] = 1;
  u64 mx = 0;
  for (u32 r = 1; r <= 48u; ++r) {
    for (u32 y = 0; y <= 50u; ++y) {
      u64 v = t[r - 1u][y + 1u];
      if (y >= 1u) v += t[r - 1u][y - 1u];
      t[r][y] = v;
      const u32 lim = std::min(r, 48u - r);
      if (y <= lim && ((r - y) % 2u) == 0u) mx = std::max(mx, v);
    }
  }
  CHECK(mx == kCat24);
  CHECK(mx <= kC4824);
  CHECK(binom(48, 24) == kC4824);
  u64 big = 0;
  for (u32 n = 0; n <= kN; ++n) {
    for (u32 k = 0; k <= kN; ++k) big = std::max(big, cnt(n, k));
  }
  CHECK(big == kMaxCount);
  CHECK(big <= kCat24);
  CHECK(sizeof(u64[49][25][25]) + 2u * 49u * sizeof(u32) == 245392u);  // the library's local arrays: the table and the two prefix arrays of next
}

TEST_CASE("header examples: count", "[dret][A]") {
  CHECK(count_is(0, 0, 1));
  CHECK(count_is(0, 1, 0));
  CHECK(count_is(1, 0, 0));
  CHECK(count_is(1, 1, 1));
  CHECK(count_is(2, 1, 1));
  CHECK(count_is(2, 2, 1));
  CHECK(count_is(3, 1, 2));
  CHECK(count_is(3, 2, 2));
  CHECK(count_is(3, 3, 1));
  CHECK(count_is(4, 2, 5));
  CHECK(count_is(5, 3, 9));
  CHECK(count_is(6, 3, 28));
  CHECK(count_is(8, 4, 165));
  CHECK(count_is(10, 5, 1001));
  CHECK(count_is(12, 6, 6188));
  CHECK(count_is(16, 8, 245157));
  CHECK(count_is(20, 10, 10015005));
  CHECK(count_is(24, 12, 417225900));
  CHECK(count_is(24, 0, 0));
  CHECK(count_is(24, 1, 343059613650ULL));
  CHECK(count_is(24, 2, 343059613650ULL));
  CHECK(count_is(24, 3, 251577050010ULL));
  CHECK(count_is(24, 23, 23));
  CHECK(count_is(24, 24, 1));
  const u64 n3[4] = {0, 2, 2, 1}, n4[6] = {0, 5, 5, 3, 1, 0}, n5[7] = {0, 14, 14, 9, 4, 1, 0}, n6[8] = {0, 42, 42, 28, 14, 5, 1, 0};
  for (u32 k = 0; k < 4u; ++k) CHECK(count_is(3, k, n3[k]));
  for (u32 k = 0; k < 6u; ++k) CHECK(count_is(4, k, n4[k]));
  for (u32 k = 0; k < 7u; ++k) CHECK(count_is(5, k, n5[k]));
  for (u32 k = 0; k < 8u; ++k) CHECK(count_is(6, k, n6[k]));
}

TEST_CASE("header examples: rank, unrank, next, BadMask", "[dret][F]") {
  CHECK(rank_is(0x7, 3, 1, 0));
  CHECK(rank_is(0xB, 3, 1, 1));
  CHECK(rank_is(0xD, 3, 2, 0));
  CHECK(rank_is(0x13, 3, 2, 1));
  CHECK(rank_is(0x15, 3, 3, 0));
  CHECK(rank_is(0x1, 1, 1, 0));
  CHECK(rank_is(0x5, 2, 2, 0));
  CHECK(rank_is(0, 0, 0, 0));
  const u64 m42[5] = {0x1D, 0x2D, 0x33, 0x47, 0x4B};
  for (u32 i = 0; i < 5u; ++i) {
    CHECK(rank_is(m42[i], 4, 2, i));
    CHECK(unrank_is(4, 2, i, m42[i]));
    if (i < 4u) CHECK(next_is(m42[i], 4, 2, m42[i + 1u]));
  }
  CHECK(next_fails(0x4B, 4, 2, DrResult::NoNext));
  CHECK(rank_is(0xFFFFFF, 24, 1, 0));
  CHECK(rank_is(0x2AAAAAAAAAABULL, 24, 1, 343059613649ULL));
  CHECK(rank_is(0x555555555555ULL, 24, 24, 0));
  CHECK(rank_is(0x554D55555555ULL, 24, 23, 5));
  CHECK(rank_is(0x7FFD55555ULL, 24, 12, 0));
  CHECK(rank_is(0x555554AAAAABULL, 24, 12, 417225899ULL));
  CHECK(rank_is(0x5555411FABULL, 20, 10, 10000000));
  CHECK(rank_is(0x1735, 8, 4, 10));
  CHECK(rank_fails(0xB, 3, 2, DrResult::BadMask));
  CHECK(rank_fails(0xD, 3, 1, DrResult::BadMask));
  CHECK(rank_fails(0x15, 3, 2, DrResult::BadMask));
  CHECK(rank_fails(0x7, 3, 2, DrResult::BadMask));
  CHECK(rank_fails(0x1B, 3, 2, DrResult::BadMask));
  CHECK(rank_fails(0x38, 3, 1, DrResult::BadMask));
  CHECK(rank_fails(0x3, 1, 1, DrResult::BadMask));
  CHECK(rank_fails(0x2, 1, 1, DrResult::BadMask));
  CHECK(rank_fails(0x0, 1, 1, DrResult::BadMask));
  CHECK(rank_fails(0x0, 0, 1, DrResult::BadMask));
  CHECK(rank_fails(0x1, 0, 0, DrResult::BadMask));
  CHECK(rank_fails(0xFFFFFF, 24, 2, DrResult::BadMask));
  CHECK(rank_fails(0x1000000000000ULL, 24, 24, DrResult::BadMask));
  CHECK(rank_fails(kMax64, 24, 24, DrResult::BadMask));
  CHECK(unrank_is(3, 2, 1, 0x13));
  CHECK(unrank_is(8, 4, 10, 0x1735));
  CHECK(unrank_is(10, 5, 100, 0x1B4D3));
  CHECK(unrank_is(12, 6, 1000, 0x25D4B5));
  CHECK(unrank_is(16, 8, 100000, 0x432F4D35ULL));
  CHECK(unrank_is(20, 10, 10000000, 0x5555411FABULL));
  CHECK(unrank_is(24, 12, 0, 0x7FFD55555ULL));
  CHECK(unrank_is(24, 12, 417225899ULL, 0x555554AAAAABULL));
  CHECK(unrank_is(24, 2, 1000000, 0xEFE6FE3DULL));
  CHECK(unrank_is(24, 3, 1000000000ULL, 0x7C7D709D6DULL));
  CHECK(unrank_is(24, 1, 0, 0xFFFFFF));
  CHECK(unrank_is(24, 1, 343059613649ULL, 0x2AAAAAAAAAABULL));
  CHECK(unrank_is(24, 24, 0, 0x555555555555ULL));
  CHECK(unrank_is(24, 23, 5, 0x554D55555555ULL));
  CHECK(unrank_is(0, 0, 0, 0));
  CHECK(unrank_fails(3, 2, 2, DrResult::RankTooLarge));
  CHECK(unrank_fails(1, 0, 0, DrResult::RankTooLarge));
  CHECK(unrank_fails(24, 12, 1000000000ULL, DrResult::RankTooLarge));
  CHECK(unrank_fails(24, 0, 0, DrResult::RankTooLarge));
  CHECK(next_is(0x7, 3, 1, 0xB));
  CHECK(next_is(0xD, 3, 2, 0x13));
  CHECK(next_is(0x7FFD55555ULL, 24, 12, 0xBFFD55555ULL));
  CHECK(next_is(0xFFFFFF, 24, 1, 0x17FFFFF));
  CHECK(next_fails(0xB, 3, 1, DrResult::NoNext));
  CHECK(next_fails(0x555555555555ULL, 24, 24, DrResult::NoNext));
  CHECK(next_fails(0x2AAAAAAAAAABULL, 24, 1, DrResult::NoNext));
  CHECK(next_fails(0, 0, 0, DrResult::NoNext));
}

TEST_CASE("errors: check order, null output, bad arguments, nothing written on failure", "[dret][F]") {
  const u32 bads[3] = {25u, 100u, 4294967295u};
  u64 bad = 0;
  for (u32 b = 0; b < 3u; ++b) {
    const u32 v = bads[b];
    if (!count_fails(v, 3, DrResult::BadArgument)) ++bad;
    if (!count_fails(3, v, DrResult::BadArgument)) ++bad;
    if (!count_fails(v, v, DrResult::BadArgument)) ++bad;
    if (!rank_fails(0xB, v, 2, DrResult::BadArgument)) ++bad;
    if (!rank_fails(0xB, 3, v, DrResult::BadArgument)) ++bad;
    if (!rank_fails(kMax64, v, v, DrResult::BadArgument)) ++bad;  // before the mask check
    if (!unrank_fails(v, 2, 0, DrResult::BadArgument)) ++bad;
    if (!unrank_fails(3, v, 0, DrResult::BadArgument)) ++bad;
    if (!unrank_fails(v, v, kMax64, DrResult::BadArgument)) ++bad;
    if (!next_fails(0xB, v, 2, DrResult::BadArgument)) ++bad;
    if (!next_fails(kMax64, 3, v, DrResult::BadArgument)) ++bad;
    // null output: first, before the arguments
    if (dret_count(v, v, nullptr) != DrResult::NullArgument) ++bad;
    if (dret_rank(kMax64, v, v, nullptr) != DrResult::NullArgument) ++bad;
    if (dret_unrank(v, v, kMax64, nullptr) != DrResult::NullArgument) ++bad;
    if (dret_next(kMax64, v, v, nullptr) != DrResult::NullArgument) ++bad;
  }
  CHECK(bad == 0u);
  CHECK(dret_count(3, 2, nullptr) == DrResult::NullArgument);
  CHECK(dret_rank(0xB, 3, 2, nullptr) == DrResult::NullArgument);
  CHECK(dret_rank(0x1, 3, 2, nullptr) == DrResult::NullArgument);  // a bad mask too
  CHECK(dret_unrank(3, 2, 0, nullptr) == DrResult::NullArgument);
  CHECK(dret_unrank(3, 2, 99, nullptr) == DrResult::NullArgument);
  CHECK(dret_next(0xB, 3, 2, nullptr) == DrResult::NullArgument);
  CHECK(dret_next(0x1, 3, 2, nullptr) == DrResult::NullArgument);
  // the check order: BadArgument before BadMask, BadMask before the rest, RankTooLarge last
  CHECK(rank_fails(0, 25, 0, DrResult::BadArgument));
  CHECK(next_fails(0, 0, 25, DrResult::BadArgument));
  CHECK(rank_fails(1, 24, 24, DrResult::BadMask));
  CHECK(next_fails(1, 24, 24, DrResult::BadMask));
  CHECK(unrank_fails(24, 24, 1, DrResult::RankTooLarge));
  CHECK(unrank_fails(24, 24, kMax64, DrResult::RankTooLarge));
}

TEST_CASE("boundaries: n = 0, d = 0, d = 1, d = n, d above n, bits at 2n and above, n = 24 with bits at 48 and above", "[dret][F]") {
  // n = 0
  CHECK(count_is(0, 0, 1));
  CHECK(rank_is(0, 0, 0, 0));
  CHECK(unrank_is(0, 0, 0, 0));
  CHECK(next_fails(0, 0, 0, DrResult::NoNext));
  CHECK(unrank_fails(0, 0, 1, DrResult::RankTooLarge));
  for (u32 k = 1; k <= kN; ++k) {
    CHECK(count_is(0, k, 0));
    CHECK(rank_fails(0, 0, k, DrResult::BadMask));
    CHECK(next_fails(0, 0, k, DrResult::BadMask));
    CHECK(unrank_fails(0, k, 0, DrResult::RankTooLarge));
  }
  CHECK(rank_fails(1, 0, 0, DrResult::BadMask));
  CHECK(rank_fails(kMax64, 0, 0, DrResult::BadMask));
  CHECK(next_fails(1, 0, 0, DrResult::BadMask));
  u64 bad = 0;
  for (u32 n = 1; n <= kN; ++n) {
    const u64 all = (u64{1} << (2u * n)) - 1u;
    const u64 alt = 0x555555555555ULL & all;                     // ()()...()
    const u64 nest = (u64{1} << n) - 1u;                         // ((...))
    if (!count_is(n, 1, cnt(n, 1)) || !rank_is(nest, n, 1, 0) || !unrank_is(n, 1, 0, nest)) ++bad;
    if (!count_is(n, n, 1) || !rank_is(alt, n, n, 0) || !unrank_is(n, n, 0, alt) || !next_fails(alt, n, n, DrResult::NoNext)) ++bad;
    if (!ovalid(nest, n, 1) || !ovalid(alt, n, n)) ++bad;
    if (n >= 2u) {
      if (!count_is(n, n - 1u, n - 1u)) ++bad;
      if (!rank_fails(alt, n, n - 1u, DrResult::BadMask) || !rank_fails(nest, n, 2, DrResult::BadMask)) ++bad;
    }
    for (u32 k = n + 1u; k <= kN; ++k) {  // d above n: no word
      if (!count_is(n, k, 0) || !rank_fails(alt, n, k, DrResult::BadMask) || !rank_fails(nest, n, k, DrResult::BadMask)) ++bad;
      if (!next_fails(alt, n, k, DrResult::BadMask) || !unrank_fails(n, k, 0, DrResult::RankTooLarge)) ++bad;
    }
    // d = 0: no word for n >= 1
    if (!count_is(n, 0, 0) || !rank_fails(nest, n, 0, DrResult::BadMask) || !rank_fails(0, n, 0, DrResult::BadMask) || !unrank_fails(n, 0, 0, DrResult::RankTooLarge)) ++bad;
    // bits at 2n and above on a valid word
    for (u32 b = 2u * n; b < 64u; ++b) {
      if (!rank_fails(alt | (u64{1} << b), n, n, DrResult::BadMask) || !next_fails(alt | (u64{1} << b), n, n, DrResult::BadMask)) ++bad;
    }
    if (!rank_fails(alt | (kMax64 << (2u * n)), n, n, DrResult::BadMask)) ++bad;
  }
  CHECK(bad == 0u);
}

TEST_CASE("first, last and one before last of every positive pair; NoNext at every pair; zero-count pairs for every function", "[dret][F]") {
  u64 bad = 0, pairs = 0, lasts = 0, zeros = 0;
  for (u32 n = 0; n <= kN; ++n) {
    for (u32 k = 0; k <= kN; ++k) {
      const u64 N = cnt(n, k);
      if (N == 0u) {
        ++zeros;
        const u64 ms[5] = {0, kMax64, (u64{1} << (2u * n)) - 1u, 0x555555555555ULL, u64{1} << (2u * n)};
        for (u32 j = 0; j < 5u; ++j) {
          if (!rank_fails(ms[j], n, k, DrResult::BadMask)) ++bad;
          if (!next_fails(ms[j], n, k, DrResult::BadMask)) ++bad;
        }
        if (n >= 1u && k != 1u) {  // a valid word of the same n with a different return count
          if (!rank_fails(first_word(n, 1), n, k, DrResult::BadMask) || !next_fails(first_word(n, 1), n, k, DrResult::BadMask)) ++bad;
        }
        if (!count_is(n, k, 0)) ++bad;
        if (!unrank_fails(n, k, 0, DrResult::RankTooLarge) || !unrank_fails(n, k, 1, DrResult::RankTooLarge) || !unrank_fails(n, k, kMax64, DrResult::RankTooLarge)) ++bad;
        continue;
      }
      ++pairs;
      const u64 f = first_word(n, k), l = last_word(n, k);
      if (!ovalid(f, n, k) || !ovalid(l, n, k) || f > l) ++bad;
      if (!unrank_is(n, k, 0, f) || !rank_is(f, n, k, 0)) ++bad;
      if (!unrank_is(n, k, N - 1u, l) || !rank_is(l, n, k, N - 1u)) ++bad;
      if (!next_fails(l, n, k, DrResult::NoNext)) ++bad;
      ++lasts;
      if (N >= 2u) {
        const Carry cf = carry(f, n, k);
        if (!cf.has || !next_is(f, n, k, cf.next) || !rank_is(cf.next, n, k, 1) || !next_rank_is(f, n, k, 1)) ++bad;
        u64 ol = 0;
        if (dret_unrank(n, k, N - 2u, &ol) != DrResult::Ok || !ovalid(ol, n, k) || ol >= l) ++bad;
        if (!next_is(ol, n, k, l) || !rank_is(ol, n, k, N - 2u) || !next_rank_is(ol, n, k, N - 1u)) ++bad;
        const Carry co = carry(ol, n, k);
        if (!co.has || co.next != l) ++bad;
      } else if (f != l) {
        ++bad;
      }
      // RankTooLarge at count, count + 1, 2^64 - 1; bits at 2n and above on the last word
      if (!unrank_fails(n, k, N, DrResult::RankTooLarge) || !unrank_fails(n, k, N + 1u, DrResult::RankTooLarge) || !unrank_fails(n, k, kMax64, DrResult::RankTooLarge)) ++bad;
      if (!rank_fails(l | (u64{1} << (2u * n)), n, k, DrResult::BadMask) || !rank_fails(l | (u64{1} << 63), n, k, DrResult::BadMask)) ++bad;
      if (!next_fails(l | (u64{1} << (2u * n)), n, k, DrResult::BadMask) || !next_fails(f | (u64{1} << 63), n, k, DrResult::BadMask)) ++bad;
      if (!rank_fails(kMax64, n, k, DrResult::BadMask) || !next_fails(kMax64, n, k, DrResult::BadMask)) ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(pairs == kPositive);
  CHECK(lasts == kPositive);
  CHECK(zeros == kZero);
}

TEST_CASE("extent U: n 0 to 6, d 0 to 24, every mask below 2^(2n + 1)", "[dret][U]") { run_u(0, 6, 0, 24); }
TEST_CASE("extent U: n 7 to 8", "[dret][U]") { run_u(7, 8, 0, 24); }
TEST_CASE("extent U: n 9, d 0 to 12 (time-limit split, coverage unchanged)", "[dret][U]") { run_u(9, 9, 0, 12); }
TEST_CASE("extent U: n 9, d 13 to 24 (time-limit split, coverage unchanged)", "[dret][U]") { run_u(9, 9, 13, 24); }
TEST_CASE("extent U: bookkeeping, valid words by the depth-first walk and the digest", "[dret][U]") {
  run_u(0, 6, 0, 24);
  run_u(7, 8, 0, 24);
  run_u(9, 9, 0, 12);
  run_u(9, 9, 13, 24);
  CHECK(g_u.bad == 0u);
  CHECK(g_u.high == kUHigh);
  CHECK(g_u.neg == kUNeg);
  CHECK(g_u.fin == kUFin);
  CHECK(g_u.wrong == kUWrong);
  CHECK(g_u.valid == kUValid);
  CHECK(g_u.high + g_u.neg + g_u.fin + g_u.wrong + g_u.valid == 17476250u);  // 25 * sum over n 0..9 of 2^(2n + 1)
  CHECK(g_u9_masks[0] == 6815744u);                    // the n = 9 half d 0 to 12: 13 * 2^19
  CHECK(g_u9_masks[1] == 6291456u);                    // the n = 9 half d 13 to 24: 12 * 2^19
  CHECK(g_u9_masks[0] + g_u9_masks[1] == 13107200u);   // the halves add up to the whole n = 9 extent, 25 * 2^19
  CHECK(g_u9_dmask[0] == 8191u);                       // d 0 to 12
  CHECK(g_u9_dmask[1] == 33546240u);                   // d 13 to 24
  CHECK((g_u9_dmask[0] & g_u9_dmask[1]) == 0u);
  CHECK((g_u9_dmask[0] | g_u9_dmask[1]) == 33554431u);  // the halves cover all 25 d values
  CHECK(etally_matches(g_eu, kEU));
  u64 dg = kFnv0, words = 0, bad = 0;
  for (u32 n = 0; n <= kLimU; ++n) {
    for (u32 k = 0; k <= kN; ++k) {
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

TEST_CASE("extent B: walks n 10 to 12", "[dret][B]") { run_b(0); }
TEST_CASE("extent B: walks n 13 to 14", "[dret][B]") { run_b(1); }
TEST_CASE("extent B: walks n 15 to 16", "[dret][B]") { run_b(2); }
TEST_CASE("extent B: walks n 17 to 18", "[dret][B]") { run_b(3); }
TEST_CASE("extent B: walks n 19 to 20", "[dret][B]") { run_b(4); }
TEST_CASE("extent B: walks n 21 to 24", "[dret][B]") { run_b(5); }
TEST_CASE("extent B: bookkeeping, digests, the checked and unchecked counts", "[dret][B]") {
  for (u32 gi = 0; gi < kNG; ++gi) run_b(gi);
  u64 words = 0, pairs = 0, nc = 0, nu = 0, rc = 0, ru = 0, cases = 0;
  for (u32 gi = 0; gi < kNG; ++gi) {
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
  CHECK(pairs == 131u);
  CHECK(words == 3736431u);
  CHECK(cases + 131u == words);        // every word but the last of a pair has a successor
  CHECK(nc + nu == cases);
  CHECK(rc + ru == words);
  CHECK(nc == kBNextChecked);
  CHECK(nu == kBNextUnchecked);
  CHECK(rc == kBRoundTrips);
  CHECK(ru == words - kBRoundTrips);
  CHECK(g_top8_checked == kBTop8Extra);
}

TEST_CASE("extent C: 16 ranks for each pair with n above 9 and count above 300000", "[dret][C]") {
  u64 dg = kFnv0, bad = 0, ranks = 0, rej = 0;
  u32 pairs = 0;
  for (u32 n = 10; n <= kN; ++n) {
    for (u32 k = 0; k <= kN; ++k) {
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
        if (dret_unrank(n, k, r, &w) != DrResult::Ok || !ovalid(w, n, k) || !rank_is(w, n, k, r)) ++bad;
        const Carry c = carry(w, n, k);
        if (r + 1u < N) {
          if (!c.has || !next_is(w, n, k, c.next) || !next_rank_is(w, n, k, r + 1u)) ++bad;
        } else if (c.has || !next_fails(w, n, k, DrResult::NoNext)) {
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
// Extent D: per sampled rank three library calls. unrank gives w (golden chunk digest from the reference, plain validity scan); rank(w) must be the sampled rank; next(w) is compared with the
// library-free carry construction, must be valid and above w, and goes into the chunk digest, where the reference has unrank(r + 1). The last rank of every chunk also gets a direct call of rank on the library next
// output, which must be r + 1.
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
        if (dret_unrank(n, k, r, &w) != DrResult::Ok || !ovalid(w, n, k) || !rank_is(w, n, k, r)) ++bad;
        const Carry cc = carry(w, n, k);
        if (!cc.has || dret_next(w, n, k, &nx) != DrResult::Ok || nx != cc.next || !ovalid(nx, n, k) || nx <= w) ++bad;
        if (j == 999u && !rank_is(nx, n, k, r + 1u)) ++bad;  // the last rank of the chunk: rank(next(w)) = r + 1 by a direct call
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
TEST_CASE("extent D: pairs (24, 1) to (24, 5)", "[dret][D]") { run_d(0, 3); }
TEST_CASE("extent D: pairs (24, 8) to (23, 3)", "[dret][D]") { run_d(4, 7); }
TEST_CASE("extent D: pairs (23, 11) to (21, 10)", "[dret][D]") { run_d(8, 11); }
