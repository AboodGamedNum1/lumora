// Tests for core/av321. Evidence label: unit tests only. Expected digests come from tools/av321_ref.py (stdlib only); the in-test oracles use methods that differ from the library:
// a successor rule on the value list with a prefix rule (a prefix extends to a 321-avoiding word exactly when its unused values in increasing order after it create no 321: the state is the
// largest value that has a larger value before it), no counting; a direct triple test for the pattern 321 and the invalid-mask classes; lattice paths for the count (no Catalan sum, no
// division); ballot numbers from Pascal's triangle for the group sizes; and round trips.
// Digest: word-wise FNV-1a 64: h = (h ^ x) * 0x100000001B3, offset 0xCBF29CE484222325.
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "av321.h"

namespace {
using lumora::av321::A3Result;
using lumora::av321::av321_count;
using lumora::av321::av321_next;
using lumora::av321::av321_rank;
using lumora::av321::av321_unrank;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kSentinel = 0xDEADBEEFDEADBEEFull;
constexpr u64 kNoNextWord = 0xFFFFFFFFFFFFFFFFull;
constexpr u64 kFnvOff = 0xCBF29CE484222325ull;
constexpr u64 kFnvPrime = 0x100000001B3ull;
constexpr u64 kGold = 0x9E3779B97F4A7C15ull;
constexpr u64 kK16 = 35357670ull;
constexpr u64 kK15 = 9694845ull;
constexpr u64 kPart15 = 1938969ull;  // K_15 / 5
constexpr u64 kPart16 = 3535767ull;  // K_16 / 10

struct Dig {
  u64 h = kFnvOff;
  void put(u64 x) { h = (h ^ x) * kFnvPrime; }
};

// Failures are counted (a CHECK per word would be too slow, and Catch2 cannot take a chained comparison); each case ends with CHECK(b.n == 0u).
struct Bad {
  u64 n = 0u;
  u64 checks = 0u;
  void chk(bool ok) {
    ++checks;
    if (!ok) {
      ++n;
    }
  }
};

u64 rng_step(u64 x) {
  x ^= x << 13u;
  x ^= x >> 7u;
  x ^= x << 17u;
  return x;
}

A3Result do_count(u32 n, u64* out) { return av321_count(n, out); }
A3Result do_rank(u64 m, u32 n, u64* out) { return av321_rank(m, n, out); }
A3Result do_unrank(u32 n, u64 r, u64* out) { return av321_unrank(n, r, out); }
A3Result do_next(u64 m, u32 n, u64* out) { return av321_next(m, n, out); }

// K_n by lattice paths: w[s][h] is the number of paths with s steps left that go from height h down to 0 without going below 0. K_n = w[2n][0]. Every entry is at most K_36, no division.
u64 k_oracle(u32 n) {
  u64 w[73][38];
  for (u32 s = 0u; s <= 2u * n; ++s) {
    for (u32 h = 0u; h < 38u; ++h) {
      w[s][h] = 0u;
    }
  }
  w[0][0] = 1u;
  for (u32 s = 1u; s <= 2u * n; ++s) {
    for (u32 h = 0u; h < 37u && s + h <= 2u * n; ++h) {
      u64 v = w[s - 1u][h + 1u];
      if (h > 0u) {
        v += w[s - 1u][h - 1u];
      }
      w[s][h] = v;
    }
  }
  return w[2u * n][0];
}

u64 pack_p(const u32* p, u32 n) {
  u64 m = 0u;
  for (u32 i = 0u; i < n; ++i) {
    m = (m << 4u) | p[i];
  }
  return m;
}

void unpack_p(u64 m, u32 n, u32* p) {
  for (u32 i = 0u; i < n; ++i) {
    p[i] = static_cast<u32>((m >> (4u * (n - 1u - i))) & 15u);
  }
}

// True when the values p[0..n-1] contain positions i < j < k with p(i) > p(j) > p(k).
bool has321(const u32* p, u32 n) {
  for (u32 i = 0u; i < n; ++i) {
    for (u32 j = i + 1u; j < n; ++j) {
      if (p[i] > p[j]) {
        for (u32 k = j + 1u; k < n; ++k) {
          if (p[j] > p[k]) {
            return true;
          }
        }
      }
    }
  }
  return false;
}

// Test-side classification by first failing property: 'V' valid, 'A' a bit at 4n or above, 'B' a value at or above n, 'C' a repeated value (all values below n), 'D' a permutation with a
// 321 pattern (found by the triple test).
char classify(u64 m, u32 n) {
  if (n < 16u && (m >> (4u * n)) != 0u) {
    return 'A';
  }
  u32 p[16];
  unpack_p(m, n, p);
  for (u32 i = 0u; i < n; ++i) {
    if (p[i] >= n) {
      return 'B';
    }
  }
  for (u32 i = 0u; i < n; ++i) {
    for (u32 j = i + 1u; j < n; ++j) {
      if (p[i] == p[j]) {
        return 'C';
      }
    }
  }
  return has321(p, n) ? 'D' : 'V';
}

// The prefix rule. State of a prefix p[0..len-1]: lq1 = 1 + the largest value that has a larger value before it in the prefix (0 when none), used = the mask of its values. A value x can
// follow when it is unused, x >= lq1 (a smaller value would end a pattern 321 with the larger value before it and that value), and after the step no unused value is below the new lq1
// (the unused values come later in increasing order, and one of them below the new lq1 would end a pattern 321).
struct Pre {
  u32 lq1 = 0u;
  u32 used = 0u;
};

// The state after appending x to the prefix p[0..len-1] in state s (x not checked).
Pre push_state(const u32* p, u32 len, Pre s, u32 x) {
  Pre t = s;
  for (u32 q = 0u; q < len; ++q) {
    if (p[q] > x) {
      if (x + 1u > t.lq1) {
        t.lq1 = x + 1u;
      }
      break;
    }
  }
  t.used |= 1u << x;
  return t;
}

bool can_follow(const u32* p, u32 len, u32 n, Pre s, u32 x) {
  if (((s.used >> x) & 1u) != 0u || x < s.lq1) {
    return false;
  }
  const Pre t = push_state(p, len, s, x);
  const u32 full = (1u << n) - 1u;
  const u32 unused = full & ~t.used;
  return (unused & ((1u << t.lq1) - 1u)) == 0u;
}

Pre state_of(const u32* p, u32 len) {
  Pre s;
  for (u32 i = 0u; i < len; ++i) {
    s = push_state(p, i, s, p[i]);
  }
  return s;
}

// Completes the prefix p[0..len-1] (a prefix that can be completed): every position takes the smallest (or largest) value that can follow.
void fill_from(u32 n, u32* p, u32 len, bool largest) {
  Pre s = state_of(p, len);
  for (u32 j = len; j < n; ++j) {
    bool have = false;
    u32 best = 0u;
    for (u32 x = 0u; x < n; ++x) {
      if (!can_follow(p, j, n, s, x)) {
        continue;
      }
      if (!have || largest) {
        best = x;
        have = true;
        if (!largest) {
          break;
        }
      }
    }
    p[j] = best;
    s = push_state(p, j, s, best);
  }
}

// Successor with the prefix states kept: pre[i] is the state of the prefix p[0..i-1] (valid for i up to n). The rightmost position that can take a larger value, then every later position the
// smallest value that can follow; pre is updated from that position on. False for the last word (p and pre unchanged).
bool succ_cached(u32 n, u32* p, Pre* pre) {
  for (u32 s = 0u; s < n; ++s) {
    const u32 i = n - 1u - s;
    for (u32 x = p[i] + 1u; x < n; ++x) {
      if (!can_follow(p, i, n, pre[i], x)) {
        continue;
      }
      p[i] = x;
      pre[i + 1u] = push_state(p, i, pre[i], x);
      for (u32 j = i + 1u; j < n; ++j) {
        u32 y = 0u;
        while (!can_follow(p, j, n, pre[j], y)) {
          ++y;
        }
        p[j] = y;
        pre[j + 1u] = push_state(p, j, pre[j], y);
      }
      return true;
    }
  }
  return false;
}

void init_pre(u32 n, const u32* p, Pre* pre) {
  pre[0] = Pre();
  for (u32 i = 0u; i < n; ++i) {
    pre[i + 1u] = push_state(p, i, pre[i], p[i]);
  }
}

// Stateless successor on the value list. False for the last word.
bool succ_oracle(u32 n, u32* p) {
  Pre pre[17];
  init_pre(n, p, pre);
  return succ_cached(n, p, pre);
}

// A random avoider: at every position a candidate of the prefix rule drawn with the xorshift stream (not uniform over the words). Mirrors random_avoider of the reference.
void random_avoider(u32 n, u64& rng, u32* p) {
  Pre s;
  for (u32 j = 0u; j < n; ++j) {
    u32 c[16];
    u32 cn = 0u;
    for (u32 x = 0u; x < n; ++x) {
      if (can_follow(p, j, n, s, x)) {
        c[cn] = x;
        ++cn;
      }
    }
    rng = rng_step(rng);
    p[j] = c[rng % cn];
    s = push_state(p, j, s, p[j]);
  }
}

void random_perm(u32 n, u64& rng, u32* t) {
  for (u32 i = 0u; i < n; ++i) {
    t[i] = i;
  }
  for (u32 q = 1u; q < n; ++q) {
    const u32 i = n - q;
    rng = rng_step(rng);
    const u32 j = static_cast<u32>(rng % (i + 1u));
    const u32 tmp = t[i];
    t[i] = t[j];
    t[j] = tmp;
  }
}

void expect_count(Bad& b, u32 n, A3Result res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_count(n, &v) == res);
  b.chk(v == want);
}
void expect_rank(Bad& b, u64 m, u32 n, A3Result res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_rank(m, n, &v) == res);
  b.chk(v == want);
}
void expect_unrank(Bad& b, u32 n, u64 r, A3Result res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_unrank(n, r, &v) == res);
  b.chk(v == want);
}
void expect_next(Bad& b, u64 m, u32 n, A3Result res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_next(m, n, &v) == res);
  b.chk(v == want);
}

// Digests and counts from tools/av321_ref.py.
constexpr u64 kCountGold = 0xA89BA63C5440229Bull;
constexpr u64 kExhGold[15] = {0xF7CD76F84B148E60ull, 0xF7CD76F84B148E60ull, 0x2F2607E798AA9AB1ull, 0x9AEE1888A5ACEA26ull, 0x61EFB7887322E4D6ull, 0x261141AB0AA41DBCull, 0xABEB471FBD0AB393ull, 0x5661CD72DEA8525Aull, 0x9ECE07FA09134F80ull, 0x0EC31D2AB1FA4406ull, 0x4135314E26077990ull, 0x5ED1206440303E50ull, 0x52B9EACAD83C4F00ull, 0xF1058497ED8C3C04ull, 0xA51E057F2ECF837Bull};
constexpr u64 kExh15Gold[5] = {0xF4A866F67A10C277ull, 0x554AD8BE39952403ull, 0xA189AF3B1BA42DC4ull, 0x3D6370558566D852ull, 0xF5CF4622B76F6B4Eull};
constexpr u64 kExh16Gold[10] = {0x26BBD3C9F4C2FDD6ull, 0xE29D0964BEC7FBC4ull, 0xD82B376E34ED8D09ull, 0xC42D289DC73A6262ull, 0xBFBF92509227BDA4ull, 0xAA5B2672785A3EF3ull, 0x833D9C38E683C5FFull, 0xB50CC8A7A74EA86Aull, 0x8A3DC1968D8F31E4ull, 0xB2B75A0650EB7D50ull};
constexpr u64 kSampleGold[17] = {0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0xFEA1FFEE84AB7068ull, 0x0F26E1AF84DF3B04ull, 0x317776425C309226ull, 0x868DDE9A9F946BC9ull, 0xB4B2F616AC636950ull, 0x27E8C7EABD3011B6ull, 0x841C827DC63BC762ull, 0x09A1FDFA438D1705ull, 0x64657A20E613F3A0ull, 0xC82734AD841E9269ull, 0xA82977E81DA92729ull, 0xEE9D6DC6F629C07Eull};
constexpr u64 kWindowGold[17] = {0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0xC3F2C5EFE70FE182ull, 0x86C1717A5CC207F7ull, 0x22D025B1E026D54Cull, 0xFF929ED58959A867ull};
constexpr u64 kAnchorGold[17] = {0x0ull, 0x0ull, 0xC59559C9AEE2F205ull, 0x3210460C93D42A86ull, 0xBA0A371908A4B150ull, 0xF198EDC39BAC996Bull, 0x0D245A351AC3AAC1ull, 0x206E57EC003DACF6ull, 0x2A7B199A111B1A9Cull, 0x53C369DE3F0E2D8Bull, 0x1E65FDD0E6B4AEDBull, 0x17A1490B7F4F2109ull, 0xF87631EA73C1574Full, 0x72A8F60A06987523ull, 0x93FDA9CAF32B6BF3ull, 0x90C3AC3E24C6AC52ull, 0x13CDD57DB7617E0Cull};
constexpr u64 kAnchorCount[17] = {0u, 0u, 4u, 12u, 16u, 20u, 24u, 28u, 32u, 36u, 40u, 44u, 48u, 52u, 56u, 60u, 64u};
constexpr u64 kBoundaryGold[17] = {0x241599DB5DFB2158ull, 0x6A150A9201869F35ull, 0xE614F77DBE909844ull, 0x78AA0F4F967A7493ull, 0x4607815E7318495Cull, 0x3ED6AB7046885167ull, 0x9345C1B83989745Dull, 0x1784193ACBEC13D4ull, 0x14BE3D79D09ABD2Full, 0x2649265919405F4Bull, 0x90BCA122FC0EF40Full, 0xD1F062708832751Full, 0x73BB42BB02F87384ull, 0x873D7880596ADD28ull, 0x589D5142FF5430FDull, 0x43256AD87B94B6F5ull, 0x2CEAF282D36411A0ull};
constexpr u64 kBoundaryWords[17] = {3u, 4u, 9u, 15u, 19u, 23u, 27u, 31u, 35u, 39u, 43u, 47u, 51u, 55u, 59u, 63u, 67u};
constexpr u64 kBoundaryDistinct[17] = {1u, 1u, 2u, 5u, 8u, 11u, 14u, 17u, 20u, 23u, 26u, 29u, 32u, 35u, 38u, 41u, 44u};
// Class counts of the masks below 16^n, n = 0 to 6: valid, B (a value not below n), C (a repeated value), D (a permutation with 321).
constexpr u64 kClassCount[7][4] = {{1u, 0u, 0u, 0u}, {1u, 15u, 0u, 0u}, {2u, 252u, 2u, 0u}, {5u, 4069u, 21u, 1u}, {14u, 65280u, 232u, 10u}, {42u, 1045451u, 3005u, 78u}, {132u, 16730560u, 45936u, 588u}};
// Attempts and distinct masks per class (A, B, C, D, E) and n = 0 to 16 (index n); the reference replays the same generator (tools/av321_ref.py constructed).
constexpr u64 kAttempts[5][17] = {{240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 0u}, {0u, 900u, 840u, 780u, 720u, 660u, 600u, 540u, 480u, 420u, 360u, 300u, 240u, 180u, 120u, 60u, 0u}, {0u, 0u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u}, {0u, 0u, 0u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}, {0u, 0u, 0u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}};
constexpr u64 kDistinct[5][17] = {{102u, 98u, 108u, 120u, 138u, 169u, 173u, 199u, 195u, 207u, 217u, 208u, 210u, 214u, 208u, 209u, 0u}, {0u, 15u, 56u, 169u, 360u, 495u, 510u, 504u, 416u, 413u, 342u, 285u, 236u, 177u, 114u, 60u, 0u}, {0u, 0u, 2u, 18u, 77u, 154u, 188u, 232u, 227u, 226u, 231u, 230u, 236u, 236u, 239u, 238u, 238u}, {0u, 0u, 0u, 1u, 10u, 44u, 59u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}, {0u, 0u, 0u, 1u, 10u, 31u, 52u, 55u, 57u, 58u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}};
constexpr u64 kConstructedGold[17] = {0x39AF229731C2B4D4ull, 0x1B1D4953A76DC7E5ull, 0x625F79269E530AB2ull, 0xFC38A48DD35A5060ull, 0x3C4AF18AD46CFAF8ull, 0x37662986CD4E5398ull, 0xC8403A8A0259195Dull, 0x16DE0F2AACF47585ull, 0xD31C372B21E2CEA0ull, 0x4297316F1A1E0E1Eull, 0x76DD552F29CB6C68ull, 0xDA871E844DF2214Dull, 0x3F653F112436373Full, 0x6524AF69B3123C37ull, 0x85E747053ABE89E0ull, 0xCC79751C6C6BF170ull, 0x9A41BEE67D625D36ull};

// The words with the ranks lo to hi - 1 of the n-element words, in order: the word at lo is the library unrank (its correctness rests on the digest from the reference); then at every rank
// unrank equals the word, rank equals the rank, next equals the successor of the oracle (NoNext after the last word, where the oracle has no successor); one digest of the words
// (and the NoNext word when the run ends at the last word) against the reference. Returns the number of words checked.
u64 run_range(Bad& b, u32 n, u64 lo, u64 hi, u64 gold) {
  u64 total = 0u;
  b.chk(do_count(n, &total) == A3Result::Ok);
  u64 w0 = kSentinel;
  b.chk(do_unrank(n, lo, &w0) == A3Result::Ok);
  u32 p[16];
  unpack_p(w0, n, p);
  Pre pre[17];
  init_pre(n, p, pre);
  Dig d;
  u64 r = lo;
  while (r < hi) {
    const u64 m = pack_p(p, n);
    u64 v = kSentinel;
    b.chk(do_unrank(n, r, &v) == A3Result::Ok);
    b.chk(v == m);
    u64 rr = kSentinel;
    b.chk(do_rank(m, n, &rr) == A3Result::Ok);
    b.chk(rr == r);
    d.put(m);
    const bool more = succ_cached(n, p, pre);
    u64 nx = kSentinel;
    const A3Result res = do_next(m, n, &nx);
    if (more) {
      b.chk(res == A3Result::Ok);
      b.chk(nx == pack_p(p, n));
      b.chk(r + 1u < total);
    } else {
      b.chk(res == A3Result::NoNext);
      b.chk(nx == kSentinel);
      b.chk(r + 1u == total);
      d.put(kNoNextWord);
      ++r;
      break;
    }
    if (b.n != 0u) {
      break;
    }
    ++r;
  }
  b.chk(r == hi);
  b.chk(d.h == gold);
  return r - lo;
}

// The same range checked by stream consistency, for n = 15 and 16 (no per-word oracle): the word at lo is the library unrank; at every rank r the word w is the unrank of r (carried from the step
// before), rank(w) = r, next(w) = unrank(r + 1), NoNext (output untouched) at the last word; one digest of the words (and the NoNext word at the end) against the reference. Returns the words checked.
u64 run_stream(Bad& b, u32 n, u64 lo, u64 hi, u64 gold) {
  u64 total = 0u;
  b.chk(do_count(n, &total) == A3Result::Ok);
  u64 w = kSentinel;
  b.chk(do_unrank(n, lo, &w) == A3Result::Ok);
  Dig d;
  u64 r = lo;
  while (r < hi) {
    u64 rr = kSentinel;
    b.chk(do_rank(w, n, &rr) == A3Result::Ok);
    b.chk(rr == r);
    d.put(w);
    u64 nx = kSentinel;
    const A3Result res = do_next(w, n, &nx);
    if (r + 1u < total) {
      u64 u = kSentinel;
      b.chk(do_unrank(n, r + 1u, &u) == A3Result::Ok);
      b.chk(res == A3Result::Ok);
      b.chk(nx == u);
      w = u;
    } else {
      b.chk(res == A3Result::NoNext);
      b.chk(nx == kSentinel);
      d.put(kNoNextWord);
      ++r;
      break;
    }
    if (b.n != 0u) {
      break;
    }
    ++r;
  }
  b.chk(r == hi);
  b.chk(d.h == gold);
  return r - lo;
}

u64 sample_rank(u32 n, u32 k) {
  u64 kn = 0u;
  do_count(n, &kn);
  return (static_cast<u64>(k) * kGold) % kn;
}

void run_samples(Bad& b, u32 n) {
  Dig d;
  for (u32 k = 0u; k < 2000u; ++k) {
    const u64 r = sample_rank(n, k);
    u64 m = kSentinel;
    b.chk(do_unrank(n, r, &m) == A3Result::Ok);
    u64 rr = kSentinel;
    b.chk(do_rank(m, n, &rr) == A3Result::Ok);
    b.chk(rr == r);
    b.chk(classify(m, n) == 'V');
    u32 q[16];
    unpack_p(m, n, q);
    const bool more = succ_oracle(n, q);
    u64 nx = kSentinel;
    const A3Result res = do_next(m, n, &nx);
    if (more) {
      b.chk(res == A3Result::Ok);
      b.chk(nx == pack_p(q, n));
      u64 r2 = kSentinel;
      b.chk(do_rank(nx, n, &r2) == A3Result::Ok);
      b.chk(r2 == r + 1u);
    } else {
      b.chk(res == A3Result::NoNext);
      b.chk(nx == kSentinel);
    }
    d.put(r);
    d.put(m);
    d.put(more ? nx : kNoNextWord);
  }
  b.chk(d.h == kSampleGold[n]);
}

// 32 of the sampled ranks, from each the word at the rank and its 63 successors (the successor of the oracle; the library next and rank must agree at every step).
void run_windows(Bad& b, u32 n) {
  Dig d;
  for (u32 k = 0u; k < 32u; ++k) {
    const u64 r = sample_rank(n, k);
    d.put(r);
    u64 m = kSentinel;
    b.chk(do_unrank(n, r, &m) == A3Result::Ok);
    for (u32 j = 0u; j < 64u; ++j) {
      u64 rr = kSentinel;
      b.chk(do_rank(m, n, &rr) == A3Result::Ok);
      b.chk(rr == r + j);
      d.put(m);
      u32 q[16];
      unpack_p(m, n, q);
      const bool more = succ_oracle(n, q);
      u64 nx = kSentinel;
      const A3Result res = do_next(m, n, &nx);
      if (!more) {
        b.chk(res == A3Result::NoNext);
        d.put(kNoNextWord);
        break;
      }
      b.chk(res == A3Result::Ok);
      b.chk(nx == pack_p(q, n));
      m = nx;
    }
  }
  b.chk(d.h == kWindowGold[n]);
}

// Ballot numbers by Pascal's triangle: the completions of a state with r positions left and s unused values below the maximum are (s + 1) / (r + 1) * C(2r - s, r), 0 for s above r. The
// division is exact. Independent of the library's recurrence. C(32, 16) = 601080390 is the largest binomial used.
u64 ballot(u32 r, u32 s) {
  if (s > r) {
    return 0u;
  }
  u64 c[33][33];
  for (u32 i = 0u; i <= 2u * r; ++i) {
    c[i][0] = 1u;
    for (u32 j = 1u; j <= i; ++j) {
      c[i][j] = c[i - 1u][j - 1u] + (j < i ? c[i - 1u][j] : 0u);
    }
  }
  return (static_cast<u64>(s) + 1u) * c[2u * r - s][r] / (static_cast<u64>(r) + 1u);
}

// The completions of a prefix that can be completed: r = n - len positions left, s = the unused values below the largest value of the prefix.
u64 comp_oracle(const u32* p, u32 len, u32 n) {
  u32 big = 0u;
  u32 used = 0u;
  for (u32 i = 0u; i < len; ++i) {
    if (p[i] > big) {
      big = p[i];
    }
    used |= 1u << p[i];
  }
  u32 s = 0u;
  for (u32 v = 0u; v < big; ++v) {
    if (((used >> v) & 1u) == 0u) {
      ++s;
    }
  }
  return ballot(n - len, s);
}

// The anchors: the first and the last word of every p(0) group and of every p(1) group inside the first and the last p(0) group. The words come from the prefix rule (smallest and largest
// completion of the prefix), the ranks from the group sizes (ballot numbers). Mirrors anchors of the reference.
struct Anchor {
  u64 rank;
  u64 word;
};

u32 make_anchors(u32 n, Anchor* out) {
  u32 cnt = 0u;
  u64 start = 0u;
  for (u32 v = 0u; v < n; ++v) {
    u32 p[16];
    p[0] = v;
    const u64 size = comp_oracle(p, 1u, n);
    fill_from(n, p, 1u, false);
    out[cnt++] = Anchor{start, pack_p(p, n)};
    p[0] = v;
    fill_from(n, p, 1u, true);
    out[cnt++] = Anchor{start + size - 1u, pack_p(p, n)};
    start += size;
  }
  if (n >= 3u) {
    for (u32 side = 0u; side < 2u; ++side) {
      const u32 v = side == 0u ? 0u : n - 1u;
      u64 gstart = 0u;
      for (u32 a = 0u; a < v; ++a) {
        u32 pa[16];
        pa[0] = a;
        gstart += comp_oracle(pa, 1u, n);
      }
      u64 pos = 0u;
      for (u32 x = 0u; x < n; ++x) {
        u32 p[16];
        p[0] = v;
        if (x == v) {
          continue;
        }
        Pre s;
        s = push_state(p, 0u, s, v);
        if (!can_follow(p, 1u, n, s, x)) {
          continue;
        }
        p[1] = x;
        const u64 size = comp_oracle(p, 2u, n);
        fill_from(n, p, 2u, false);
        out[cnt++] = Anchor{gstart + pos, pack_p(p, n)};
        p[0] = v;
        p[1] = x;
        fill_from(n, p, 2u, true);
        out[cnt++] = Anchor{gstart + pos + size - 1u, pack_p(p, n)};
        pos += size;
      }
    }
  }
  return cnt;
}

TEST_CASE("av321 header examples", "[av321]") {
  Bad b;
  expect_count(b, 0u, A3Result::Ok, 1u);
  expect_count(b, 1u, A3Result::Ok, 1u);
  expect_count(b, 2u, A3Result::Ok, 2u);
  expect_count(b, 3u, A3Result::Ok, 5u);
  expect_count(b, 4u, A3Result::Ok, 14u);
  expect_count(b, 5u, A3Result::Ok, 42u);
  expect_count(b, 10u, A3Result::Ok, 16796u);
  expect_count(b, 12u, A3Result::Ok, 208012u);
  expect_count(b, 16u, A3Result::Ok, 35357670u);
  expect_count(b, 20u, A3Result::Ok, 6564120420ull);
  expect_count(b, 35u, A3Result::Ok, 3116285494907301262ull);
  expect_count(b, 36u, A3Result::Ok, 11959798385860453492ull);
  expect_count(b, 37u, A3Result::TooLarge, kSentinel);
  expect_count(b, 4294967295u, A3Result::TooLarge, kSentinel);

  expect_rank(b, 0x01u, 2u, A3Result::Ok, 0u);
  expect_rank(b, 0x10u, 2u, A3Result::Ok, 1u);
  const u64 m3[5] = {0x012u, 0x021u, 0x102u, 0x120u, 0x201u};
  for (u32 i = 0u; i < 5u; ++i) {
    expect_rank(b, m3[i], 3u, A3Result::Ok, i);
    expect_unrank(b, 3u, i, A3Result::Ok, m3[i]);
  }
  const u64 m4[14] = {0x0123u, 0x0132u, 0x0213u, 0x0231u, 0x0312u, 0x1023u, 0x1032u, 0x1203u, 0x1230u, 0x1302u, 0x2013u, 0x2031u, 0x2301u, 0x3012u};
  for (u32 i = 0u; i < 14u; ++i) {
    expect_rank(b, m4[i], 4u, A3Result::Ok, i);
    expect_unrank(b, 4u, i, A3Result::Ok, m4[i]);
  }
  expect_rank(b, 0x12043u, 5u, A3Result::Ok, 20u);
  expect_rank(b, 0x01234u, 5u, A3Result::Ok, 0u);
  expect_rank(b, 0x40123u, 5u, A3Result::Ok, 41u);
  expect_rank(b, 0x14560728B3D9EACFull, 16u, A3Result::Ok, 17678835u);
  expect_rank(b, 0x0123456789ABCDEFull, 16u, A3Result::Ok, 0u);
  expect_rank(b, 0xF0123456789ABCDEull, 16u, A3Result::Ok, 35357669u);
  expect_rank(b, 0u, 0u, A3Result::Ok, 0u);
  expect_rank(b, 0u, 1u, A3Result::Ok, 0u);
  expect_rank(b, 0x1u, 1u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x210u, 3u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x3102u, 4u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x2103u, 4u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x1000u, 3u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x1123u, 4u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x1034u, 4u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x1u, 0u, A3Result::BadMask, kSentinel);

  expect_unrank(b, 5u, 20u, A3Result::Ok, 0x12043u);
  expect_unrank(b, 6u, 100u, A3Result::Ok, 0x230415u);
  expect_unrank(b, 8u, 1000u, A3Result::Ok, 0x23016457u);
  expect_unrank(b, 10u, 10000u, A3Result::Ok, 0x2015348967ull);
  expect_unrank(b, 12u, 100000u, A3Result::Ok, 0x134670295B8Aull);
  expect_unrank(b, 14u, 1000000u, A3Result::Ok, 0x12067345CD89ABull);
  expect_unrank(b, 16u, 1000000u, A3Result::Ok, 0x0134289567EFABCDull);
  expect_unrank(b, 16u, 17678835u, A3Result::Ok, 0x14560728B3D9EACFull);
  expect_unrank(b, 16u, 0u, A3Result::Ok, 0x0123456789ABCDEFull);
  expect_unrank(b, 16u, 1u, A3Result::Ok, 0x0123456789ABCDFEull);
  expect_unrank(b, 16u, 35357669u, A3Result::Ok, 0xF0123456789ABCDEull);
  expect_unrank(b, 0u, 0u, A3Result::Ok, 0u);
  expect_unrank(b, 1u, 0u, A3Result::Ok, 0u);
  expect_unrank(b, 4u, 14u, A3Result::RankTooLarge, kSentinel);
  expect_unrank(b, 1u, 1u, A3Result::RankTooLarge, kSentinel);
  expect_unrank(b, 0u, 1u, A3Result::RankTooLarge, kSentinel);

  expect_next(b, 0x012u, 3u, A3Result::Ok, 0x021u);
  expect_next(b, 0x021u, 3u, A3Result::Ok, 0x102u);
  expect_next(b, 0x102u, 3u, A3Result::Ok, 0x120u);
  expect_next(b, 0x120u, 3u, A3Result::Ok, 0x201u);
  expect_next(b, 0x201u, 3u, A3Result::NoNext, kSentinel);
  expect_next(b, 0x0123u, 4u, A3Result::Ok, 0x0132u);
  expect_next(b, 0x0132u, 4u, A3Result::Ok, 0x0213u);
  expect_next(b, 0x2301u, 4u, A3Result::Ok, 0x3012u);
  expect_next(b, 0x3012u, 4u, A3Result::NoNext, kSentinel);
  expect_next(b, 0x01u, 2u, A3Result::Ok, 0x10u);
  expect_next(b, 0x10u, 2u, A3Result::NoNext, kSentinel);
  expect_next(b, 0x0123456789ABCDEFull, 16u, A3Result::Ok, 0x0123456789ABCDFEull);
  expect_next(b, 0xEF0123456789ABCDull, 16u, A3Result::Ok, 0xF0123456789ABCDEull);
  expect_next(b, 0xF0123456789ABCDEull, 16u, A3Result::NoNext, kSentinel);
  expect_next(b, 0u, 1u, A3Result::NoNext, kSentinel);
  expect_next(b, 0u, 0u, A3Result::NoNext, kSentinel);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 count against lattice paths and the reference digest", "[av321]") {
  Bad b;
  Dig d;
  for (u32 n = 0u; n <= 36u; ++n) {
    u64 v = kSentinel;
    b.chk(do_count(n, &v) == A3Result::Ok);
    b.chk(v == k_oracle(n));
    d.put(v);
  }
  b.chk(d.h == kCountGold);
  // Counting-free: the words of n elements counted by walking the successor rule from the first word, n = 0 to 12.
  for (u32 n = 0u; n <= 12u; ++n) {
    u32 p[16];
    fill_from(n, p, 0u, false);
    u64 steps = 1u;
    while (succ_oracle(n, p)) {
      ++steps;
    }
    u64 v = kSentinel;
    b.chk(do_count(n, &v) == A3Result::Ok);
    b.chk(v == steps);
  }
  expect_count(b, 37u, A3Result::TooLarge, kSentinel);
  expect_count(b, 38u, A3Result::TooLarge, kSentinel);
  expect_count(b, 4294967295u, A3Result::TooLarge, kSentinel);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 0 to 13", "[av321]") {
  Bad b;
  u64 words = 0u;
  for (u32 n = 0u; n <= 13u; ++n) {
    u64 total = 0u;
    do_count(n, &total);
    words += run_range(b, n, 0u, total, kExhGold[n]);
  }
  b.chk(words == 1033412u);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 14", "[av321]") {
  Bad b;
  b.chk(run_range(b, 14u, 0u, 2674440u, kExhGold[14]) == 2674440u);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 15 first fifth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 15u, 0u * kPart15, (1u * kPart15), kExh15Gold[0]) == kPart15);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 15 second fifth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 15u, 1u * kPart15, (2u * kPart15), kExh15Gold[1]) == kPart15);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 15 third fifth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 15u, 2u * kPart15, (3u * kPart15), kExh15Gold[2]) == kPart15);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 15 fourth fifth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 15u, 3u * kPart15, (4u * kPart15), kExh15Gold[3]) == kPart15);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 15 fifth fifth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 15u, 4u * kPart15, kK15, kExh15Gold[4]) == kPart15);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 first tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 0u * kPart16, 1u * kPart16, kExh16Gold[0]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 second tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 1u * kPart16, 2u * kPart16, kExh16Gold[1]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 third tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 2u * kPart16, 3u * kPart16, kExh16Gold[2]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 fourth tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 3u * kPart16, 4u * kPart16, kExh16Gold[3]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 fifth tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 4u * kPart16, 5u * kPart16, kExh16Gold[4]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 sixth tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 5u * kPart16, 6u * kPart16, kExh16Gold[5]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 seventh tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 6u * kPart16, 7u * kPart16, kExh16Gold[6]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 eighth tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 7u * kPart16, 8u * kPart16, kExh16Gold[7]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 ninth tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 8u * kPart16, 9u * kPart16, kExh16Gold[8]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 exhaustive n 16 last tenth", "[av321]") {
  Bad b;
  b.chk(run_stream(b, 16u, 9u * kPart16, kK16, kExh16Gold[9]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 invalid masks exhaustive n 0 to 6", "[av321]") {
  Bad b;
  for (u32 n = 0u; n <= 6u; ++n) {
    const u64 total = 1ull << (4u * n);
    u64 kn = 0u;
    do_count(n, &kn);
    u64 cnt[4] = {0u, 0u, 0u, 0u};
    u64 vcount = 0u;
    bool have_prev = false;
    A3Result prev_res = A3Result::Ok;
    u64 prev_nx = kSentinel;
    for (u64 m = 0u; m < total; ++m) {
      const char c = classify(m, n);
      u64 rk = kSentinel;
      u64 nx = kSentinel;
      const A3Result rres = do_rank(m, n, &rk);
      const A3Result nres = do_next(m, n, &nx);
      if (c == 'V') {
        b.chk(rres == A3Result::Ok);
        b.chk(rk == vcount);
        if (have_prev) {
          b.chk(prev_res == A3Result::Ok);
          b.chk(prev_nx == m);
        }
        have_prev = true;
        prev_res = nres;
        prev_nx = nx;
        ++vcount;
      } else {
        b.chk(rres == A3Result::BadMask);
        b.chk(rk == kSentinel);
        b.chk(nres == A3Result::BadMask);
        b.chk(nx == kSentinel);
        ++cnt[c == 'B' ? 0u : (c == 'C' ? 1u : 2u)];
      }
      if (b.n != 0u) {
        break;
      }
    }
    b.chk(vcount == kn);
    b.chk(vcount == kClassCount[n][0]);
    b.chk(cnt[0] == kClassCount[n][1]);
    b.chk(cnt[1] == kClassCount[n][2]);
    b.chk(cnt[2] == kClassCount[n][3]);
    b.chk(vcount + cnt[0] + cnt[1] + cnt[2] == total);
    b.chk(prev_res == A3Result::NoNext);
    b.chk(prev_nx == kSentinel);
  }
  CHECK(b.n == 0u);
}

// The constructed invalid masks for n = 0 to 16 (class A: a bit at 4n or above on a valid low part, n below 16; B: a value not below n, n from 1 to 15; C: a repeated value, n from 2; D: a
// permutation with 321, n from 3; E: a random avoider with two values swapped so that it has 321, n from 3). One xorshift stream for all n, mirrored by the reference (constructed).
TEST_CASE("av321 invalid classes by construction n 0 to 16", "[av321]") {
  Bad b;
  u64 rng = 0x2545F4914F6CDD1Dull;
  for (u32 n = 0u; n <= 16u; ++n) {
    std::vector<u64> sets[5];
    for (u32 round = 0u; round < 60u; ++round) {
      u32 p[16];
      random_avoider(n, rng, p);
      const u64 base = pack_p(p, n);
      b.chk(classify(base, n) == 'V');
      if (n < 16u) {
        const u32 sh = 4u * n;
        rng = rng_step(rng);
        sets[0].push_back(base | (1ull << (sh + static_cast<u32>(rng % (64u - sh)))));
        sets[0].push_back(base | ((~0ull >> sh) << sh));
        sets[0].push_back(base | (1ull << 63u));
        rng = rng_step(rng);
        sets[0].push_back(base | (((rng | 1ull) >> sh) << sh) | (1ull << sh));
      }
      if (n >= 1u) {
        rng = rng_step(rng);
        const u32 j = static_cast<u32>(rng % n);
        for (u32 v = n; v < 16u; ++v) {
          u32 t[16];
          for (u32 i = 0u; i < n; ++i) {
            t[i] = p[i];
          }
          t[j] = v;
          sets[1].push_back(pack_p(t, n));
        }
      }
      if (n >= 2u) {
        for (u32 q = 0u; q < 4u; ++q) {
          rng = rng_step(rng);
          const u32 a = static_cast<u32>(rng % n);
          rng = rng_step(rng);
          const u32 c0 = static_cast<u32>(rng % (n - 1u));
          const u32 c = c0 >= a ? c0 + 1u : c0;
          u32 t[16];
          for (u32 i = 0u; i < n; ++i) {
            t[i] = p[i];
          }
          t[a] = p[c];
          sets[2].push_back(pack_p(t, n));
        }
      }
      if (n >= 3u) {
        for (;;) {
          u32 t[16];
          random_perm(n, rng, t);
          if (has321(t, n)) {
            sets[3].push_back(pack_p(t, n));
            break;
          }
        }
        for (;;) {
          u32 t[16];
          random_avoider(n, rng, t);
          rng = rng_step(rng);
          const u32 i = static_cast<u32>(rng % n);
          rng = rng_step(rng);
          const u32 j0 = static_cast<u32>(rng % (n - 1u));
          const u32 j = j0 >= i ? j0 + 1u : j0;
          const u32 tmp = t[i];
          t[i] = t[j];
          t[j] = tmp;
          if (has321(t, n)) {
            sets[4].push_back(pack_p(t, n));
            break;
          }
        }
      }
    }
    Dig d;
    const char want[5] = {'A', 'B', 'C', 'D', 'D'};
    for (u32 s = 0u; s < 5u; ++s) {
      for (std::size_t i = 0u; i < sets[s].size(); ++i) {
        const u64 m = sets[s][i];
        d.put(m);
        b.chk(classify(m, n) == want[s]);
        if (s == 0u) {
          const u64 lowmask = n == 0u ? 0u : (m << (64u - 4u * n)) >> (64u - 4u * n);
          b.chk(classify(lowmask, n) == 'V');
        }
        u64 rk = kSentinel;
        u64 nx = kSentinel;
        b.chk(do_rank(m, n, &rk) == A3Result::BadMask);
        b.chk(rk == kSentinel);
        b.chk(do_next(m, n, &nx) == A3Result::BadMask);
        b.chk(nx == kSentinel);
      }
      std::vector<u64> sorted = sets[s];
      std::sort(sorted.begin(), sorted.end());
      const u64 distinct = static_cast<u64>(std::unique(sorted.begin(), sorted.end()) - sorted.begin());
      b.chk(sets[s].size() == kAttempts[s][n]);
      b.chk(distinct == kDistinct[s][n]);
    }
    b.chk(d.h == kConstructedGold[n]);
  }
  CHECK(b.n == 0u);
}

// The words checked for next, for every n: the first, second, middle, second last and last word; the last word of every p(0) group and of every p(1) group inside the first and the last p(0)
// group; and for every q the last word that shares the first q values with the first word, and with the last word. Mirrors boundary_words of the reference.
TEST_CASE("av321 next boundaries for every n", "[av321]") {
  Bad b;
  for (u32 n = 0u; n <= 16u; ++n) {
    u64 kn = 0u;
    do_count(n, &kn);
    std::vector<u64> ws;
    u32 first[16];
    fill_from(n, first, 0u, false);
    ws.push_back(pack_p(first, n));
    u32 q2[16];
    for (u32 i = 0u; i < n; ++i) {
      q2[i] = first[i];
    }
    if (succ_oracle(n, q2)) {
      ws.push_back(pack_p(q2, n));
    }
    u64 w = kSentinel;
    b.chk(do_unrank(n, kn / 2u, &w) == A3Result::Ok);
    ws.push_back(w);
    if (kn >= 2u) {
      b.chk(do_unrank(n, kn - 2u, &w) == A3Result::Ok);
      ws.push_back(w);
    }
    u64 last = kSentinel;
    b.chk(do_unrank(n, kn - 1u, &last) == A3Result::Ok);
    ws.push_back(last);
    Anchor an[128];
    const u32 na = make_anchors(n, an);
    for (u32 i = 1u; i < na; i += 2u) {
      ws.push_back(an[i].word);
    }
    u32 lastp[16];
    unpack_p(last, n, lastp);
    for (u32 q = 0u; q + 1u < n; ++q) {
      u32 t[16];
      for (u32 i = 0u; i < q; ++i) {
        t[i] = first[i];
      }
      fill_from(n, t, q, true);
      ws.push_back(pack_p(t, n));
    }
    for (u32 q = 0u; q + 1u < n; ++q) {
      u32 t[16];
      for (u32 i = 0u; i < q; ++i) {
        t[i] = lastp[i];
      }
      fill_from(n, t, q, true);
      ws.push_back(pack_p(t, n));
    }
    Dig d;
    for (std::size_t i = 0u; i < ws.size(); ++i) {
      const u64 m = ws[i];
      u64 rk = kSentinel;
      b.chk(do_rank(m, n, &rk) == A3Result::Ok);
      u32 q[16];
      unpack_p(m, n, q);
      const bool more = succ_oracle(n, q);
      u64 nx = kSentinel;
      const A3Result res = do_next(m, n, &nx);
      d.put(m);
      if (more) {
        b.chk(res == A3Result::Ok);
        b.chk(nx == pack_p(q, n));
        u64 r2 = kSentinel;
        b.chk(do_rank(nx, n, &r2) == A3Result::Ok);
        b.chk(r2 == rk + 1u);
        d.put(nx);
      } else {
        b.chk(res == A3Result::NoNext);
        b.chk(nx == kSentinel);
        b.chk(rk + 1u == kn);
        d.put(kNoNextWord);
      }
    }
    std::vector<u64> sorted = ws;
    std::sort(sorted.begin(), sorted.end());
    const u64 distinct = static_cast<u64>(std::unique(sorted.begin(), sorted.end()) - sorted.begin());
    b.chk(ws.size() == kBoundaryWords[n]);
    b.chk(distinct == kBoundaryDistinct[n]);
    b.chk(d.h == kBoundaryGold[n]);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("av321 nothing written on failure and check order", "[av321]") {
  Bad b;
  // Null output first, whatever the other arguments are.
  b.chk(av321_count(5u, nullptr) == A3Result::NullArgument);
  b.chk(av321_count(37u, nullptr) == A3Result::NullArgument);
  b.chk(av321_rank(0x12043u, 5u, nullptr) == A3Result::NullArgument);
  b.chk(av321_rank(0x210u, 17u, nullptr) == A3Result::NullArgument);
  b.chk(av321_unrank(5u, 20u, nullptr) == A3Result::NullArgument);
  b.chk(av321_unrank(17u, ~0ull, nullptr) == A3Result::NullArgument);
  b.chk(av321_next(0x012u, 3u, nullptr) == A3Result::NullArgument);
  b.chk(av321_next(0x201u, 3u, nullptr) == A3Result::NullArgument);
  b.chk(av321_next(0x210u, 17u, nullptr) == A3Result::NullArgument);
  // The size limit before the mask and the rank.
  expect_count(b, 36u, A3Result::Ok, 11959798385860453492ull);
  expect_count(b, 37u, A3Result::TooLarge, kSentinel);
  expect_rank(b, 0x210u, 17u, A3Result::BadArgument, kSentinel);
  expect_rank(b, ~0ull, 17u, A3Result::BadArgument, kSentinel);
  expect_rank(b, 0u, 4294967295u, A3Result::BadArgument, kSentinel);
  expect_unrank(b, 17u, ~0ull, A3Result::BadArgument, kSentinel);
  expect_unrank(b, 17u, 0u, A3Result::BadArgument, kSentinel);
  expect_unrank(b, 4294967295u, 0u, A3Result::BadArgument, kSentinel);
  expect_next(b, 0x210u, 17u, A3Result::BadArgument, kSentinel);
  expect_next(b, 0u, 17u, A3Result::BadArgument, kSentinel);
  expect_next(b, ~0ull, 4294967295u, A3Result::BadArgument, kSentinel);
  // n = 16 is accepted (no shift by 64): the largest and a bad mask.
  expect_rank(b, 0xF0123456789ABCDEull, 16u, A3Result::Ok, kK16 - 1u);
  expect_rank(b, ~0ull, 16u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0xEF0123456789ABCDull, 16u, A3Result::Ok, kK16 - 2u);
  expect_unrank(b, 16u, kK16, A3Result::RankTooLarge, kSentinel);
  expect_unrank(b, 16u, ~0ull, A3Result::RankTooLarge, kSentinel);
  expect_next(b, ~0ull, 16u, A3Result::BadMask, kSentinel);
  // The mask before NoNext, the rank limit exact, the high bits and values.
  expect_next(b, 0x210u, 3u, A3Result::BadMask, kSentinel);
  expect_next(b, 0x1210u, 3u, A3Result::BadMask, kSentinel);
  expect_next(b, 0x201u, 3u, A3Result::NoNext, kSentinel);
  expect_next(b, 0x3201u, 3u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x3201u, 3u, A3Result::BadMask, kSentinel);
  expect_unrank(b, 3u, 5u, A3Result::RankTooLarge, kSentinel);
  expect_unrank(b, 3u, 4u, A3Result::Ok, 0x201u);
  expect_unrank(b, 2u, 2u, A3Result::RankTooLarge, kSentinel);
  expect_unrank(b, 0u, 0u, A3Result::Ok, 0u);
  expect_rank(b, 0x10u, 0u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x10u, 1u, A3Result::BadMask, kSentinel);
  expect_rank(b, 0x100u, 2u, A3Result::BadMask, kSentinel);
  expect_next(b, 0x01u, 1u, A3Result::BadMask, kSentinel);
  expect_next(b, 0x1u, 0u, A3Result::BadMask, kSentinel);
  CHECK(b.n == 0u);
}

TEST_CASE("av321 sampled ranks against the reference", "[av321]") {
  Bad b;
  for (u32 n = 5u; n <= 16u; ++n) {
    run_samples(b, n);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("av321 windows for the large n", "[av321]") {
  Bad b;
  for (u32 n = 13u; n <= 16u; ++n) {
    run_windows(b, n);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("av321 group anchors", "[av321]") {
  Bad b;
  for (u32 n = 2u; n <= 16u; ++n) {
    Anchor an[128];
    const u32 na = make_anchors(n, an);
    Dig d;
    for (u32 i = 0u; i < na; ++i) {
      d.put(an[i].rank);
      d.put(an[i].word);
      u64 w = kSentinel;
      b.chk(do_unrank(n, an[i].rank, &w) == A3Result::Ok);
      b.chk(w == an[i].word);
      u64 r = kSentinel;
      b.chk(do_rank(an[i].word, n, &r) == A3Result::Ok);
      b.chk(r == an[i].rank);
    }
    b.chk(na == kAnchorCount[n]);
    b.chk(d.h == kAnchorGold[n]);
  }
  CHECK(b.n == 0u);
}

}  // namespace
