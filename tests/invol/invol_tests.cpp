// Tests for core/invol. Evidence label: unit tests only. Expected digests come from tools/invol_ref.py (stdlib only); the in-test oracles use methods that differ from the
// library: a table-free direct successor rule on the value list, a pairing formula for I_n (sum of C(n, 2k) (2k - 1)!!), and a cycle walk for the invalid-mask classes.
// Digest: word-wise FNV-1a 64: h = (h ^ x) * 0x100000001B3, offset 0xCBF29CE484222325.
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <vector>
#include "invol.h"

namespace {
using lumora::invol::InvResult;
using lumora::invol::invol_count;
using lumora::invol::invol_next;
using lumora::invol::invol_rank;
using lumora::invol::invol_unrank;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kSentinel = 0xDEADBEEFDEADBEEFull;
constexpr u64 kNoNextWord = 0xFFFFFFFFFFFFFFFFull;
constexpr u64 kFnvOff = 0xCBF29CE484222325ull;
constexpr u64 kFnvPrime = 0x100000001B3ull;
constexpr u64 kGold = 0x9E3779B97F4A7C15ull;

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

// I_n by the pairing formula: the sum over k of C(n, 2k) (2k - 1)!!. Every term is at most I_n, so nothing overflows up to n = 31.
u64 i_oracle(u32 n) {
  u64 total = 0u;
  u64 c = 1u;   // C(n, j)
  u64 df = 1u;  // (j - 1)!! for even j
  for (u32 j = 0u; j <= n; j += 2u) {
    total += c * df;
    if (j + 2u > n) {
      break;
    }
    c = c * (n - j) / (j + 1u);
    c = c * (n - j - 1u) / (j + 2u);
    df *= (j + 1u);
  }
  return total;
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

// Test-side classification by first failing property: 'V' valid, 'A' a bit at 4n or above, 'B' a value at or above n, 'C' a repeated value, 'D' all values distinct and below n with a
// 3-cycle, 'E' distinct values, no 3-cycle, a cycle of length 4 or more.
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
  bool three = false;
  bool longer = false;
  for (u32 i = 0u; i < n; ++i) {
    u32 len = 1u;
    u32 j = p[i];
    while (j != i) {
      j = p[j];
      ++len;
    }
    if (len == 3u) {
      three = true;
    }
    if (len >= 4u) {
      longer = true;
    }
  }
  if (three) {
    return 'D';
  }
  return longer ? 'E' : 'V';
}

// Table-free direct successor: the rightmost position that can take a larger value, then every remaining free position a fixed point. False for the last involution.
bool succ_oracle(u32 n, u32* p) {
  u32 fm = 0u;  // positions forced by the whole word
  for (u32 j = 0u; j < n; ++j) {
    if (p[j] > j) {
      fm |= 1u << p[j];
    }
  }
  for (u32 s = 0u; s < n; ++s) {
    const u32 q = n - 1u - s;
    if (p[q] > q) {
      fm &= ~(1u << p[q]);
    }
    if (((fm >> q) & 1u) != 0u) {
      continue;
    }
    u32 v = (p[q] > q ? p[q] : q) + 1u;
    while (v < n && ((fm >> v) & 1u) != 0u) {
      ++v;
    }
    if (v < n) {
      for (u32 j = q + 1u; j < n; ++j) {
        if (j == v) {
          p[j] = q;
        } else if (((fm >> j) & 1u) == 0u) {
          p[j] = j;
        }
      }
      p[q] = v;
      return true;
    }
  }
  return false;
}

u64 ident(u32 n) {
  u32 p[16];
  for (u32 i = 0u; i < n; ++i) {
    p[i] = i;
  }
  return pack_p(p, n);
}

// One call of each function, returning the result code and the value (kSentinel when nothing was written).
InvResult do_rank(u64 m, u32 n, u64* v) {
  *v = kSentinel;
  return invol_rank(m, n, v);
}
InvResult do_unrank(u32 n, u64 r, u64* v) {
  *v = kSentinel;
  return invol_unrank(n, r, v);
}
InvResult do_next(u64 m, u32 n, u64* v) {
  *v = kSentinel;
  return invol_next(m, n, v);
}
InvResult do_count(u32 n, u64* v) {
  *v = kSentinel;
  return invol_count(n, v);
}

// Counters: each check that is wrong bumps bad; a case ends with one CHECK(bad == 0u).
// Number of distinct values in a list (sorts the list).
u64 distinct_count(std::vector<u64>& v) {
  std::sort(v.begin(), v.end());
  return static_cast<u64>(std::unique(v.begin(), v.end()) - v.begin());
}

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

void expect_rank(Bad& b, u64 m, u32 n, InvResult res, u64 val) {
  u64 v = 0u;
  const InvResult r = do_rank(m, n, &v);
  b.chk(r == res);
  b.chk(v == val);
}
void expect_unrank(Bad& b, u32 n, u64 rank, InvResult res, u64 val) {
  u64 v = 0u;
  const InvResult r = do_unrank(n, rank, &v);
  b.chk(r == res);
  b.chk(v == val);
}
void expect_next(Bad& b, u64 m, u32 n, InvResult res, u64 val) {
  u64 v = 0u;
  const InvResult r = do_next(m, n, &v);
  b.chk(r == res);
  b.chk(v == val);
}

// Walks the ranks first_rank to last_rank: unrank(r) is carried as the word, rank(word) must give r, next(word) must equal unrank(r + 1) (NoNext at the last rank), the words
// increase, and with_oracle also compares the table-free successor of every word. Returns the digest of the words (and the NoNext word when final_sentinel).
struct Walk {
  u64 digest = 0u;
  u64 count = 0u;
};

Walk walk_range(Bad& b, u32 n, u64 first_rank, u64 last_rank, bool with_oracle, bool final_sentinel) {
  Walk w;
  Dig d;
  const u64 total = i_oracle(n);
  u64 word = 0u;
  b.chk(do_unrank(n, first_rank, &word) == InvResult::Ok);
  u32 p[16];
  unpack_p(word, n, p);
  for (u64 r = first_rank; r <= last_rank; ++r) {
    // word is the library's unrank(r), carried from the previous step (unrank(r + 1) there)
    u64 back = 0u;
    b.chk(do_rank(word, n, &back) == InvResult::Ok);
    b.chk(back == r);
    u64 nx = 0u;
    const InvResult nr = do_next(word, n, &nx);
    const bool last = (r + 1u == total);
    u64 nxt_word = 0u;
    if (last) {
      b.chk(nr == InvResult::NoNext);
      b.chk(nx == kSentinel);
    } else {
      b.chk(nr == InvResult::Ok);
      b.chk(do_unrank(n, r + 1u, &nxt_word) == InvResult::Ok);
      b.chk(nx == nxt_word);
      b.chk(nxt_word > word);
    }
    d.put(word);
    if (with_oracle) {
      b.chk(pack_p(p, n) == word);
      const bool more = succ_oracle(n, p);
      b.chk(more == !last);
      if (more) {
        b.chk(pack_p(p, n) == nxt_word);
      }
    }
    word = nxt_word;
    ++w.count;
  }
  if (final_sentinel) {
    d.put(kNoNextWord);
  }
  w.digest = d.h;
  return w;
}

struct SeqGold {
  u32 n;
  u64 digest;
};
// Golden digests of the whole enumeration for n = 0 to 15 (tools/invol_ref.py scan N: seq_digest).
constexpr SeqGold kSeqGold[16] = {
    {0u, 0xF7CD76F84B148E60ull},
    {1u, 0xF7CD76F84B148E60ull},
    {2u, 0x2F2607E798AA9AB1ull},
    {3u, 0x14E44D3830C520F3ull},
    {4u, 0x1C28D8BFC1DE2A0Eull},
    {5u, 0x8AE2650446DEE660ull},
    {6u, 0x0CB4B3080A620C90ull},
    {7u, 0x47F43BD2C5B1B008ull},
    {8u, 0x736F753EB5F41766ull},
    {9u, 0xAAF52B7618C52B02ull},
    {10u, 0x3259A2AB3CBF2822ull},
    {11u, 0x570EBC198A5FB172ull},
    {12u, 0x1D7DAD24CF9F886Eull},
    {13u, 0x7143F0D60F5E5E56ull},
    {14u, 0x5B06714A032AB326ull},
    {15u, 0x78462D1B266D27B6ull}};
// Golden sample digests for n = 0 to 16 (scan N: sample_digest).
constexpr u64 kSampleGold[17] = {
    0x41D6077FA78F3FD5ull,
    0x41D6077FA78F3FD5ull,
    0xAFA4628D4FB54545ull,
    0xBC30C9E57BD99B0Dull,
    0x067A99D89BB334BEull,
    0xCE11CDDE8F9A8350ull,
    0x87DD85E632BD54EDull,
    0xA4C885A84B2E039Cull,
    0xD3A3CD64D4FABC0Full,
    0xE2CDFFFAD4CEF5B8ull,
    0x6A78123F8F58090Aull,
    0xE460F5BFC9D531ABull,
    0x109056FAC816C3B1ull,
    0x0021CC1EC5D9B793ull,
    0x140DDBE744A8EDB4ull,
    0xF7237B013D96B4AFull,
    0x7D0DD0DECF9C2878ull};
// n = 16: the involutions grouped by the first value k (the group k holds I_15 words for k = 0 and I_14 words for k >= 1, in rank order); digests of the words of each group,
// and for the last group the NoNext word after the last word (scan 16: first=k digest).
constexpr u64 kGroup16Gold[16] = {
    0xEB1528128CC0747Dull,
    0x7B228D03CC6AC2EDull,
    0x89602A66A3834765ull,
    0xDEC98240607FDA0Dull,
    0x77C2F4F9187A2385ull,
    0xB3BA117A7FC4FD7Dull,
    0xB3F97EBCC9162385ull,
    0x7FFDC5A5290C174Dull,
    0x7709B33C24E8F775ull,
    0x6BDDBED5B945251Dull,
    0x43AB20ABB24B3DF5ull,
    0x9CC0960698C9CB5Dull,
    0x41DC826CDCC9061Dull,
    0x0A962CCE26FECA7Dull,
    0x3C2F3F53F39FB7DDull,
    0x49400D81C38F462Eull};

void run_exhaustive(u32 lo, u32 hi, bool with_oracle) {
  for (u32 n = lo; n <= hi; ++n) {
    Bad b;
    const u64 total = i_oracle(n);
    const Walk w = walk_range(b, n, 0u, total - 1u, with_oracle, true);
    b.chk(w.count == total);
    b.chk(w.digest == kSeqGold[n].digest);
    u64 c = 0u;
    b.chk(do_count(n, &c) == InvResult::Ok);
    b.chk(c == total);
    CHECK(b.n == 0u);
  }
}

// Ranks of the group g of n = 16 (g = 0 starts at 0, g = k >= 1 at I_15 + (k - 1) I_14).
void run_group16(u32 g) {
  Bad b;
  const u64 i15 = i_oracle(15u);
  const u64 i14 = i_oracle(14u);
  const u64 first = (g == 0u) ? 0u : (i15 + static_cast<u64>(g - 1u) * i14);
  const u64 size = (g == 0u) ? i15 : i14;
  const Walk w = walk_range(b, 16u, first, first + size - 1u, false, g == 15u);
  b.chk(w.count == size);
  b.chk(w.digest == kGroup16Gold[g]);
  CHECK(b.n == 0u);
}
}  // namespace

TEST_CASE("invol header examples", "[invol]") {
  Bad b;
  const u64 ex[] = {1u, 1u, 2u, 4u, 10u, 26u, 76u, 232u, 764u, 2620u, 9496u, 35696u, 140152u};
  for (u32 n = 0u; n < 13u; ++n) {
    u64 v = 0u;
    b.chk(do_count(n, &v) == InvResult::Ok);
    b.chk(v == ex[n]);
  }
  u64 v = 0u;
  b.chk(do_count(16u, &v) == InvResult::Ok && v == 46206736u);
  b.chk(do_count(20u, &v) == InvResult::Ok && v == 23758664096ull);
  b.chk(do_count(30u, &v) == InvResult::Ok && v == 606917269909048576ull);
  b.chk(do_count(31u, &v) == InvResult::Ok && v == 3666624057550245376ull);
  b.chk(do_count(32u, &v) == InvResult::TooLarge && v == kSentinel);
  b.chk(do_count(4294967295u, &v) == InvResult::TooLarge && v == kSentinel);

  expect_rank(b, 0x01u, 2u, InvResult::Ok, 0u);
  expect_rank(b, 0x10u, 2u, InvResult::Ok, 1u);
  expect_rank(b, 0x012u, 3u, InvResult::Ok, 0u);
  expect_rank(b, 0x021u, 3u, InvResult::Ok, 1u);
  expect_rank(b, 0x102u, 3u, InvResult::Ok, 2u);
  expect_rank(b, 0x210u, 3u, InvResult::Ok, 3u);
  const u64 w4[10] = {0x0123u, 0x0132u, 0x0213u, 0x0321u, 0x1023u, 0x1032u, 0x2103u, 0x2301u, 0x3120u, 0x3210u};
  for (u32 r = 0u; r < 10u; ++r) {
    expect_rank(b, w4[r], 4u, InvResult::Ok, r);
    expect_unrank(b, 4u, r, InvResult::Ok, w4[r]);
    if (r + 1u < 10u) {
      expect_next(b, w4[r], 4u, InvResult::Ok, w4[r + 1u]);
    } else {
      expect_next(b, w4[r], 4u, InvResult::NoNext, kSentinel);
    }
  }
  expect_rank(b, 0x32104u, 5u, InvResult::Ok, 20u);
  expect_rank(b, 0x43210u, 5u, InvResult::Ok, 25u);
  expect_rank(b, 0x0123456789ABCDEFull, 16u, InvResult::Ok, 0u);
  expect_rank(b, 0xFEDCBA9876543210ull, 16u, InvResult::Ok, 46206735u);
  expect_rank(b, 0u, 0u, InvResult::Ok, 0u);
  expect_rank(b, 0u, 1u, InvResult::Ok, 0u);
  expect_rank(b, 0x1u, 1u, InvResult::BadMask, kSentinel);
  expect_rank(b, 0x120u, 3u, InvResult::BadMask, kSentinel);
  expect_rank(b, 0x1000u, 3u, InvResult::BadMask, kSentinel);
  expect_rank(b, 0x1123u, 4u, InvResult::BadMask, kSentinel);
  expect_rank(b, 0x1034u, 4u, InvResult::BadMask, kSentinel);
  expect_rank(b, 0x1230u, 4u, InvResult::BadMask, kSentinel);
  expect_rank(b, 0x1u, 0u, InvResult::BadMask, kSentinel);

  expect_unrank(b, 5u, 20u, InvResult::Ok, 0x32104u);
  expect_unrank(b, 6u, 50u, InvResult::Ok, 0x321045u);
  expect_unrank(b, 8u, 500u, InvResult::Ok, 0x43510267u);
  expect_unrank(b, 10u, 1000u, InvResult::Ok, 0x321457689u);
  expect_unrank(b, 12u, 100000u, InvResult::Ok, 0x7925B36081A4ull);
  expect_unrank(b, 14u, 1000000u, InvResult::Ok, 0x4132097685DBCAull);
  expect_unrank(b, 16u, 10000000u, InvResult::Ok, 0x0F53C26EA98B4D71ull);
  expect_unrank(b, 16u, 23103368u, InvResult::Ok, 0x63B14507A982CEDFull);
  expect_unrank(b, 16u, 0u, InvResult::Ok, 0x0123456789ABCDEFull);
  expect_unrank(b, 16u, 1u, InvResult::Ok, 0x0123456789ABCDFEull);
  expect_unrank(b, 16u, 46206735u, InvResult::Ok, 0xFEDCBA9876543210ull);
  expect_unrank(b, 0u, 0u, InvResult::Ok, 0u);
  expect_unrank(b, 1u, 0u, InvResult::Ok, 0u);
  expect_unrank(b, 4u, 10u, InvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 1u, 1u, InvResult::RankTooLarge, kSentinel);
  expect_unrank(b, 0u, 1u, InvResult::RankTooLarge, kSentinel);

  expect_next(b, 0x0123u, 4u, InvResult::Ok, 0x0132u);
  expect_next(b, 0x0132u, 4u, InvResult::Ok, 0x0213u);
  expect_next(b, 0x0321u, 4u, InvResult::Ok, 0x1023u);
  expect_next(b, 0x1032u, 4u, InvResult::Ok, 0x2103u);
  expect_next(b, 0x3210u, 4u, InvResult::NoNext, kSentinel);
  expect_next(b, 0x102u, 3u, InvResult::Ok, 0x210u);
  expect_next(b, 0x210u, 3u, InvResult::NoNext, kSentinel);
  expect_next(b, 0x01u, 2u, InvResult::Ok, 0x10u);
  expect_next(b, 0x10u, 2u, InvResult::NoNext, kSentinel);
  expect_next(b, 0x0123456789ABCDEFull, 16u, InvResult::Ok, 0x0123456789ABCDFEull);
  expect_next(b, 0xFEDCBA9786543210ull, 16u, InvResult::Ok, 0xFEDCBA9876543210ull);
  expect_next(b, 0xFEDCBA9876543210ull, 16u, InvResult::NoNext, kSentinel);
  expect_next(b, 0u, 1u, InvResult::NoNext, kSentinel);
  expect_next(b, 0u, 0u, InvResult::NoNext, kSentinel);
  CHECK(b.checks > 150u);
  CHECK(b.n == 0u);
}

TEST_CASE("invol count", "[invol]") {
  Bad b;
  Dig d;
  for (u32 n = 0u; n <= 31u; ++n) {
    u64 v = 0u;
    b.chk(do_count(n, &v) == InvResult::Ok);
    b.chk(v == i_oracle(n));
    d.put(v);
    if (n >= 2u) {
      u64 a = 0u;
      u64 c = 0u;
      b.chk(do_count(n - 1u, &a) == InvResult::Ok);
      b.chk(do_count(n - 2u, &c) == InvResult::Ok);
      b.chk(v == a + static_cast<u64>(n - 1u) * c);
    }
  }
  b.chk(d.h == 0xE7ABF04E3088346Dull);
  const u32 big[] = {32u, 33u, 40u, 64u, 100u, 65536u, 4294967294u, 4294967295u};
  for (u32 i = 0u; i < 8u; ++i) {
    u64 v = 0u;
    b.chk(do_count(big[i], &v) == InvResult::TooLarge);
    b.chk(v == kSentinel);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("invol exhaustive n 0 to 13", "[invol]") { run_exhaustive(0u, 13u, true); }
TEST_CASE("invol exhaustive n 14", "[invol]") { run_exhaustive(14u, 14u, true); }
TEST_CASE("invol exhaustive n 15", "[invol]") { run_exhaustive(15u, 15u, false); }
TEST_CASE("invol n 16 groups 0 to 5", "[invol]") {
  for (u32 g = 0u; g <= 5u; ++g) {
    run_group16(g);
  }
}
TEST_CASE("invol n 16 groups 6 to 15", "[invol]") {
  for (u32 g = 6u; g <= 15u; ++g) {
    run_group16(g);
  }
}

// Every mask below 16^n for n = 0 to 6 (no bit at 4n or above): the valid masks in numeric order have the ranks 0, 1, 2, ..., every other mask is BadMask from rank and next,
// and the class counts equal the reference (tools/invol_ref.py classes N).
TEST_CASE("invol invalid classes exhaustive n 0 to 6", "[invol]") {
  struct Cls {
    u64 v, b, c, d, e;
  };
  const Cls gold[7] = {{1u, 0u, 0u, 0u, 0u}, {1u, 15u, 0u, 0u, 0u}, {2u, 252u, 2u, 0u, 0u}, {4u, 4069u, 21u, 2u, 0u}, {10u, 65280u, 232u, 8u, 6u}, {26u, 1045451u, 3005u, 40u, 54u}, {76u, 16730560u, 45936u, 200u, 444u}};
  Bad b;
  for (u32 n = 0u; n <= 6u; ++n) {
    u64 limit = 1u;
    for (u32 i = 0u; i < n; ++i) {
      limit *= 16u;
    }
    u64 cnt[5] = {0u, 0u, 0u, 0u, 0u};
    for (u64 m = 0u; m < limit; ++m) {
      const char k = classify(m, n);
      u64 v = 0u;
      u64 w = 0u;
      const InvResult rr = do_rank(m, n, &v);
      const InvResult rn = do_next(m, n, &w);
      if (k == 'V') {
        b.chk(rr == InvResult::Ok);
        b.chk(v == cnt[0]);
        b.chk(rn == InvResult::Ok || rn == InvResult::NoNext);
        ++cnt[0];
      } else {
        b.chk(rr == InvResult::BadMask);
        b.chk(rn == InvResult::BadMask);
        b.chk(v == kSentinel);
        b.chk(w == kSentinel);
        ++cnt[k == 'B' ? 1u : (k == 'C' ? 2u : (k == 'D' ? 3u : 4u))];
      }
    }
    b.chk(cnt[0] == gold[n].v);
    b.chk(cnt[1] == gold[n].b);
    b.chk(cnt[2] == gold[n].c);
    b.chk(cnt[3] == gold[n].d);
    b.chk(cnt[4] == gold[n].e);
    b.chk(cnt[0] == i_oracle(n));
  }
  CHECK(b.n == 0u);
}

// Class A: a valid low part and one or more bits at 4n or above. The valid words are the first, the second, the middle, the second last and the last involution of n.
// Distinct class A masks per n = 0 to 15 (5 words with each of the 64 - 4n single bits and with all bits from 4n up; n = 16 has none).
constexpr u64 kADistinct[16] = {65u, 61u, 114u, 212u, 245u, 225u, 205u, 185u, 165u, 145u, 125u, 105u, 85u, 65u, 45u, 25u};

TEST_CASE("invol class A valid low part plus high bits", "[invol]") {
  Bad b;
  u64 calls = 0u;
  for (u32 n = 0u; n < 16u; ++n) {
    std::vector<u64> seen;
    const u64 total = i_oracle(n);
    const u64 ranks[5] = {0u, (total > 1u) ? 1u : 0u, total / 2u, (total >= 2u) ? total - 2u : 0u, total - 1u};
    for (u32 k = 0u; k < 5u; ++k) {
      u64 word = 0u;
      b.chk(do_unrank(n, ranks[k], &word) == InvResult::Ok);
      u64 ok = 0u;
      b.chk(do_rank(word, n, &ok) == InvResult::Ok);
      for (u32 bit = 4u * n; bit < 64u; ++bit) {
        const u64 bad = word | (1ull << bit);
        seen.push_back(bad);
        expect_rank(b, bad, n, InvResult::BadMask, kSentinel);
        expect_next(b, bad, n, InvResult::BadMask, kSentinel);
        ++calls;
      }
      seen.push_back(word | (0xFFFFFFFFFFFFFFFFull << (4u * n)));
      expect_rank(b, word | (0xFFFFFFFFFFFFFFFFull << (4u * n)), n, InvResult::BadMask, kSentinel);
      expect_next(b, word | (0xFFFFFFFFFFFFFFFFull << (4u * n)), n, InvResult::BadMask, kSentinel);
    }
    const u64 att = static_cast<u64>(seen.size());
    const u64 dis = distinct_count(seen);
    b.chk(att == 5u * (64u - 4u * n + 1u));
    b.chk(dis == kADistinct[n]);
  }
  // n = 16: nothing above 4n; the same words stay valid and every 64-bit word is a candidate mask.
  expect_rank(b, 0xFEDCBA9876543210ull, 16u, InvResult::Ok, 46206735u);
  b.chk(classify(0xFFFFFFFFFFFFFFFFull, 16u) == 'C');
  expect_rank(b, 0xFFFFFFFFFFFFFFFFull, 16u, InvResult::BadMask, kSentinel);
  b.chk(calls == 5u * (64u * 16u - 4u * 120u));
  CHECK(b.n == 0u);
}

namespace {
// A random valid involution of n elements by random pairing, with its fixed-point list.
u64 random_involution(u32 n, u64& rng) {
  u32 p[16];
  for (u32 i = 0u; i < n; ++i) {
    p[i] = i;
  }
  bool done[16] = {false, false, false, false, false, false, false, false, false, false, false, false, false, false, false, false};
  for (u32 i = 0u; i < n; ++i) {
    if (done[i]) {
      continue;
    }
    done[i] = true;
    rng = rng_step(rng);
    if ((rng >> 7u) % 3u == 0u) {
      continue;
    }
    rng = rng_step(rng);
    const u32 j = static_cast<u32>((rng >> 5u) % n);
    if (j != i && !done[j]) {
      done[j] = true;
      p[i] = j;
      p[j] = i;
    }
  }
  return pack_p(p, n);
}

// Applies one cycle (a[0] -> a[1] -> ... -> a[len - 1] -> a[0]) on fixed points a of the word.
u64 with_cycle(u64 word, u32 n, const u32* a, u32 len) {
  u32 p[16];
  unpack_p(word, n, p);
  for (u32 k = 0u; k < len; ++k) {
    p[a[k]] = a[(k + 1u) % len];
  }
  return pack_p(p, n);
}
}  // namespace

// Attempts and distinct masks per class B, C, D, E for n = 3 to 16 (60 random involutions per n, fixed seed).
constexpr u64 kBcdeAttempts[14][4] = {
    {2340u, 360u, 42u, 0u},
    {2880u, 720u, 104u, 26u},
    {3300u, 1200u, 278u, 40u},
    {3600u, 1800u, 592u, 112u},
    {3780u, 2520u, 926u, 152u},
    {3840u, 3360u, 1576u, 218u},
    {3780u, 4320u, 1534u, 218u},
    {3600u, 5400u, 2664u, 324u},
    {3300u, 6600u, 3220u, 374u},
    {2880u, 7920u, 4464u, 412u},
    {2340u, 9360u, 6096u, 436u},
    {1680u, 10920u, 9016u, 520u},
    {900u, 12600u, 9430u, 512u},
    {0u, 14400u, 12256u, 552u}};
constexpr u64 kBcdeDistinct[14][4] = {
    {156u, 18u, 2u, 0u},
    {480u, 96u, 8u, 2u},
    {1045u, 328u, 40u, 4u},
    {1740u, 806u, 128u, 28u},
    {2646u, 1652u, 434u, 72u},
    {3072u, 2602u, 808u, 136u},
    {3528u, 3964u, 1354u, 194u},
    {3420u, 5098u, 2400u, 298u},
    {3245u, 6464u, 3150u, 366u},
    {2880u, 7916u, 4464u, 412u},
    {2340u, 9350u, 6096u, 436u},
    {1680u, 10918u, 9016u, 520u},
    {900u, 12598u, 9430u, 512u},
    {0u, 14400u, 12256u, 552u}};

// Valid low parts with one bad property: B a value at or above n, C a repeated value, D a 3-cycle, E a longer cycle; the class is checked with the test-side classifier too.
TEST_CASE("invol classes B C D E by construction n 3 to 16", "[invol]") {
  Bad b;
  u64 rng = 0x1234567ull;
  u64 made[5] = {0u, 0u, 0u, 0u, 0u};
  for (u32 n = 3u; n <= 16u; ++n) {
    std::vector<u64> cls[4];  // B, C, D, E masks of this n
    for (u32 round = 0u; round < 60u; ++round) {
      const u64 base = random_involution(n, rng);
      b.chk(classify(base, n) == 'V');
      u32 p[16];
      unpack_p(base, n, p);
      // B: one nibble set to every value from n to 15 (none at n = 16)
      for (u32 i = 0u; i < n; ++i) {
        for (u32 x = n; x < 16u; ++x) {
          const u32 sh = 4u * (n - 1u - i);
          const u64 bad = (base & ~(0xFull << sh)) | (static_cast<u64>(x) << sh);
          cls[0].push_back(bad);
          b.chk(classify(bad, n) == 'B');
          expect_rank(b, bad, n, InvResult::BadMask, kSentinel);
          expect_next(b, bad, n, InvResult::BadMask, kSentinel);
          ++made[0];
        }
      }
      // C: one nibble overwritten by the value of another position (all values stay below n)
      for (u32 i = 0u; i < n; ++i) {
        for (u32 j = 0u; j < n; ++j) {
          if (p[i] == p[j]) {
            continue;
          }
          const u32 sh = 4u * (n - 1u - i);
          const u64 bad = (base & ~(0xFull << sh)) | (static_cast<u64>(p[j]) << sh);
          cls[1].push_back(bad);
          b.chk(classify(bad, n) == 'C');
          expect_rank(b, bad, n, InvResult::BadMask, kSentinel);
          expect_next(b, bad, n, InvResult::BadMask, kSentinel);
          ++made[1];
        }
      }
      // D and E: cycles on fixed points of the base
      u32 fx[16];
      u32 nf = 0u;
      for (u32 i = 0u; i < n; ++i) {
        if (p[i] == i) {
          fx[nf] = i;
          ++nf;
        }
      }
      for (u32 a = 0u; a + 2u < nf; ++a) {
        for (u32 c = a + 1u; c + 1u < nf; ++c) {
          for (u32 e = c + 1u; e < nf; ++e) {
            const u32 t1[3] = {fx[a], fx[c], fx[e]};
            const u32 t2[3] = {fx[a], fx[e], fx[c]};
            const u64 w1 = with_cycle(base, n, t1, 3u);
            const u64 w2 = with_cycle(base, n, t2, 3u);
            cls[2].push_back(w1);
            cls[2].push_back(w2);
            b.chk(classify(w1, n) == 'D');
            b.chk(classify(w2, n) == 'D');
            expect_rank(b, w1, n, InvResult::BadMask, kSentinel);
            expect_next(b, w1, n, InvResult::BadMask, kSentinel);
            expect_rank(b, w2, n, InvResult::BadMask, kSentinel);
            expect_next(b, w2, n, InvResult::BadMask, kSentinel);
            made[2] += 2u;
          }
        }
      }
      for (u32 len = 4u; len <= nf && len <= 8u; ++len) {
        u32 cyc[8];
        for (u32 k = 0u; k < len; ++k) {
          cyc[k] = fx[k];
        }
        const u64 w1 = with_cycle(base, n, cyc, len);
        u32 rev[8];
        for (u32 k = 0u; k < len; ++k) {
          rev[k] = cyc[len - 1u - k];
        }
        const u64 w2 = with_cycle(base, n, rev, len);
        cls[3].push_back(w1);
        cls[3].push_back(w2);
        b.chk(classify(w1, n) == 'E');
        b.chk(classify(w2, n) == 'E');
        expect_rank(b, w1, n, InvResult::BadMask, kSentinel);
        expect_next(b, w1, n, InvResult::BadMask, kSentinel);
        expect_rank(b, w2, n, InvResult::BadMask, kSentinel);
        expect_next(b, w2, n, InvResult::BadMask, kSentinel);
        made[3] += 2u;
      }
    }
    // The full cycle 0 -> 1 -> ... -> n - 1 -> 0 and its reverse (a 3-cycle for n = 3, a longer cycle above)
    u32 all[16];
    for (u32 i = 0u; i < n; ++i) {
      all[i] = i;
    }
    const u64 full = with_cycle(ident(n), n, all, n);
    const char want = (n == 3u) ? 'D' : 'E';
    b.chk(classify(full, n) == want);
    expect_rank(b, full, n, InvResult::BadMask, kSentinel);
    expect_next(b, full, n, InvResult::BadMask, kSentinel);
    ++made[4];
    for (u32 k = 0u; k < 4u; ++k) {
      const u64 att = static_cast<u64>(cls[k].size());
      const u64 dis = distinct_count(cls[k]);
        b.chk(att == kBcdeAttempts[n - 3u][k]);
      b.chk(dis == kBcdeDistinct[n - 3u][k]);
    }
  }
  b.chk(made[0] > 1000u);
  b.chk(made[1] > 10000u);
  b.chk(made[2] > 200u);
  b.chk(made[3] > 200u);
  b.chk(made[4] == 14u);
  CHECK(b.n == 0u);
}

// Next at the boundaries of every n = 0 to 16: for each q, the last word with q leading fixed points (the tail reversed) whose successor changes position q - 1, the first word
// with p(q) above q, the first, last, second last and middle words; each compared with the table-free successor, rank + 1, and NoNext at the end.
TEST_CASE("invol next boundaries for every n", "[invol]") {
  Bad b;
  u64 words = 0u;
  for (u32 n = 0u; n <= 16u; ++n) {
    const u64 total = i_oracle(n);
    u64 list[64];
    u32 cnt = 0u;
    for (u32 q = 0u; q < n; ++q) {
      u32 p[16];
      for (u32 i = 0u; i < n; ++i) {
        p[i] = (i < q) ? i : (n - 1u - (i - q));
      }
      list[cnt] = pack_p(p, n);
      ++cnt;
      for (u32 i = 0u; i < n; ++i) {
        p[i] = i;
      }
      if (q + 1u < n) {
        p[q] = q + 1u;
        p[q + 1u] = q;
        list[cnt] = pack_p(p, n);
        ++cnt;
      }
    }
    const u64 ranks[5] = {0u, (total > 1u) ? 1u : 0u, total / 2u, (total >= 2u) ? total - 2u : 0u, total - 1u};
    for (u32 k = 0u; k < 5u; ++k) {
      u64 w = 0u;
      b.chk(do_unrank(n, ranks[k], &w) == InvResult::Ok);
      list[cnt] = w;
      ++cnt;
    }
    for (u32 k = 0u; k < cnt; ++k) {
      u32 p[16];
      unpack_p(list[k], n, p);
      b.chk(classify(list[k], n) == 'V');
      const bool more = succ_oracle(n, p);
      u64 r = 0u;
      b.chk(do_rank(list[k], n, &r) == InvResult::Ok);
      if (more) {
        const u64 want = pack_p(p, n);
        expect_next(b, list[k], n, InvResult::Ok, want);
        u64 r2 = 0u;
        b.chk(do_rank(want, n, &r2) == InvResult::Ok);
        b.chk(r2 == r + 1u);
        b.chk(r + 1u < total);
      } else {
        expect_next(b, list[k], n, InvResult::NoNext, kSentinel);
        b.chk(r + 1u == total);
      }
      ++words;
    }
  }
  b.chk(words > 300u);
  CHECK(b.n == 0u);
}

// Nothing is written to *out on any failure, and a null pointer is checked first (before the size, mask and rank checks).
TEST_CASE("invol nothing written on failure and check order", "[invol]") {
  Bad b;
  b.chk(invol_count(5u, nullptr) == InvResult::NullArgument);
  b.chk(invol_count(32u, nullptr) == InvResult::NullArgument);
  b.chk(invol_rank(0x0123u, 4u, nullptr) == InvResult::NullArgument);
  b.chk(invol_rank(0x1u, 17u, nullptr) == InvResult::NullArgument);
  b.chk(invol_unrank(4u, 0u, nullptr) == InvResult::NullArgument);
  b.chk(invol_unrank(17u, 99u, nullptr) == InvResult::NullArgument);
  b.chk(invol_next(0x0123u, 4u, nullptr) == InvResult::NullArgument);
  b.chk(invol_next(0x3210u, 4u, nullptr) == InvResult::NullArgument);
  b.chk(invol_next(0x1u, 17u, nullptr) == InvResult::NullArgument);
  // size before mask before rank
  expect_rank(b, 0x1ull, 17u, InvResult::BadArgument, kSentinel);
  expect_rank(b, 0x0123u, 17u, InvResult::BadArgument, kSentinel);
  expect_rank(b, 0x0123u, 4294967295u, InvResult::BadArgument, kSentinel);
  expect_next(b, 0x1ull, 17u, InvResult::BadArgument, kSentinel);
  expect_next(b, 0x0123u, 17u, InvResult::BadArgument, kSentinel);
  expect_next(b, 0x0123u, 4294967295u, InvResult::BadArgument, kSentinel);
  expect_unrank(b, 17u, 0u, InvResult::BadArgument, kSentinel);
  expect_unrank(b, 17u, 0xFFFFFFFFFFFFFFFFull, InvResult::BadArgument, kSentinel);
  expect_unrank(b, 4294967295u, 0u, InvResult::BadArgument, kSentinel);
  expect_rank(b, 0x1ull, 4u, InvResult::BadMask, kSentinel);
  expect_next(b, 0x1ull, 4u, InvResult::BadMask, kSentinel);
  // the mask check comes before the NoNext test: the last word with a bad high bit is BadMask
  expect_next(b, 0x13210ull, 4u, InvResult::BadMask, kSentinel);
  // RankTooLarge for the rank I_n and above at every n, the boundary rank I_n - 1 is fine
  for (u32 n = 0u; n <= 16u; ++n) {
    const u64 total = i_oracle(n);
    expect_unrank(b, n, total, InvResult::RankTooLarge, kSentinel);
    expect_unrank(b, n, total + 1u, InvResult::RankTooLarge, kSentinel);
    expect_unrank(b, n, 0xFFFFFFFFFFFFFFFFull, InvResult::RankTooLarge, kSentinel);
    u64 v = 0u;
    b.chk(do_unrank(n, total - 1u, &v) == InvResult::Ok);
    b.chk(v != kSentinel);
  }
  CHECK(b.n == 0u);
}

// Sampled ranks: 2000 pseudo-random ranks r_k = ((k * kGold) mod 2^64) mod I_n for n = 5 to 16; the digest of (r, unrank(r), next(unrank(r)) or the NoNext word) equals the digest
// the reference gets by streaming its enumeration, and rank inverts unrank.
TEST_CASE("invol sampled ranks against the reference", "[invol]") {
  Bad b;
  for (u32 n = 5u; n <= 16u; ++n) {
    const u64 total = i_oracle(n);
    Dig d;
    for (u32 k = 0u; k < 2000u; ++k) {
      const u64 r = (static_cast<u64>(k) * kGold) % total;
      u64 w = 0u;
      b.chk(do_unrank(n, r, &w) == InvResult::Ok);
      u64 back = 0u;
      b.chk(do_rank(w, n, &back) == InvResult::Ok);
      b.chk(back == r);
      u64 nx = 0u;
      const InvResult res = do_next(w, n, &nx);
      d.put(r);
      d.put(w);
      d.put(res == InvResult::Ok ? nx : kNoNextWord);
    }
    b.chk(d.h == kSampleGold[n]);
  }
  CHECK(b.n == 0u);
}
