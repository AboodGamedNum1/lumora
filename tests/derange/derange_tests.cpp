// Tests for core/derange. Evidence label: unit tests only. Expected digests come from tools/derange_ref.py (stdlib only); the in-test oracles use methods that differ from the
// library (a depth-first enumeration with no counting, a closed feasibility rule with no table, an inclusion-exclusion free D_n recurrence by parity).
// Digest: word-wise FNV-1a 64: h = (h ^ x) * 0x100000001B3, offset 0xCBF29CE484222325.
#include <algorithm>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include "derange.h"

namespace {
using lumora::derange::DrResult;
using lumora::derange::derange_count;
using lumora::derange::derange_next;
using lumora::derange::derange_rank;
using lumora::derange::derange_unrank;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kSentinel = 0xDEADBEEFDEADBEEFull;
constexpr u64 kNoNextWord = 0xFFFFFFFFFFFFFFFFull;
constexpr u64 kFnvOff = 0xCBF29CE484222325ull;
constexpr u64 kFnvPrime = 0x100000001B3ull;

struct Dig {
  u64 h = kFnvOff;
  void put(u64 x) { h = (h ^ x) * kFnvPrime; }
};

u64 rng_step(u64 x) {
  x ^= x << 13u;
  x ^= x >> 7u;
  x ^= x << 17u;
  return x;
}

// D_n by D_n = n D_{n-1} + (-1)^n written with the parity (no difference of unsigned values is compared).
u64 d_oracle(u32 n) {
  u64 d = 1u;
  for (u32 i = 1u; i <= n; ++i) {
    d = (i % 2u == 0u) ? (d * i + 1u) : (d * i - 1u);
  }
  return d;
}

u64 pack_digits(const u32* d, u32 n) {
  u64 m = 0u;
  for (u32 i = 0u; i < n; ++i) {
    m = (m << 4u) | d[i];
  }
  return m;
}

// Test-side classification, first failing property: 'V' valid, 'A' a bit at 4n or above, 'B' a value at or above n, 'C' a repeated value, 'D' a fixed point.
char classify(u64 m, u32 n) {
  if (n < 16u && (m >> (4u * n)) != 0u) {
    return 'A';
  }
  u32 d[16];
  for (u32 i = 0u; i < n; ++i) {
    d[i] = static_cast<u32>((m >> (4u * (n - 1u - i))) & 15u);
  }
  for (u32 i = 0u; i < n; ++i) {
    if (d[i] >= n) {
      return 'B';
    }
  }
  for (u32 i = 0u; i < n; ++i) {
    for (u32 j = i + 1u; j < n; ++j) {
      if (d[i] == d[j]) {
        return 'C';
      }
    }
  }
  for (u32 i = 0u; i < n; ++i) {
    if (d[i] == i) {
      return 'D';
    }
  }
  return 'V';
}

// Closed feasibility rule: positions i..n-1 can be completed unless exactly one position is left and the value left is n - 1.
bool feasible(u32 n, u32 i, u32 used) {
  if (i >= n) {
    return true;
  }
  if (n - i == 1u) {
    for (u32 u = 0u; u < n; ++u) {
      if (((used >> u) & 1u) == 0u) {
        return u != n - 1u;
      }
    }
  }
  return true;
}

// Fills d[len..n-1] with the smallest (or largest) feasible value at each position.
void greedy(u32 n, u32* d, u32 len, bool largest) {
  u32 used = 0u;
  for (u32 i = 0u; i < len; ++i) {
    used |= 1u << d[i];
  }
  for (u32 i = len; i < n; ++i) {
    for (u32 k = 0u; k < n; ++k) {
      const u32 u = largest ? (n - 1u - k) : k;
      if (u != i && ((used >> u) & 1u) == 0u && feasible(n, i + 1u, used | (1u << u))) {
        d[i] = u;
        used |= 1u << u;
        break;
      }
    }
  }
}

// Table-free successor oracle on a digit array; returns false for the last derangement.
bool next_oracle(u32 n, u32* d) {
  for (u32 q = n; q > 1u; --q) {
    const u32 p = q - 2u;
    u32 pre = 0u;
    for (u32 i = 0u; i < p; ++i) {
      pre |= 1u << d[i];
    }
    for (u32 v = d[p] + 1u; v < n; ++v) {
      if (v == p || ((pre >> v) & 1u) != 0u) {
        continue;
      }
      if (feasible(n, p + 1u, pre | (1u << v))) {
        d[p] = v;
        greedy(n, d, p + 1u, false);
        return true;
      }
    }
  }
  return false;
}

// Depth-first enumeration of the derangements in increasing order, the first value restricted to lo..hi (no counting).
struct Dfs {
  u32 n;
  u32 lo;
  u32 hi;
  int i = 0;
  bool done = false;
  u32 d[17] = {};
  u32 cand[17] = {};
  u32 used[17] = {};
  Dfs(u32 n_, u32 lo_, u32 hi_) : n(n_), lo(lo_), hi(hi_) { cand[0] = lo_; }
  bool step(u64* w) {
    if (n == 0u) {
      if (done) {
        return false;
      }
      done = true;
      *w = 0u;
      return true;
    }
    for (;;) {
      if (i < 0) {
        return false;
      }
      const u32 pos = static_cast<u32>(i);
      u32 v = cand[pos];
      const u32 limit = (pos == 0u) ? hi + 1u : n;
      while (v < limit && (v == pos || ((used[pos] >> v) & 1u) != 0u)) {
        ++v;
      }
      if (v >= limit) {
        --i;
        continue;
      }
      cand[pos] = v + 1u;
      d[pos] = v;
      if (pos == n - 1u) {
        *w = pack_digits(d, n);
        return true;
      }
      ++i;
      used[pos + 1u] = used[pos] | (1u << v);
      cand[pos + 1u] = 0u;
    }
  }
};

struct Tally {
  u64 words = 0u;
  u64 bad_unrank = 0u;
  u64 bad_rank = 0u;
  u64 bad_next = 0u;
  u64 first_bad = kNoNextWord;
};

// Checks every word of a depth-first sweep against unrank, rank and next. base is the rank of the first word.
// When last_is_end the last word must have no successor; otherwise its successor must be expect_after.
void sweep(u32 n, u32 lo, u32 hi, u64 base, bool last_is_end, u64 expect_after, Dig* dig, Tally* t) {
  Dfs e(n, lo, hi);
  u64 w = 0u;
  u64 prev = 0u;
  bool have_prev = false;
  u64 r = base;
  while (e.step(&w)) {
    u64 out = kSentinel;
    if (derange_unrank(n, r, &out) != DrResult::Ok || out != w) {
      ++t->bad_unrank;
      t->first_bad = std::min(t->first_bad, r);
    }
    out = kSentinel;
    if (derange_rank(w, n, &out) != DrResult::Ok || out != r) {
      ++t->bad_rank;
      t->first_bad = std::min(t->first_bad, r);
    }
    if (have_prev) {
      out = kSentinel;
      if (derange_next(prev, n, &out) != DrResult::Ok || out != w) {
        ++t->bad_next;
        t->first_bad = std::min(t->first_bad, r);
      }
    }
    dig->put(w);
    prev = w;
    have_prev = true;
    ++r;
    ++t->words;
  }
  if (have_prev) {
    u64 out = kSentinel;
    const DrResult res = derange_next(prev, n, &out);
    if (last_is_end) {
      if (res != DrResult::NoNext || out != kSentinel) {
        ++t->bad_next;
      }
    } else if (res != DrResult::Ok || out != expect_after) {
      ++t->bad_next;
    }
  }
}

u64 first_word(u32 n, u32 lo) {
  Dfs e(n, lo, lo);
  u64 w = 0u;
  e.step(&w);
  return w;
}

// Sampled ranks for n: 6 fixed, 30000 strided, 20000 seeded (the same sequence as tools/derange_ref.py).
constexpr u32 kStrided = 30000u;
constexpr u32 kSeeded = 20000u;
constexpr u32 kSucc = 30u;

struct E3Count {
  u64 ranks = 0u;
  u64 successors = 0u;
  u64 bad = 0u;
};

void e3_rank(u32 n, u64 r, Dig* dig, E3Count* c) {
  u64 w = 0u;
  if (derange_unrank(n, r, &w) != DrResult::Ok) {
    ++c->bad;
    return;
  }
  u64 back = kSentinel;
  if (derange_rank(w, n, &back) != DrResult::Ok || back != r) {
    ++c->bad;
  }
  dig->put(w);
  ++c->ranks;
  u64 cur = w;
  for (u32 k = 1u; k <= kSucc; ++k) {
    u64 nx = kSentinel;
    const DrResult res = derange_next(cur, n, &nx);
    if (res == DrResult::NoNext) {
      if (nx != kSentinel) {
        ++c->bad;
      }
      dig->put(kNoNextWord);
      break;
    }
    if (res != DrResult::Ok) {
      ++c->bad;
      break;
    }
    u64 rr = kSentinel;
    if (derange_rank(nx, n, &rr) != DrResult::Ok || rr != r + k) {
      ++c->bad;
    }
    dig->put(nx);
    ++c->successors;
    cur = nx;
  }
}

void e3_n(u32 n, Dig* dig, E3Count* c) {
  const u64 dn = d_oracle(n);
  const u64 fixed[6] = {0u, 1u, 2u, dn - 3u, dn - 2u, dn - 1u};
  for (u32 i = 0u; i < 6u; ++i) {
    e3_rank(n, fixed[i], dig, c);
  }
  const u64 stride = dn / kStrided;
  for (u32 j = 0u; j < kStrided; ++j) {
    e3_rank(n, static_cast<u64>(j) * stride, dig, c);
  }
  u64 x = 0x9E3779B97F4A7C15ull ^ n;
  for (u32 j = 0u; j < kSeeded; ++j) {
    x = rng_step(x);
    e3_rank(n, x % dn, dig, c);
  }
  dig->put(6u + kStrided + kSeeded);
}

void e4_chain(u32 n, u64 r0, Dig* dig, u64* steps, u64* bad) {
  u64 cur = 0u;
  if (derange_unrank(n, r0, &cur) != DrResult::Ok) {
    ++*bad;
    return;
  }
  dig->put(cur);
  for (u32 s = 0u; s < 100000u; ++s) {
    u64 nx = kSentinel;
    if (derange_next(cur, n, &nx) != DrResult::Ok) {
      ++*bad;
      return;
    }
    dig->put(nx);
    cur = nx;
    ++*steps;
  }
  u64 rr = kSentinel;
  if (derange_rank(cur, n, &rr) != DrResult::Ok || rr != r0 + 100000u) {
    ++*bad;
  }
  dig->put(rr);
}

// The invalid-mask generator (the same as tools/derange_ref.py gen_class); false when the class is empty for this n.
constexpr u32 kAtt = 400u;
bool gen_class(u32 n, char c, std::array<u64, kAtt>* out) {
  if ((c == 'A' || c == 'B') && n == 16u) {
    return false;
  }
  u64 x = 0xC1A55ull ^ (static_cast<u64>(n) << 8u) ^ static_cast<u64>(static_cast<unsigned char>(c));
  u32 have = 0u;
  const u64 low_mask = (n < 16u) ? ((1ull << (4u * n)) - 1ull) : ~0ull;
  while (have < kAtt) {
    u64 m = 0u;
    if (c == 'A') {
      x = rng_step(x);
      const u64 low = x & low_mask;
      x = rng_step(x);
      u64 h = x % ((1ull << (64u - 4u * n)) - 1ull) + 1ull;
      if (have % 4u == 3u) {
        h |= 1ull << (63u - 4u * n);
      }
      m = low | (h << (4u * n));
    } else {
      u32 d[16];
      if (c == 'D') {
        for (u32 i = 0u; i < n; ++i) {
          d[i] = i;
        }
        for (u32 i = n - 1u; i > 0u; --i) {
          x = rng_step(x);
          const u32 j = static_cast<u32>(x % (i + 1u));
          const u32 tmp = d[i];
          d[i] = d[j];
          d[j] = tmp;
        }
      } else {
        for (u32 i = 0u; i < n; ++i) {
          x = rng_step(x);
          d[i] = (c == 'B') ? static_cast<u32>(x & 15u) : static_cast<u32>(x % n);
        }
      }
      m = pack_digits(d, n);
    }
    if (classify(m, n) == c) {
      (*out)[have] = m;
      ++have;
    }
  }
  return true;
}

bool rejects(u64 m, u32 n) {
  u64 a = kSentinel;
  u64 b = kSentinel;
  const DrResult r1 = derange_rank(m, n, &a);
  const DrResult r2 = derange_next(m, n, &b);
  return r1 == DrResult::BadMask && r2 == DrResult::BadMask && a == kSentinel && b == kSentinel;
}
}  // namespace

TEST_CASE("derange header examples, arguments and check order", "[derange]") {
  u64 out = kSentinel;
  // count
  const u64 dn[13] = {1u, 0u, 1u, 2u, 9u, 44u, 265u, 1854u, 14833u, 133496u, 1334961u, 14684570u, 176214841u};
  u32 bad = 0u;
  for (u32 n = 0u; n < 13u; ++n) {
    out = kSentinel;
    if (derange_count(n, &out) != DrResult::Ok || out != dn[n]) {
      ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(derange_count(16u, &out) == DrResult::Ok);
  CHECK(out == 7697064251745ull);
  CHECK(derange_count(20u, &out) == DrResult::Ok);
  CHECK(out == 895014631192902121ull);
  out = kSentinel;
  CHECK(derange_count(21u, &out) == DrResult::TooLarge);
  CHECK(derange_count(4294967295u, &out) == DrResult::TooLarge);
  CHECK(out == kSentinel);
  // null output pointers come first, for every function, even with a bad n
  CHECK(derange_count(5u, nullptr) == DrResult::NullArgument);
  CHECK(derange_count(21u, nullptr) == DrResult::NullArgument);
  CHECK(derange_rank(0x120u, 3u, nullptr) == DrResult::NullArgument);
  CHECK(derange_rank(0x1u, 17u, nullptr) == DrResult::NullArgument);
  CHECK(derange_unrank(3u, 0u, nullptr) == DrResult::NullArgument);
  CHECK(derange_unrank(17u, 0u, nullptr) == DrResult::NullArgument);
  CHECK(derange_next(0x120u, 3u, nullptr) == DrResult::NullArgument);
  CHECK(derange_next(0x1u, 17u, nullptr) == DrResult::NullArgument);
  // size limits: n above 16 is BadArgument before any mask or rank check
  const u32 big[6] = {17u, 18u, 20u, 21u, 100u, 4294967295u};
  u32 bad_big = 0u;
  for (u32 i = 0u; i < 6u; ++i) {
    out = kSentinel;
    u64 o2 = kSentinel;
    u64 o3 = kSentinel;
    if (derange_rank(0u, big[i], &out) != DrResult::BadArgument || derange_unrank(big[i], 0u, &o2) != DrResult::BadArgument ||
        derange_next(0u, big[i], &o3) != DrResult::BadArgument || out != kSentinel || o2 != kSentinel || o3 != kSentinel) {
      ++bad_big;
    }
  }
  CHECK(bad_big == 0u);
  // rank examples
  struct RankEx {
    u64 mask;
    u32 n;
    u64 rank;
  };
  const RankEx rex[] = {{0x10u, 2u, 0u},          {0x120u, 3u, 0u},          {0x201u, 3u, 1u},          {0x1032u, 4u, 0u},         {0x1230u, 4u, 1u},
                        {0x1302u, 4u, 2u},        {0x2031u, 4u, 3u},         {0x2301u, 4u, 4u},         {0x2310u, 4u, 5u},         {0x3012u, 4u, 6u},
                        {0x3201u, 4u, 7u},        {0x3210u, 4u, 8u},         {0x23041u, 5u, 14u},       {0x43120u, 5u, 43u},       {0x1032547698BADCFEull, 16u, 0u},
                        {0xFEDCBA9876543210ull, 16u, 7697064251744ull},      {0u, 0u, 0u}};
  u32 bad_rank = 0u;
  for (const RankEx& e : rex) {
    out = kSentinel;
    if (derange_rank(e.mask, e.n, &out) != DrResult::Ok || out != e.rank) {
      ++bad_rank;
    }
    u64 w = kSentinel;
    if (derange_unrank(e.n, e.rank, &w) != DrResult::Ok || w != e.mask) {
      ++bad_rank;
    }
  }
  CHECK(bad_rank == 0u);
  // invalid masks of the header
  CHECK(rejects(0x1u, 1u));
  CHECK(rejects(0u, 1u));
  CHECK(rejects(0x01u, 2u));
  CHECK(rejects(0x1000u, 3u));
  CHECK(rejects(0x1233u, 4u));
  CHECK(rejects(0x1034u, 4u));
  CHECK(rejects(0x0123u, 4u));
  CHECK(rejects(0x1u, 0u));
  CHECK(rejects(0xFFFFFFFFFFFFFFFFull, 16u));
  CHECK(rejects(0x8000000000000000ull, 15u));
  // unrank examples
  struct UnEx {
    u32 n;
    u64 rank;
    u64 mask;
  };
  const UnEx uex[] = {{5u, 20u, 0x24301u},          {6u, 100u, 0x253401u},        {8u, 5000u, 0x34152706u},
                      {10u, 1000000u, 0x7695314820ull}, {12u, 100000000u, 0x73680459A2B1ull}, {14u, 12345678901ull, 0x601AB328D5794Cull},
                      {16u, 1000000000000ull, 0x2F5194DC760ABE38ull},          {16u, 3848532125872ull, 0x8907C3EAF64D251Bull}};
  u32 bad_un = 0u;
  for (const UnEx& e : uex) {
    u64 w = kSentinel;
    u64 r = kSentinel;
    if (derange_unrank(e.n, e.rank, &w) != DrResult::Ok || w != e.mask || derange_rank(e.mask, e.n, &r) != DrResult::Ok || r != e.rank) {
      ++bad_un;
    }
  }
  CHECK(bad_un == 0u);
  out = kSentinel;
  CHECK(derange_unrank(4u, 9u, &out) == DrResult::RankTooLarge);
  CHECK(derange_unrank(1u, 0u, &out) == DrResult::RankTooLarge);
  CHECK(derange_unrank(0u, 1u, &out) == DrResult::RankTooLarge);
  CHECK(derange_unrank(16u, 7697064251745ull, &out) == DrResult::RankTooLarge);
  CHECK(derange_unrank(16u, 0xFFFFFFFFFFFFFFFFull, &out) == DrResult::RankTooLarge);
  CHECK(derange_unrank(2u, 1u, &out) == DrResult::RankTooLarge);
  CHECK(out == kSentinel);
  CHECK(derange_unrank(0u, 0u, &out) == DrResult::Ok);
  CHECK(out == 0u);
  // next examples
  struct NxEx {
    u64 mask;
    u32 n;
    u64 next;
    bool end;
  };
  const NxEx nex[] = {{0x1032u, 4u, 0x1230u, false},         {0x1230u, 4u, 0x1302u, false},        {0x1302u, 4u, 0x2031u, false},
                      {0x2310u, 4u, 0x3012u, false},         {0x3210u, 4u, 0u, true},              {0x120u, 3u, 0x201u, false},
                      {0x201u, 3u, 0u, true},                {0x10u, 2u, 0u, true},                {0x1032547698BADCFEull, 16u, 0x1032547698BADEFCull, false},
                      {0xFEDCBA9876543201ull, 16u, 0xFEDCBA9876543210ull, false},                   {0xFEDCBA9876543210ull, 16u, 0u, true},
                      {0u, 0u, 0u, true}};
  u32 bad_nx = 0u;
  for (const NxEx& e : nex) {
    out = kSentinel;
    const DrResult r = derange_next(e.mask, e.n, &out);
    if (e.end) {
      if (r != DrResult::NoNext || out != kSentinel) {
        ++bad_nx;
      }
    } else if (r != DrResult::Ok || out != e.next) {
      ++bad_nx;
    }
  }
  CHECK(bad_nx == 0u);
  // n = 0 and n = 1
  out = kSentinel;
  CHECK(derange_rank(0u, 0u, &out) == DrResult::Ok);
  CHECK(out == 0u);
  CHECK(derange_rank(1u, 0u, &out) == DrResult::BadMask);
  CHECK(derange_next(1u, 0u, &out) == DrResult::BadMask);
  CHECK(derange_next(0u, 0u, &out) == DrResult::NoNext);
  CHECK(derange_count(1u, &out) == DrResult::Ok);
  CHECK(out == 0u);
}

TEST_CASE("derange count: every n from 0 to 20 against the parity recurrence", "[derange]") {
  u32 bad = 0u;
  u64 mx = 0u;
  Dig dig;
  for (u32 n = 0u; n <= 20u; ++n) {
    u64 out = kSentinel;
    if (derange_count(n, &out) != DrResult::Ok || out != d_oracle(n)) {
      ++bad;
    }
    dig.put(out);
    mx = out;
  }
  CHECK(bad == 0u);
  CHECK(mx == 895014631192902121ull);
  CHECK(dig.h == 0x285E7B430892ACAAull);
}

TEST_CASE("derange E1: every derangement for n 0 to 10", "[derange]") {
  Dig dig;
  Tally t;
  u64 total_oracle = 0u;
  for (u32 n = 0u; n <= 10u; ++n) {
    const u64 before = t.words;
    sweep(n, 0u, (n == 0u) ? 0u : n - 1u, 0u, true, 0u, &dig, &t);
    const u64 c = t.words - before;
    dig.put(c);
    total_oracle += d_oracle(n);
    CHECK(c == d_oracle(n));
  }
  CHECK(t.words == 1485466u);
  CHECK(total_oracle == 1485466u);
  CHECK(t.bad_unrank == 0u);
  CHECK(t.bad_rank == 0u);
  CHECK(t.bad_next == 0u);
  CHECK(dig.h == 0x6E11D4179B052285ull);
}

TEST_CASE("derange E2a: n = 11, first value 1 to 5 (ranks 0 to D/2 - 1)", "[derange]") {
  Dig dig;
  Tally t;
  const u64 half = d_oracle(11u) / 2u;
  sweep(11u, 1u, 5u, 0u, false, first_word(11u, 6u), &dig, &t);
  CHECK(t.words == half);
  CHECK(t.bad_unrank == 0u);
  CHECK(t.bad_rank == 0u);
  CHECK(t.bad_next == 0u);
  dig.put(t.words);
  CHECK(dig.h == 0x751DE9211BB176AEull);
}

TEST_CASE("derange E2b: n = 11, first value 6 to 10 (ranks D/2 to D - 1)", "[derange]") {
  Dig dig;
  Tally t;
  const u64 half = d_oracle(11u) / 2u;
  sweep(11u, 6u, 10u, half, true, 0u, &dig, &t);
  CHECK(t.words == half);
  CHECK(t.bad_unrank == 0u);
  CHECK(t.bad_rank == 0u);
  CHECK(t.bad_next == 0u);
  dig.put(t.words);
  CHECK(dig.h == 0x12AA2F5D367376ABull);
}

TEST_CASE("derange E3a: n 12 to 14 sampled ranks with 30 successors each", "[derange]") {
  Dig dig;
  E3Count c;
  for (u32 n = 12u; n <= 14u; ++n) {
    e3_n(n, &dig, &c);
  }
  CHECK(c.bad == 0u);
  CHECK(c.ranks == 3u * 50006u);
  CHECK(c.successors == 4500279u);
  CHECK(dig.h == 0xB871655CD4F2562Eull);
}

TEST_CASE("derange E3b: n 15 to 16 sampled ranks with 30 successors each", "[derange]") {
  Dig dig;
  E3Count c;
  for (u32 n = 15u; n <= 16u; ++n) {
    e3_n(n, &dig, &c);
  }
  CHECK(c.bad == 0u);
  CHECK(c.ranks == 2u * 50006u);
  CHECK(c.successors == 3000186u);
  CHECK(dig.h == 0x1B50DF3C4DB181ECull);
}

TEST_CASE("derange E4: successor chains of 100000 steps", "[derange]") {
  Dig dig;
  u64 steps = 0u;
  u64 bad = 0u;
  const u32 ns[3] = {12u, 14u, 16u};
  for (u32 i = 0u; i < 3u; ++i) {
    const u32 n = ns[i];
    const u64 dn = d_oracle(n);
    const u64 x = rng_step(0xE4ull ^ n);
    e4_chain(n, 0u, &dig, &steps, &bad);
    e4_chain(n, x % dn, &dig, &steps, &bad);
    e4_chain(n, dn - 100001u, &dig, &steps, &bad);
  }
  CHECK(bad == 0u);
  CHECK(steps == 900000u);
  CHECK(dig.h == 0x87E361444D5014C4ull);
}

TEST_CASE("derange exhaustive masks for n 0 to 5", "[derange]") {
  Dig dig;
  u64 valid_total = 0u;
  u64 invalid_total = 0u;
  u64 bad = 0u;
  for (u32 n = 0u; n <= 5u; ++n) {
    const u64 count = 1ull << (4u * n);
    u64 valid = 0u;
    u64 prev = 0u;
    bool have_prev = false;
    for (u64 m = 0u; m < count; ++m) {
      const char k = classify(m, n);
      u64 out = kSentinel;
      if (k == 'V') {
        if (derange_rank(m, n, &out) != DrResult::Ok || out != valid) {
          ++bad;
        }
        out = kSentinel;
        if (derange_unrank(n, valid, &out) != DrResult::Ok || out != m) {
          ++bad;
        }
        if (have_prev) {
          out = kSentinel;
          if (derange_next(prev, n, &out) != DrResult::Ok || out != m) {
            ++bad;
          }
        }
        dig.put(m);
        prev = m;
        have_prev = true;
        ++valid;
      } else if (!rejects(m, n)) {
        ++bad;
      }
    }
    if (have_prev) {
      u64 out = kSentinel;
      if (derange_next(prev, n, &out) != DrResult::NoNext || out != kSentinel) {
        ++bad;
      }
    }
    dig.put(valid);
    CHECK(valid == d_oracle(n));
    valid_total += valid;
    invalid_total += count - valid;
    // every bit at 4n or above, with an otherwise valid low part when there is one
    if (n < 16u) {
      for (u32 b = 4u * n; b < 64u; ++b) {
        if (!rejects((have_prev ? prev : 0u) | (1ull << b), n)) {
          ++bad;
        }
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(valid_total == 57u);
  CHECK(invalid_total == 1118424u);
  CHECK(dig.h == 0xAF45A4655EE96868ull);
}

TEST_CASE("derange invalid mask classes for n 6 to 16", "[derange]") {
  Dig dig;
  u64 att[4] = {0u, 0u, 0u, 0u};
  u64 dist[4] = {0u, 0u, 0u, 0u};
  u64 bad = 0u;
  u32 min_distinct = 1000u;
  const char cls[4] = {'A', 'B', 'C', 'D'};
  for (u32 n = 6u; n <= 16u; ++n) {
    for (u32 ci = 0u; ci < 4u; ++ci) {
      std::array<u64, kAtt> a{};
      if (!gen_class(n, cls[ci], &a)) {
        dig.put(0u);
        CHECK((n == 16u && (ci == 0u || ci == 1u)));
        continue;
      }
      for (u32 j = 0u; j < kAtt; ++j) {
        dig.put(a[j]);
        if (!rejects(a[j], n)) {
          ++bad;
        }
      }
      std::array<u64, kAtt> s = a;
      std::sort(s.begin(), s.end());
      u32 d = 1u;
      for (u32 j = 1u; j < kAtt; ++j) {
        if (s[j] != s[j - 1u]) {
          ++d;
        }
      }
      att[ci] += kAtt;
      dist[ci] += d;
      min_distinct = std::min(min_distinct, d);
    }
  }
  CHECK(bad == 0u);
  CHECK(min_distinct >= 100u);
  CHECK(att[0] == 4000u);
  CHECK(dist[0] == 4000u);
  CHECK(att[1] == 4000u);
  CHECK(dist[1] == 4000u);
  CHECK(att[2] == 4400u);
  CHECK(dist[2] == 4397u);
  CHECK(att[3] == 4400u);
  CHECK(dist[3] == 4239u);
  CHECK(dig.h == 0xF1631FD756396EA1ull);
}

TEST_CASE("derange boundary words for next, n 2 to 16", "[derange]") {
  Dig dig;
  u64 bad = 0u;
  u64 words = 0u;
  for (u32 n = 2u; n <= 16u; ++n) {
    u64 list[24];
    u32 cnt = 0u;
    u32 d[16];
    greedy(n, d, 0u, false);
    list[cnt++] = pack_digits(d, n);
    u32 e[16];
    for (u32 i = 0u; i < n; ++i) {
      e[i] = d[i];
    }
    if (next_oracle(n, e)) {
      list[cnt++] = pack_digits(e, n);
    }
    const u64 dn = d_oracle(n);
    if (dn >= 2u) {
      u64 w = kSentinel;
      if (derange_unrank(n, dn - 2u, &w) != DrResult::Ok) {
        ++bad;
      }
      list[cnt++] = w;
    }
    u32 l[16];
    greedy(n, l, 0u, true);
    list[cnt++] = pack_digits(l, n);
    for (u32 p = 0u; p + 1u < n; ++p) {
      u32 g[16];
      for (u32 i = 0u; i <= p; ++i) {
        g[i] = d[i];
      }
      greedy(n, g, p + 1u, true);
      list[cnt++] = pack_digits(g, n);
    }
    for (u32 i = 0u; i < cnt; ++i) {
      const u64 w = list[i];
      u32 digits[16];
      for (u32 j = 0u; j < n; ++j) {
        digits[j] = static_cast<u32>((w >> (4u * (n - 1u - j))) & 15u);
      }
      const bool has_next = next_oracle(n, digits);
      u64 out = kSentinel;
      const DrResult r = derange_next(w, n, &out);
      u64 rk = kSentinel;
      if (derange_rank(w, n, &rk) != DrResult::Ok) {
        ++bad;
      }
      dig.put(w);
      if (has_next) {
        u64 rk2 = kSentinel;
        if (r != DrResult::Ok || out != pack_digits(digits, n) || derange_rank(out, n, &rk2) != DrResult::Ok || rk2 != rk + 1u) {
          ++bad;
        }
        dig.put(out);
      } else {
        if (r != DrResult::NoNext || out != kSentinel || rk != dn - 1u) {
          ++bad;
        }
        dig.put(kNoNextWord);
      }
      u64 back = kSentinel;
      if (derange_unrank(n, rk, &back) != DrResult::Ok || back != w) {
        ++bad;
      }
      ++words;
    }
  }
  CHECK(bad == 0u);
  CHECK(words == 178u);
  CHECK(dig.h == 0x942FB34E98579FA6ull);
}

TEST_CASE("derange a valid low part with bits at 4n or above is BadMask, n 0 to 15", "[derange]") {
  u64 bad = 0u;
  u64 tried = 0u;
  for (u32 n = 0u; n <= 15u; ++n) {
    u64 words[4];
    u32 cnt = 0u;
    u32 d[16];
    if (n == 1u) {
      continue;  // no derangement exists
    }
    greedy(n, d, 0u, false);
    words[cnt++] = pack_digits(d, n);
    u32 g[16];
    greedy(n, g, 0u, true);
    words[cnt++] = pack_digits(g, n);
    if (n >= 3u) {
      u32 e[16];
      for (u32 i = 0u; i < n; ++i) {
        e[i] = d[i];
      }
      next_oracle(n, e);
      words[cnt++] = pack_digits(e, n);
    }
    for (u32 i = 0u; i < cnt; ++i) {
      u64 ok = kSentinel;
      if (derange_rank(words[i], n, &ok) != DrResult::Ok) {
        ++bad;  // the low part alone must be valid
      }
      for (u32 b = 4u * n; b < 64u; ++b) {
        ++tried;
        if (!rejects(words[i] | (1ull << b), n)) {
          ++bad;
        }
      }
      const u64 high = ~((1ull << (4u * n)) - 1ull);
      ++tried;
      if (!rejects(words[i] | high, n)) {
        ++bad;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(tried > 1000u);
}
