// Tests for core/av231. Evidence label: unit tests only. Expected digests come from tools/av231_ref.py (stdlib only); the in-test oracles use methods that differ from the library:
// a stateless successor rule on the value list and a prefix rule (a prefix extends to a 231-avoiding word exactly when it has no 231 and no unused value below the largest value that has a
// later larger value in it), no counting; a direct triple test for the pattern 231 and the invalid-mask classes; lattice paths for the count (no Catalan sum, no division); and round trips.
// Digest: word-wise FNV-1a 64: h = (h ^ x) * 0x100000001B3, offset 0xCBF29CE484222325.
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "av231.h"

namespace {
using lumora::av231::AvResult;
using lumora::av231::av231_count;
using lumora::av231::av231_next;
using lumora::av231::av231_rank;
using lumora::av231::av231_unrank;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kSentinel = 0xDEADBEEFDEADBEEFull;
constexpr u64 kNoNextWord = 0xFFFFFFFFFFFFFFFFull;
constexpr u64 kFnvOff = 0xCBF29CE484222325ull;
constexpr u64 kFnvPrime = 0x100000001B3ull;
constexpr u64 kGold = 0x9E3779B97F4A7C15ull;
constexpr u64 kK16 = 35357670ull;
constexpr u64 kK15 = 9694845ull;
constexpr u64 kHalf15 = 4847422ull;  // first half of the n = 15 ranks (K_15 is odd)
constexpr u64 kPart16 = 5892945ull;  // K_16 / 6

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

AvResult do_count(u32 n, u64* out) { return av231_count(n, out); }
AvResult do_rank(u64 m, u32 n, u64* out) { return av231_rank(m, n, out); }
AvResult do_unrank(u32 n, u64 r, u64* out) { return av231_unrank(n, r, out); }
AvResult do_next(u64 m, u32 n, u64* out) { return av231_next(m, n, out); }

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

// True when the values p[0..n-1] contain positions i < j < k with p(k) < p(i) < p(j).
bool has231(const u32* p, u32 n) {
  for (u32 i = 0u; i < n; ++i) {
    for (u32 j = i + 1u; j < n; ++j) {
      if (p[j] > p[i]) {
        for (u32 k = j + 1u; k < n; ++k) {
          if (p[k] < p[i]) {
            return true;
          }
        }
      }
    }
  }
  return false;
}

// Test-side classification by first failing property: 'V' valid, 'A' a bit at 4n or above, 'B' a value at or above n, 'C' a repeated value (all values below n), 'D' a permutation with a
// 231 pattern (found by the triple test).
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
  return has231(p, n) ? 'D' : 'V';
}

// The prefix rule. state of a prefix p[0..len-1]: lp1 = 1 + the largest value that has a later larger value in the prefix (0 when none), used = the mask of its values. A value x can
// follow when it is unused, x >= lp1 (no 231 with x as the last element), and after the step no unused value is below the new lp1 (the rest can be completed in increasing order).
struct Pre {
  u32 lp1 = 0u;
  u32 used = 0u;
};

// The state after appending x to the prefix p[0..len-1] in state s (x not checked).
Pre push_state(const u32* p, u32 len, Pre s, u32 x) {
  Pre t = s;
  for (u32 q = 0u; q < len; ++q) {
    if (p[q] < x && p[q] + 1u > t.lp1) {
      t.lp1 = p[q] + 1u;
    }
  }
  t.used |= 1u << x;
  return t;
}

bool can_follow(const u32* p, u32 len, u32 n, Pre s, u32 x) {
  if (((s.used >> x) & 1u) != 0u || x < s.lp1) {
    return false;
  }
  const Pre t = push_state(p, len, s, x);
  const u32 full = (1u << n) - 1u;
  const u32 unused = full & ~t.used;
  return (unused & ((1u << t.lp1) - 1u)) == 0u;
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

void expect_count(Bad& b, u32 n, AvResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_count(n, &v) == res);
  b.chk(v == want);
}
void expect_rank(Bad& b, u64 m, u32 n, AvResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_rank(m, n, &v) == res);
  b.chk(v == want);
}
void expect_unrank(Bad& b, u32 n, u64 r, AvResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_unrank(n, r, &v) == res);
  b.chk(v == want);
}
void expect_next(Bad& b, u64 m, u32 n, AvResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_next(m, n, &v) == res);
  b.chk(v == want);
}

// Digests and counts from tools/av231_ref.py.
constexpr u64 kCountGold = 0xA89BA63C5440229Bull;
constexpr u64 kExhGold[15] = {0xF7CD76F84B148E60ull, 0xF7CD76F84B148E60ull, 0x2F2607E798AA9AB1ull, 0xAAD0037A859D7074ull, 0x070874C40EE379D2ull, 0x647141E015F1111Eull, 0x076985DBC9DA993Full, 0xC97B592EB6C15800ull, 0x6B4150FB15376F64ull, 0xCF97AE7776C6CC32ull, 0xABE131221A69E95Cull, 0x46F838B0A24B285Aull, 0xCC47CC538C26DFB4ull, 0x23D0F08E51FE4FA6ull, 0x94C243E3F94A7193ull};
constexpr u64 kExh15Gold[2] = {0x8B71A57389BEE460ull, 0xB064CC68627746D1ull};
constexpr u64 kExh16Gold[6] = {0xC5695BC3AEDC2901ull, 0xD331806A3B6AB089ull, 0x7338284594C8C4E3ull, 0x78B23AC6170E6736ull, 0xF75B1939E8E3A9ABull, 0xF04F6C3B261FA491ull};
constexpr u64 kSampleGold[17] = {0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x1A13FF4964561296ull, 0x2AE4F20CD5A9611Cull, 0x604A27E3ADE9B1B9ull, 0x45E250BC1C402E5Dull, 0xD1D29BE34A954762ull, 0x25381E3C55CF9968ull, 0xA59B246D2E097719ull, 0x3E44EABB0480021Full, 0x316FB71CA886C456ull, 0x6DE88D51E9E8632Full, 0x739567A617A6C9CEull, 0x2068050476D6C4A6ull};
constexpr u64 kWindowGold[17] = {0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0x0ull, 0xD1BE55A187891484ull, 0x4D821445A4988569ull, 0xBB1297EBB5F528F1ull, 0x2D514EDC31D8AF73ull};
constexpr u64 kAnchorGold[17] = {0x0ull, 0x0ull, 0xC59559C9AEE2F205ull, 0x82DAB005441C203Dull, 0x4FAFB3BA2C626BF6ull, 0xC8AC930BE4AD0033ull, 0x8A5E8BFB3C0F2497ull, 0x19E8023758057A21ull, 0xB843DD7A95B1A296ull, 0x8EAA9FD858F005C3ull, 0xB62C78F745E88EB7ull, 0x9C5EF7C7FF92AA6Eull, 0x02190923CDDF4C1Aull, 0xC65265B35EB750E1ull, 0x5BC07DE48A98EDFFull, 0xED3BF56843CCE711ull, 0x719155430AF84BEEull};
constexpr u64 kAnchorCount[17] = {0u, 0u, 4u, 14u, 20u, 26u, 32u, 38u, 44u, 50u, 56u, 62u, 68u, 74u, 80u, 86u, 92u};
constexpr u64 kBoundaryGold[17] = {0x241599DB5DFB2158ull, 0x6A150A9201869F35ull, 0xE614F77DBE909844ull, 0x1053FEAAB5911645ull, 0xC595A7B735A4CE44ull, 0x4A883957F85D0845ull, 0xD90D0E8269D3C89Full, 0xDEE2F31F89A949E1ull, 0xA4759F4E98CB0DB7ull, 0x2FF3E5FF0A313831ull, 0xDC9DC0AD951A845Bull, 0x5CA5074759F83475ull, 0xA241B2232998C083ull, 0xA16D6EC2DEB9BC65ull, 0x53BAFC7FDA94E8D7ull, 0x4185DECFF86AF5C1ull, 0x02952DFF6D12065Full};
constexpr u64 kBoundaryWords[17] = {3u, 4u, 9u, 16u, 21u, 26u, 31u, 36u, 41u, 46u, 51u, 56u, 61u, 66u, 71u, 76u, 81u};
constexpr u64 kBoundaryDistinct[17] = {1u, 1u, 2u, 5u, 11u, 15u, 19u, 23u, 27u, 31u, 35u, 39u, 43u, 47u, 51u, 55u, 59u};
// Class counts of the masks below 16^n, n = 0 to 6: valid, B (a value not below n), C (a repeated value), D (a permutation with 231).
constexpr u64 kClassCount[7][4] = {{1u, 0u, 0u, 0u}, {1u, 15u, 0u, 0u}, {2u, 252u, 2u, 0u}, {5u, 4069u, 21u, 1u}, {14u, 65280u, 232u, 10u}, {42u, 1045451u, 3005u, 78u}, {132u, 16730560u, 45936u, 588u}};
// Attempts and distinct masks per class (A, B, C, D, E) and n = 0 to 16 (index n); the reference replays the same generator (tools/av231_ref.py constructed).
constexpr u64 kAttempts[5][17] = {{240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 0u}, {0u, 900u, 840u, 780u, 720u, 660u, 600u, 540u, 480u, 420u, 360u, 300u, 240u, 180u, 120u, 60u, 0u}, {0u, 0u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u}, {0u, 0u, 0u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}, {0u, 0u, 0u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}};
constexpr u64 kDistinct[5][17] = {{102u, 98u, 108u, 122u, 145u, 173u, 210u, 208u, 230u, 229u, 239u, 237u, 235u, 233u, 230u, 216u, 0u}, {0u, 15u, 56u, 195u, 432u, 594u, 560u, 495u, 480u, 413u, 360u, 300u, 240u, 180u, 120u, 60u, 0u}, {0u, 0u, 2u, 18u, 92u, 179u, 222u, 223u, 231u, 233u, 233u, 237u, 237u, 233u, 238u, 239u, 240u}, {0u, 0u, 0u, 1u, 9u, 40u, 55u, 59u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}, {0u, 0u, 0u, 1u, 10u, 30u, 51u, 58u, 60u, 59u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}};
constexpr u64 kConstructedGold[17] = {0x39AF229731C2B4D4ull, 0x1B1D4953A76DC7E5ull, 0x625F79269E530AB2ull, 0x7048C9A7A7B76C89ull, 0x7236E7AE8F84D67Dull, 0xAF15CDC526FC92DCull, 0x4155A006A960757Cull, 0xE60D11E3EF018ECBull, 0x64891EFC63CAB037ull, 0xEA6FC0228A28197Bull, 0x3220E214AD31C90Aull, 0xE71DE7AF55D4116Cull, 0xA633B5CD0A9306C9ull, 0xD0363488D564EE32ull, 0xAEB6969D50FDB740ull, 0x0FAA19E7ED68DD74ull, 0xE4AB6CD54C1691F2ull};

// The words with the ranks lo to hi - 1 of the n-element words, in order: the word at lo is the library unrank (its correctness rests on the digest from the reference); then at every rank
// unrank equals the word, rank equals the rank, next equals the successor of the oracle (NoNext after the last word, where the oracle has no successor); one digest of the words
// (and the NoNext word when the run ends at the last word) against the reference. Returns the number of words checked.
u64 run_range(Bad& b, u32 n, u64 lo, u64 hi, u64 gold) {
  u64 total = 0u;
  b.chk(do_count(n, &total) == AvResult::Ok);
  u64 w0 = kSentinel;
  b.chk(do_unrank(n, lo, &w0) == AvResult::Ok);
  u32 p[16];
  unpack_p(w0, n, p);
  Pre pre[17];
  init_pre(n, p, pre);
  Dig d;
  u64 r = lo;
  while (r < hi) {
    const u64 m = pack_p(p, n);
    u64 v = kSentinel;
    b.chk(do_unrank(n, r, &v) == AvResult::Ok);
    b.chk(v == m);
    u64 rr = kSentinel;
    b.chk(do_rank(m, n, &rr) == AvResult::Ok);
    b.chk(rr == r);
    d.put(m);
    const bool more = succ_cached(n, p, pre);
    u64 nx = kSentinel;
    const AvResult res = do_next(m, n, &nx);
    if (more) {
      b.chk(res == AvResult::Ok);
      b.chk(nx == pack_p(p, n));
      b.chk(r + 1u < total);
    } else {
      b.chk(res == AvResult::NoNext);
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
    b.chk(do_unrank(n, r, &m) == AvResult::Ok);
    u64 rr = kSentinel;
    b.chk(do_rank(m, n, &rr) == AvResult::Ok);
    b.chk(rr == r);
    b.chk(classify(m, n) == 'V');
    u32 q[16];
    unpack_p(m, n, q);
    const bool more = succ_oracle(n, q);
    u64 nx = kSentinel;
    const AvResult res = do_next(m, n, &nx);
    if (more) {
      b.chk(res == AvResult::Ok);
      b.chk(nx == pack_p(q, n));
      u64 r2 = kSentinel;
      b.chk(do_rank(nx, n, &r2) == AvResult::Ok);
      b.chk(r2 == r + 1u);
    } else {
      b.chk(res == AvResult::NoNext);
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
    b.chk(do_unrank(n, r, &m) == AvResult::Ok);
    for (u32 j = 0u; j < 64u; ++j) {
      u64 rr = kSentinel;
      b.chk(do_rank(m, n, &rr) == AvResult::Ok);
      b.chk(rr == r + j);
      d.put(m);
      u32 q[16];
      unpack_p(m, n, q);
      const bool more = succ_oracle(n, q);
      u64 nx = kSentinel;
      const AvResult res = do_next(m, n, &nx);
      if (!more) {
        b.chk(res == AvResult::NoNext);
        d.put(kNoNextWord);
        break;
      }
      b.chk(res == AvResult::Ok);
      b.chk(nx == pack_p(q, n));
      m = nx;
    }
  }
  b.chk(d.h == kWindowGold[n]);
}

// The anchors: the first and the last word of every p(0) group and of every p(1) group inside the first and the last p(0) group. The words come from the prefix rule (smallest and largest
// completion of the prefix), the ranks from the group sizes K_a K_(n-1-a) of the lattice-path oracle. Mirrors anchors of the reference.
struct Anchor {
  u64 rank;
  u64 word;
};

u32 make_anchors(u32 n, Anchor* out) {
  u64 k[17];
  for (u32 t = 0u; t <= 16u; ++t) {
    k[t] = k_oracle(t);
  }
  u32 cnt = 0u;
  u64 start = 0u;
  for (u32 v = 0u; v < n; ++v) {
    const u64 size = k[v] * k[n - 1u - v];
    u32 p[16];
    p[0] = v;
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
        gstart += k[a] * k[n - 1u - a];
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
        const u32 t = v == 0u ? x - 1u : x;
        const u64 size = k[t] * k[n - 2u - t];
        p[1] = x;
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

TEST_CASE("av231 header examples", "[av231]") {
  Bad b;
  expect_count(b, 0u, AvResult::Ok, 1u);
  expect_count(b, 1u, AvResult::Ok, 1u);
  expect_count(b, 2u, AvResult::Ok, 2u);
  expect_count(b, 3u, AvResult::Ok, 5u);
  expect_count(b, 4u, AvResult::Ok, 14u);
  expect_count(b, 5u, AvResult::Ok, 42u);
  expect_count(b, 10u, AvResult::Ok, 16796u);
  expect_count(b, 12u, AvResult::Ok, 208012u);
  expect_count(b, 16u, AvResult::Ok, 35357670u);
  expect_count(b, 20u, AvResult::Ok, 6564120420ull);
  expect_count(b, 35u, AvResult::Ok, 3116285494907301262ull);
  expect_count(b, 36u, AvResult::Ok, 11959798385860453492ull);
  expect_count(b, 37u, AvResult::TooLarge, kSentinel);
  expect_count(b, 4294967295u, AvResult::TooLarge, kSentinel);

  expect_rank(b, 0x01u, 2u, AvResult::Ok, 0u);
  expect_rank(b, 0x10u, 2u, AvResult::Ok, 1u);
  const u64 m3[5] = {0x012u, 0x021u, 0x102u, 0x201u, 0x210u};
  for (u32 i = 0u; i < 5u; ++i) {
    expect_rank(b, m3[i], 3u, AvResult::Ok, i);
    expect_unrank(b, 3u, i, AvResult::Ok, m3[i]);
  }
  const u64 m4[14] = {0x0123u, 0x0132u, 0x0213u, 0x0312u, 0x0321u, 0x1023u, 0x1032u, 0x2013u, 0x2103u, 0x3012u, 0x3021u, 0x3102u, 0x3201u, 0x3210u};
  for (u32 i = 0u; i < 14u; ++i) {
    expect_rank(b, m4[i], 4u, AvResult::Ok, i);
    expect_unrank(b, 4u, i, AvResult::Ok, m4[i]);
  }
  expect_rank(b, 0x20143u, 5u, AvResult::Ok, 20u);
  expect_rank(b, 0x01234u, 5u, AvResult::Ok, 0u);
  expect_rank(b, 0x43210u, 5u, AvResult::Ok, 41u);
  expect_rank(b, 0x8012345679ABCDEFull, 16u, AvResult::Ok, 17678835u);
  expect_rank(b, 0x0123456789ABCDEFull, 16u, AvResult::Ok, 0u);
  expect_rank(b, 0xFEDCBA9876543210ull, 16u, AvResult::Ok, 35357669u);
  expect_rank(b, 0u, 0u, AvResult::Ok, 0u);
  expect_rank(b, 0u, 1u, AvResult::Ok, 0u);
  expect_rank(b, 0x1u, 1u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x120u, 3u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x1203u, 4u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x2301u, 4u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x1000u, 3u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x1123u, 4u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x1034u, 4u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x1u, 0u, AvResult::BadMask, kSentinel);

  expect_unrank(b, 5u, 20u, AvResult::Ok, 0x20143u);
  expect_unrank(b, 6u, 100u, AvResult::Ok, 0x504132u);
  expect_unrank(b, 8u, 1000u, AvResult::Ok, 0x65432107u);
  expect_unrank(b, 10u, 10000u, AvResult::Ok, 0x7201364589ull);
  expect_unrank(b, 12u, 100000u, AvResult::Ok, 0x504213A9687Bull);
  expect_unrank(b, 14u, 1000000u, AvResult::Ok, 0x201D543CA6987Bull);
  expect_unrank(b, 16u, 1000000u, AvResult::Ok, 0x01423F765EC8BA9Dull);
  expect_unrank(b, 16u, 17678835u, AvResult::Ok, 0x8012345679ABCDEFull);
  expect_unrank(b, 16u, 0u, AvResult::Ok, 0x0123456789ABCDEFull);
  expect_unrank(b, 16u, 1u, AvResult::Ok, 0x0123456789ABCDFEull);
  expect_unrank(b, 16u, 35357669u, AvResult::Ok, 0xFEDCBA9876543210ull);
  expect_unrank(b, 0u, 0u, AvResult::Ok, 0u);
  expect_unrank(b, 1u, 0u, AvResult::Ok, 0u);
  expect_unrank(b, 4u, 14u, AvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 1u, 1u, AvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 0u, 1u, AvResult::RankTooLarge, kSentinel);

  expect_next(b, 0x012u, 3u, AvResult::Ok, 0x021u);
  expect_next(b, 0x021u, 3u, AvResult::Ok, 0x102u);
  expect_next(b, 0x102u, 3u, AvResult::Ok, 0x201u);
  expect_next(b, 0x210u, 3u, AvResult::NoNext, kSentinel);
  expect_next(b, 0x0123u, 4u, AvResult::Ok, 0x0132u);
  expect_next(b, 0x0132u, 4u, AvResult::Ok, 0x0213u);
  expect_next(b, 0x1023u, 4u, AvResult::Ok, 0x1032u);
  expect_next(b, 0x3210u, 4u, AvResult::NoNext, kSentinel);
  expect_next(b, 0x01u, 2u, AvResult::Ok, 0x10u);
  expect_next(b, 0x10u, 2u, AvResult::NoNext, kSentinel);
  expect_next(b, 0x0123456789ABCDEFull, 16u, AvResult::Ok, 0x0123456789ABCDFEull);
  expect_next(b, 0xFEDCBA9876543201ull, 16u, AvResult::Ok, 0xFEDCBA9876543210ull);
  expect_next(b, 0xFEDCBA9876543210ull, 16u, AvResult::NoNext, kSentinel);
  expect_next(b, 0u, 1u, AvResult::NoNext, kSentinel);
  expect_next(b, 0u, 0u, AvResult::NoNext, kSentinel);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 count against lattice paths and the reference digest", "[av231]") {
  Bad b;
  Dig d;
  for (u32 n = 0u; n <= 36u; ++n) {
    u64 v = kSentinel;
    b.chk(do_count(n, &v) == AvResult::Ok);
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
    b.chk(do_count(n, &v) == AvResult::Ok);
    b.chk(v == steps);
  }
  expect_count(b, 37u, AvResult::TooLarge, kSentinel);
  expect_count(b, 38u, AvResult::TooLarge, kSentinel);
  expect_count(b, 4294967295u, AvResult::TooLarge, kSentinel);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 0 to 13", "[av231]") {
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

TEST_CASE("av231 exhaustive n 14", "[av231]") {
  Bad b;
  b.chk(run_range(b, 14u, 0u, 2674440u, kExhGold[14]) == 2674440u);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 15 first half", "[av231]") {
  Bad b;
  b.chk(run_range(b, 15u, 0u, kHalf15, kExh15Gold[0]) == kHalf15);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 15 second half", "[av231]") {
  Bad b;
  b.chk(run_range(b, 15u, kHalf15, kK15, kExh15Gold[1]) == kK15 - kHalf15);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 16 first sixth", "[av231]") {
  Bad b;
  b.chk(run_range(b, 16u, 0u, 1u * kPart16, kExh16Gold[0]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 16 second sixth", "[av231]") {
  Bad b;
  b.chk(run_range(b, 16u, kPart16, 2u * kPart16, kExh16Gold[1]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 16 third sixth", "[av231]") {
  Bad b;
  b.chk(run_range(b, 16u, 2u * kPart16, 3u * kPart16, kExh16Gold[2]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 16 fourth sixth", "[av231]") {
  Bad b;
  b.chk(run_range(b, 16u, 3u * kPart16, 4u * kPart16, kExh16Gold[3]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 16 fifth sixth", "[av231]") {
  Bad b;
  b.chk(run_range(b, 16u, 4u * kPart16, 5u * kPart16, kExh16Gold[4]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 exhaustive n 16 last sixth", "[av231]") {
  Bad b;
  b.chk(run_range(b, 16u, 5u * kPart16, kK16, kExh16Gold[5]) == kPart16);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 invalid masks exhaustive n 0 to 6", "[av231]") {
  Bad b;
  for (u32 n = 0u; n <= 6u; ++n) {
    const u64 total = 1ull << (4u * n);
    u64 kn = 0u;
    do_count(n, &kn);
    u64 cnt[4] = {0u, 0u, 0u, 0u};
    u64 vcount = 0u;
    bool have_prev = false;
    AvResult prev_res = AvResult::Ok;
    u64 prev_nx = kSentinel;
    for (u64 m = 0u; m < total; ++m) {
      const char c = classify(m, n);
      u64 rk = kSentinel;
      u64 nx = kSentinel;
      const AvResult rres = do_rank(m, n, &rk);
      const AvResult nres = do_next(m, n, &nx);
      if (c == 'V') {
        b.chk(rres == AvResult::Ok);
        b.chk(rk == vcount);
        if (have_prev) {
          b.chk(prev_res == AvResult::Ok);
          b.chk(prev_nx == m);
        }
        have_prev = true;
        prev_res = nres;
        prev_nx = nx;
        ++vcount;
      } else {
        b.chk(rres == AvResult::BadMask);
        b.chk(rk == kSentinel);
        b.chk(nres == AvResult::BadMask);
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
    b.chk(prev_res == AvResult::NoNext);
    b.chk(prev_nx == kSentinel);
  }
  CHECK(b.n == 0u);
}

// The constructed invalid masks for n = 0 to 16 (class A: a bit at 4n or above on a valid low part, n below 16; B: a value not below n, n from 1 to 15; C: a repeated value, n from 2; D: a
// permutation with 231, n from 3; E: a random avoider with two values swapped so that it has 231, n from 3). One xorshift stream for all n, mirrored by the reference (constructed).
TEST_CASE("av231 invalid classes by construction n 0 to 16", "[av231]") {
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
          if (has231(t, n)) {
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
          if (has231(t, n)) {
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
        b.chk(do_rank(m, n, &rk) == AvResult::BadMask);
        b.chk(rk == kSentinel);
        b.chk(do_next(m, n, &nx) == AvResult::BadMask);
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
TEST_CASE("av231 next boundaries for every n", "[av231]") {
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
    b.chk(do_unrank(n, kn / 2u, &w) == AvResult::Ok);
    ws.push_back(w);
    if (kn >= 2u) {
      b.chk(do_unrank(n, kn - 2u, &w) == AvResult::Ok);
      ws.push_back(w);
    }
    u64 last = kSentinel;
    b.chk(do_unrank(n, kn - 1u, &last) == AvResult::Ok);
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
      b.chk(do_rank(m, n, &rk) == AvResult::Ok);
      u32 q[16];
      unpack_p(m, n, q);
      const bool more = succ_oracle(n, q);
      u64 nx = kSentinel;
      const AvResult res = do_next(m, n, &nx);
      d.put(m);
      if (more) {
        b.chk(res == AvResult::Ok);
        b.chk(nx == pack_p(q, n));
        u64 r2 = kSentinel;
        b.chk(do_rank(nx, n, &r2) == AvResult::Ok);
        b.chk(r2 == rk + 1u);
        d.put(nx);
      } else {
        b.chk(res == AvResult::NoNext);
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

TEST_CASE("av231 nothing written on failure and check order", "[av231]") {
  Bad b;
  // Null output first, whatever the other arguments are.
  b.chk(av231_count(5u, nullptr) == AvResult::NullArgument);
  b.chk(av231_count(37u, nullptr) == AvResult::NullArgument);
  b.chk(av231_rank(0x20143u, 5u, nullptr) == AvResult::NullArgument);
  b.chk(av231_rank(0x120u, 17u, nullptr) == AvResult::NullArgument);
  b.chk(av231_unrank(5u, 20u, nullptr) == AvResult::NullArgument);
  b.chk(av231_unrank(17u, ~0ull, nullptr) == AvResult::NullArgument);
  b.chk(av231_next(0x012u, 3u, nullptr) == AvResult::NullArgument);
  b.chk(av231_next(0x210u, 3u, nullptr) == AvResult::NullArgument);
  b.chk(av231_next(0x120u, 17u, nullptr) == AvResult::NullArgument);
  // The size limit before the mask and the rank.
  expect_count(b, 36u, AvResult::Ok, 11959798385860453492ull);
  expect_count(b, 37u, AvResult::TooLarge, kSentinel);
  expect_rank(b, 0x120u, 17u, AvResult::BadArgument, kSentinel);
  expect_rank(b, ~0ull, 17u, AvResult::BadArgument, kSentinel);
  expect_rank(b, 0u, 4294967295u, AvResult::BadArgument, kSentinel);
  expect_unrank(b, 17u, ~0ull, AvResult::BadArgument, kSentinel);
  expect_unrank(b, 17u, 0u, AvResult::BadArgument, kSentinel);
  expect_unrank(b, 4294967295u, 0u, AvResult::BadArgument, kSentinel);
  expect_next(b, 0x120u, 17u, AvResult::BadArgument, kSentinel);
  expect_next(b, 0u, 17u, AvResult::BadArgument, kSentinel);
  expect_next(b, ~0ull, 4294967295u, AvResult::BadArgument, kSentinel);
  // n = 16 is accepted (no shift by 64): the largest and a bad mask.
  expect_rank(b, 0xFEDCBA9876543210ull, 16u, AvResult::Ok, kK16 - 1u);
  expect_rank(b, ~0ull, 16u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0xFEDCBA9876543201ull, 16u, AvResult::Ok, kK16 - 2u);
  expect_unrank(b, 16u, kK16, AvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 16u, ~0ull, AvResult::RankTooLarge, kSentinel);
  expect_next(b, ~0ull, 16u, AvResult::BadMask, kSentinel);
  // The mask before NoNext, the rank limit exact, the high bits and values.
  expect_next(b, 0x120u, 3u, AvResult::BadMask, kSentinel);
  expect_next(b, 0x1210u, 3u, AvResult::BadMask, kSentinel);
  expect_next(b, 0x210u, 3u, AvResult::NoNext, kSentinel);
  expect_next(b, 0x3210u, 3u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x3210u, 3u, AvResult::BadMask, kSentinel);
  expect_unrank(b, 3u, 5u, AvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 3u, 4u, AvResult::Ok, 0x210u);
  expect_unrank(b, 2u, 2u, AvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 0u, 0u, AvResult::Ok, 0u);
  expect_rank(b, 0x10u, 0u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x10u, 1u, AvResult::BadMask, kSentinel);
  expect_rank(b, 0x100u, 2u, AvResult::BadMask, kSentinel);
  expect_next(b, 0x01u, 1u, AvResult::BadMask, kSentinel);
  expect_next(b, 0x1u, 0u, AvResult::BadMask, kSentinel);
  CHECK(b.n == 0u);
}

TEST_CASE("av231 sampled ranks against the reference", "[av231]") {
  Bad b;
  for (u32 n = 5u; n <= 16u; ++n) {
    run_samples(b, n);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("av231 windows for the large n", "[av231]") {
  Bad b;
  for (u32 n = 13u; n <= 16u; ++n) {
    run_windows(b, n);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("av231 group anchors", "[av231]") {
  Bad b;
  for (u32 n = 2u; n <= 16u; ++n) {
    Anchor an[128];
    const u32 na = make_anchors(n, an);
    Dig d;
    for (u32 i = 0u; i < na; ++i) {
      d.put(an[i].rank);
      d.put(an[i].word);
      u64 w = kSentinel;
      b.chk(do_unrank(n, an[i].rank, &w) == AvResult::Ok);
      b.chk(w == an[i].word);
      u64 r = kSentinel;
      b.chk(do_rank(an[i].word, n, &r) == AvResult::Ok);
      b.chk(r == an[i].rank);
    }
    b.chk(na == kAnchorCount[n]);
    b.chk(d.h == kAnchorGold[n]);
  }
  CHECK(b.n == 0u);
}

}  // namespace
