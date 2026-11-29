// Tests for core/setpart. Expected values come from the header examples, from FNV-1a 64-bit digests made by tools/setpart_ref.py (Python standard library only; Bell
// numbers by a Stirling sum and the binomial recurrence, completion counts by a closed form, words by a depth-first enumeration; see docs/setpart.md), and from
// test-only oracles of a different method than the library: a digit loop for validity and the invalid-mask classes, the binomial recurrence and the Touchard
// congruence for the counts, a closed-form completion count for the size of each prefix class, a depth-first odometer for the lists, and the order checks
// rank(unrank(r)) = r and next(unrank(r)) = unrank(r + 1). Extents G1 to G9 are listed in docs/setpart.md. Checks are collected in counters and asserted once per case
// (a loop of millions of calls is one assertion). No unsigned difference is compared to zero anywhere.
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

#include "setpart.h"

namespace {
using lumora::setpart::SpResult;
using lumora::setpart::setpart_count;
using lumora::setpart::setpart_next;
using lumora::setpart::setpart_rank;
using lumora::setpart::setpart_unrank;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u64 kFnv0 = 0xcbf29ce484222325ull;
constexpr u64 kFnvP = 0x100000001b3ull;
constexpr u64 kSent = 0xFEEDFACECAFEBEEFull;  // never a valid output: no valid mask has the digit F and it is above every B_n for n <= 15
constexpr u64 kNone = ~0ull;                  // "no next word" in a digest

u64 fold(u64 h, u64 v) { return (h ^ v) * kFnvP; }

u64 sm(u64* s) {  // splitmix64 step
  *s += 0x9E3779B97F4A7C15ull;
  u64 z = *s;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

constexpr u64 kBell[26] = {1u, 1u, 2u, 5u, 15u, 52u, 203u, 877u, 4140u, 21147u, 115975u, 678570u, 4213597u, 27644437u, 190899322u, 1382958545u, 10480142147ull, 82864869804ull, 682076806159ull, 5832742205057ull, 51724158235372ull, 474869816156751ull, 4506715738447323ull, 44152005855084346ull, 445958869294805289ull, 4638590332229999353ull};

constexpr u64 kDigestG4 = 0xC2FCDF155AC245D7ULL;
constexpr u64 kTotalG4 = 5034585u;
constexpr u64 kDigestChainFirst = 0xAF12767A034A57EFULL;  // the first 200000 words are the same masks for n = 13, 14, 15 (leading digits are 0)
constexpr u64 kDigestChainLast[3] = {0x7522673C02B28617ULL, 0x1992CE91ADBD3908ULL, 0xD9B62CE0B1849EE4ULL};
constexpr u64 kDigestSample[3] = {0x9E398A25C0003750ULL, 0xE475422E403D70A4ULL, 0xCE5023F2F47C7E10ULL};
constexpr u64 kDigestG6 = 0xB9210AC4F04C8ACBULL;
constexpr u32 kCasesG6 = 19999u;
constexpr u32 kPerNG6[16] = {0u, 1u, 3u, 8u, 23u, 75u, 278u, 1155u, 1411u, 1667u, 1923u, 2179u, 2435u, 2691u, 2947u, 3203u};
constexpr u64 kDigestG6b[3] = {0x2584BA4031653474ULL, 0x45D09207AD61A929ULL, 0xE936EC05AE0F9A58ULL};

struct ClassRow {
  u32 kind;  // 1 A, 2 B, 3 C, 4 D1, 5 D2
  u32 n;
  u32 attempts;
  u32 distinct;
  u64 digest;
};
constexpr ClassRow kClassRows[] = {
    {1, 0, 400, 400, 0xCC1BD5DE928808C4ULL},  // A
    {1, 1, 400, 400, 0x40444639185FCE73ULL},  // A
    {1, 2, 400, 400, 0x0F5637FFB8A45EF5ULL},  // A
    {1, 3, 400, 400, 0xDEA51DC7D8C6A212ULL},  // A
    {1, 4, 400, 400, 0x77C289C60D04F532ULL},  // A
    {1, 5, 400, 400, 0x85FF0256451B11A9ULL},  // A
    {1, 6, 400, 400, 0xDFE8FBAC8F46B444ULL},  // A
    {1, 7, 400, 400, 0x9FF1589C360415BCULL},  // A
    {1, 8, 400, 400, 0x26034C82C3418662ULL},  // A
    {1, 9, 400, 400, 0x5482EB190E737D60ULL},  // A
    {1, 10, 400, 400, 0x0F4C4E6819DCC278ULL},  // A
    {1, 11, 400, 400, 0x3DD453D6AFE393FAULL},  // A
    {1, 12, 400, 400, 0x175A0E97F4028867ULL},  // A
    {1, 13, 400, 400, 0x72767EFFD820C617ULL},  // A
    {1, 14, 403, 400, 0x57BC6AA28A772FF5ULL},  // A
    {1, 15, 428, 400, 0x8578006D50D74574ULL},  // A
    {4, 1, 211, 200, 0xA1E4176039B0A1D6ULL},  // D1
    {4, 2, 201, 200, 0x3222770450B813AFULL},  // D1
    {4, 3, 200, 200, 0xE05AE624FF2AA683ULL},  // D1
    {4, 4, 200, 200, 0x5732F29FDBC6A12EULL},  // D1
    {4, 5, 200, 200, 0x1C519484B716F9A2ULL},  // D1
    {4, 6, 200, 200, 0x911D1A936AA1E728ULL},  // D1
    {4, 7, 200, 200, 0x69F4FA4A2A49910EULL},  // D1
    {4, 8, 200, 200, 0x756AEEE12F3BC828ULL},  // D1
    {4, 9, 200, 200, 0xDC9704E683202440ULL},  // D1
    {4, 10, 200, 200, 0xEF9DC1ED31C17A78ULL},  // D1
    {4, 11, 200, 200, 0xB2280286F3E23793ULL},  // D1
    {4, 12, 200, 200, 0x87CBFC85A427CB99ULL},  // D1
    {4, 13, 200, 200, 0x58C424DE6550C872ULL},  // D1
    {4, 14, 201, 200, 0xC2F29CCF35446AB6ULL},  // D1
    {4, 15, 215, 200, 0xE62A212D66843753ULL},  // D1
    {2, 7, 420, 400, 0x7B51C35D2BE3C71FULL},  // B
    {2, 8, 425, 400, 0xF777572C97F4815AULL},  // B
    {2, 9, 429, 400, 0xE077B24A73E30C9CULL},  // B
    {2, 10, 423, 400, 0x3664026857C9C5ECULL},  // B
    {2, 11, 427, 400, 0xC9A9942158352773ULL},  // B
    {2, 12, 427, 400, 0x92094CD5F67943E6ULL},  // B
    {2, 13, 428, 400, 0x7C531535BC72D2F7ULL},  // B
    {2, 14, 432, 400, 0x61CEE7F97CFC8406ULL},  // B
    {2, 15, 426, 400, 0xAF8AC373F65859D1ULL},  // B
    {3, 7, 6579, 400, 0xE6663EFC03594169ULL},  // C
    {3, 8, 6013, 400, 0x33F7CE5DB56829D9ULL},  // C
    {3, 9, 6610, 400, 0xADF962725E18F399ULL},  // C
    {3, 10, 6629, 400, 0x47EBD716B9512243ULL},  // C
    {3, 11, 6485, 400, 0xEA40D9AE2A04A78CULL},  // C
    {3, 12, 6834, 400, 0xB25E7A5F8E21AAA7ULL},  // C
    {3, 13, 6985, 400, 0x10F86A30C5B13492ULL},  // C
    {3, 14, 6401, 400, 0x77B8E76E00159604ULL},  // C
    {3, 15, 5933, 400, 0x34DBB6611188A6ACULL},  // C
    {5, 7, 287, 200, 0xB6A7B01EAF8E3610ULL},  // D2
    {5, 8, 298, 200, 0x2C0FA22AF7631F18ULL},  // D2
    {5, 9, 270, 200, 0x0AE930BFB33B09B9ULL},  // D2
    {5, 10, 265, 200, 0xDB92C3F34975FD70ULL},  // D2
    {5, 11, 280, 200, 0x79F302A22B62718BULL},  // D2
    {5, 12, 288, 200, 0xD133D7C4FB638CCFULL},  // D2
    {5, 13, 272, 200, 0xE51B93BF82503C8AULL},  // D2
    {5, 14, 269, 200, 0x6025A125E0055A43ULL},  // D2
    {5, 15, 276, 200, 0x168314DCCB4C691FULL},  // D2
};

// ---- oracles ---------------------------------------------------------------------------------------------------------------------
// Class of an arbitrary mask at n <= 15 by precedence: 'A' a bit at 4 n or above, 'B' a_0 != 0, 'C' a digit above 1 + the largest before it, 'V' valid.
char classify(u64 m, u32 n) {
  if ((m >> (4u * n)) != 0u) return 'A';
  bool skip = false;
  bool first = true;
  u32 top = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 v = static_cast<u32>((m >> (4u * (n - 1u - i))) & 15u);
    if (first) {
      if (v != 0u) return 'B';
      first = false;
    } else if (v > top + 1u) {
      skip = true;
      break;
    }
    if (v > top) top = v;
  }
  return skip ? 'C' : 'V';
}

// The digits after position 0 contain a digit above 1 + the largest before it (the largest starts at a_0, whatever it is). Used for the overlay D2 = B with a later skip.
bool skip_after(u64 m, u32 n) {
  u32 top = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 v = static_cast<u32>((m >> (4u * (n - 1u - i))) & 15u);
    if (i == 0u) {
      top = v;
    } else {
      if (v > top + 1u) return true;
      if (v > top) top = v;
    }
  }
  return false;
}

u64 binom[27][27];
bool binom_done = false;
void make_binom() {
  if (binom_done) return;
  for (u32 i = 0u; i <= 26u; ++i) {
    binom[i][0] = 1u;
    for (u32 j = 1u; j <= 26u; ++j) binom[i][j] = i == 0u ? 0u : binom[i - 1u][j - 1u] + binom[i - 1u][j];
  }
  binom_done = true;
}

// The number of ways to finish r more digits with k blocks open: sum over j of C(r, j) k^j B_(r - j) (r + k at most 15 keeps every term at most B_15).
u64 finish_count(u32 r, u32 k) {
  make_binom();
  u64 total = 0u;
  u64 kp = 1u;
  for (u32 j = 0u; j <= r; ++j) {
    total += binom[r][j] * kp * kBell[r - j];
    kp *= k;
  }
  return total;
}

// Depth-first odometer over the words of length n in lexicographic order. top[i] is the largest digit among d[0..i].
struct Dfs {
  u32 n = 0u;
  u32 d[16] = {};
  u32 top[16] = {};
  void first(u32 len) {
    n = len;
    for (u32 i = 0u; i < 16u; ++i) {
      d[i] = 0u;
      top[i] = 0u;
    }
  }
  bool step() {  // false at the last word
    u32 i = n;
    while (i > 1u) {
      --i;
      if (d[i] <= top[i - 1u]) {
        ++d[i];
        top[i] = d[i] > top[i - 1u] ? d[i] : top[i - 1u];
        for (u32 j = i + 1u; j < n; ++j) {
          d[j] = 0u;
          top[j] = top[i];
        }
        return true;
      }
    }
    return false;
  }
  u64 mask() const {
    u64 m = 0u;
    for (u32 i = 0u; i < n; ++i) m = (m << 4u) | d[i];
    return m;
  }
};

u64 last_mask(u32 n) {  // the last word: 0, 1, ..., n - 1
  u64 m = 0u;
  for (u32 i = 0u; i < n; ++i) m = (m << 4u) | i;
  return m;
}

// The largest word with the given prefix (p digits, valid): after it every digit opens a new block. n - p at most 14, so the shifts are at most 56.
u64 prefix_last(u64 prefix, u32 p, u32 n) {
  u32 top = 0u;
  for (u32 i = 0u; i < p; ++i) {
    const u32 v = static_cast<u32>((prefix >> (4u * (p - 1u - i))) & 15u);
    if (v > top) top = v;
  }
  u64 m = prefix;
  for (u32 j = 0u; j < n - p; ++j) m = (m << 4u) | (top + 1u + j);
  return m;
}

// Results with a sentinel: a failing call must not touch *out.
struct R {
  SpResult res;
  u64 val;
};
R do_rank(u64 m, u32 n) {
  u64 o = kSent;
  const SpResult s = setpart_rank(m, n, &o);
  return {s, o};
}
R do_unrank(u32 n, u64 r) {
  u64 o = kSent;
  const SpResult s = setpart_unrank(n, r, &o);
  return {s, o};
}
R do_next(u64 m, u32 n) {
  u64 o = kSent;
  const SpResult s = setpart_next(m, n, &o);
  return {s, o};
}
R do_count(u32 n) {
  u64 o = kSent;
  const SpResult s = setpart_count(n, &o);
  return {s, o};
}
bool fails_cleanly(R r, SpResult want) { return r.res == want && r.val == kSent; }
}  // namespace

TEST_CASE("setpart header examples", "[setpart]") {
  u32 bad = 0u;
  const u32 cn[15] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15, 25};
  const u64 cv[15] = {1ull, 1ull, 2ull, 5ull, 15ull, 52ull, 203ull, 877ull, 4140ull, 21147ull, 115975ull, 678570ull, 4213597ull, 1382958545ull, 4638590332229999353ull};
  for (u32 i = 0u; i < 15u; ++i) {
    const R r = do_count(cn[i]);
    if (r.res != SpResult::Ok || r.val != cv[i]) ++bad;
  }
  if (!fails_cleanly(do_count(26u), SpResult::TooLarge)) ++bad;
  if (!fails_cleanly(do_count(4294967295u), SpResult::TooLarge)) ++bad;
  // rank order for n = 3 and n = 4
  const u64 m3[5] = {0x000, 0x001, 0x010, 0x011, 0x012};
  for (u32 i = 0u; i < 5u; ++i) {
    const R r = do_rank(m3[i], 3u);
    if (r.res != SpResult::Ok || r.val != i) ++bad;
  }
  const u64 m4[15] = {0x0, 0x1, 0x10, 0x11, 0x12, 0x100, 0x101, 0x102, 0x110, 0x111, 0x112, 0x120, 0x121, 0x122, 0x123};
  for (u32 i = 0u; i < 15u; ++i) {
    const R r = do_rank(m4[i], 4u);
    if (r.res != SpResult::Ok || r.val != i) ++bad;
  }
  struct RankEx {
    u64 mask;
    u32 n;
    u64 rank;
  };
  const RankEx rex[] = {{0x01201, 5u, 36u}, {0x00120, 5u, 11u}, {0x01234, 5u, 51u}, {0x123456789ABCDEull, 15u, 1382958544ull}, {0u, 15u, 0u}, {0u, 0u, 0u}};
  for (const RankEx& e : rex) {
    const R r = do_rank(e.mask, e.n);
    if (r.res != SpResult::Ok || r.val != e.rank) ++bad;
  }
  struct BadEx {
    u64 mask;
    u32 n;
  };
  const BadEx bex[] = {{0x10, 2u}, {0x002, 3u}, {0x013, 3u}, {0x100, 2u}, {0x1, 0u}, {0x1000000000000000ull, 15u}};
  for (const BadEx& e : bex) {
    if (!fails_cleanly(do_rank(e.mask, e.n), SpResult::BadMask)) ++bad;
    if (!fails_cleanly(do_next(e.mask, e.n), SpResult::BadMask)) ++bad;
  }
  struct UnEx {
    u32 n;
    u64 rank;
    u64 mask;
  };
  const UnEx uex[] = {{5u, 20u, 0x1012ull},         {6u, 100u, 0x11101ull},       {8u, 1000u, 0x1002233ull},       {10u, 50000u, 0x112232324ull},
                      {12u, 1000000u, 0x10220345042ull}, {15u, 12345678u, 0x120234135001ull}, {15u, 1000000000u, 0x1231456527891Aull}, {15u, 1u, 0x1ull},
                      {15u, 1382958544ull, 0x123456789ABCDEull}, {4u, 14u, 0x123ull},      {0u, 0u, 0u}};
  for (const UnEx& e : uex) {
    const R r = do_unrank(e.n, e.rank);
    if (r.res != SpResult::Ok || r.val != e.mask) ++bad;
  }
  if (!fails_cleanly(do_unrank(3u, 5u), SpResult::RankTooLarge)) ++bad;
  if (!fails_cleanly(do_unrank(0u, 1u), SpResult::RankTooLarge)) ++bad;
  struct NxEx {
    u64 mask;
    u32 n;
    u64 next;  // kNone for NoNext
  };
  const NxEx nex[] = {{0x1, 3u, 0x10}, {0x11, 3u, 0x12}, {0x12, 3u, kNone}, {0x122, 4u, 0x123}, {0x123, 4u, kNone}, {0x0, 4u, 0x1},
                      {0x123456789ABCDDull, 15u, 0x123456789ABCDEull}, {0x123456789ABCDEull, 15u, kNone}, {0u, 0u, kNone}};
  for (const NxEx& e : nex) {
    const R r = do_next(e.mask, e.n);
    if (e.next == kNone) {
      if (!fails_cleanly(r, SpResult::NoNext)) ++bad;
    } else if (r.res != SpResult::Ok || r.val != e.next) {
      ++bad;
    }
  }
  CHECK(bad == 0u);
}

TEST_CASE("setpart count: constants, binomial recurrence, Touchard congruence, TooLarge", "[setpart]") {
  make_binom();
  u32 bad = 0u;
  for (u32 n = 0u; n <= 25u; ++n) {
    const R r = do_count(n);
    if (r.res != SpResult::Ok || r.val != kBell[n]) ++bad;
    // oracle: B_n = sum over k < n of C(n - 1, k) B_k (exact in u64 for n <= 25)
    u64 s = n == 0u ? 1u : 0u;
    for (u32 k = 0u; n > 0u && k < n; ++k) s += binom[n - 1u][k] * kBell[k];
    if (s != kBell[n]) ++bad;
  }
  // Touchard: B_(n + p) = B_n + B_(n + 1) modulo the prime p
  const u32 primes[9] = {2, 3, 5, 7, 11, 13, 17, 19, 23};
  for (u32 pi = 0u; pi < 9u; ++pi) {
    const u32 p = primes[pi];
    for (u32 n = 0u; n + p <= 25u; ++n) {
      const u64 lhs = do_count(n + p).val % p;
      const u64 rhs = (do_count(n).val + do_count(n + 1u).val) % p;
      if (lhs != rhs) ++bad;
    }
  }
  const u32 big[] = {26u, 27u, 31u, 32u, 63u, 64u, 65u, 255u, 2147483648u, 4294967295u};
  for (u32 n : big) {
    if (!fails_cleanly(do_count(n), SpResult::TooLarge)) ++bad;
  }
  CHECK(bad == 0u);
  CHECK(kBell[25] == 4638590332229999353ull);
}

TEST_CASE("setpart check order, no write on failure, null output", "[setpart]") {
  u32 bad = 0u;
  const u32 ns[] = {0u, 1u, 5u, 14u, 15u, 16u, 17u, 25u, 26u, 64u, 4294967295u};
  for (u32 n : ns) {
    if (setpart_count(n, nullptr) != SpResult::NullArgument) ++bad;
    if (setpart_rank(0u, n, nullptr) != SpResult::NullArgument) ++bad;
    if (setpart_rank(~0ull, n, nullptr) != SpResult::NullArgument) ++bad;
    if (setpart_unrank(n, 0u, nullptr) != SpResult::NullArgument) ++bad;
    if (setpart_unrank(n, ~0ull, nullptr) != SpResult::NullArgument) ++bad;
    if (setpart_next(0u, n, nullptr) != SpResult::NullArgument) ++bad;
    if (setpart_next(~0ull, n, nullptr) != SpResult::NullArgument) ++bad;
  }
  // size limit before mask and rank
  const u32 over[] = {16u, 17u, 25u, 26u, 64u, 4294967295u};
  for (u32 n : over) {
    if (!fails_cleanly(do_rank(0u, n), SpResult::BadArgument)) ++bad;
    if (!fails_cleanly(do_rank(~0ull, n), SpResult::BadArgument)) ++bad;
    if (!fails_cleanly(do_rank(0x10, n), SpResult::BadArgument)) ++bad;
    if (!fails_cleanly(do_next(0u, n), SpResult::BadArgument)) ++bad;
    if (!fails_cleanly(do_next(~0ull, n), SpResult::BadArgument)) ++bad;
    if (!fails_cleanly(do_unrank(n, 0u), SpResult::BadArgument)) ++bad;
    if (!fails_cleanly(do_unrank(n, ~0ull), SpResult::BadArgument)) ++bad;
  }
  // count: n = 16..25 is fine, 26 is TooLarge even with a null-free output
  for (u32 n = 16u; n <= 25u; ++n) {
    if (do_count(n).res != SpResult::Ok) ++bad;
  }
  // mask before NoNext, rank limit after the size limit
  if (!fails_cleanly(do_next(0x13, 3u), SpResult::BadMask)) ++bad;
  if (!fails_cleanly(do_next(0x1000, 3u), SpResult::BadMask)) ++bad;
  if (!fails_cleanly(do_unrank(15u, ~0ull), SpResult::RankTooLarge)) ++bad;
  if (!fails_cleanly(do_unrank(15u, kBell[15]), SpResult::RankTooLarge)) ++bad;
  if (do_unrank(15u, kBell[15] - 1u).res != SpResult::Ok) ++bad;
  for (u32 n = 0u; n <= 15u; ++n) {
    if (!fails_cleanly(do_unrank(n, kBell[n]), SpResult::RankTooLarge)) ++bad;
    if (!fails_cleanly(do_unrank(n, kBell[n] + 1u), SpResult::RankTooLarge)) ++bad;
    const R last = do_unrank(n, kBell[n] - 1u);
    if (last.res != SpResult::Ok || last.val != last_mask(n)) ++bad;
    if (!fails_cleanly(do_next(last_mask(n), n), SpResult::NoNext)) ++bad;
    const R first = do_unrank(n, 0u);
    if (first.res != SpResult::Ok || first.val != 0u) ++bad;
    const R rl = do_rank(last_mask(n), n);
    if (rl.res != SpResult::Ok || rl.val != kBell[n] - 1u) ++bad;
  }
  // guard cells: a failing call leaves the cell and both neighbours alone, a good call writes only the cell
  u64 g[3] = {kSent, kSent, kSent};
  if (setpart_count(26u, &g[1]) != SpResult::TooLarge || g[0] != kSent || g[1] != kSent || g[2] != kSent) ++bad;
  if (setpart_rank(0x10, 2u, &g[1]) != SpResult::BadMask || g[0] != kSent || g[1] != kSent || g[2] != kSent) ++bad;
  if (setpart_next(0x12, 3u, &g[1]) != SpResult::NoNext || g[0] != kSent || g[1] != kSent || g[2] != kSent) ++bad;
  if (setpart_unrank(3u, 5u, &g[1]) != SpResult::RankTooLarge || g[0] != kSent || g[1] != kSent || g[2] != kSent) ++bad;
  if (setpart_count(25u, &g[1]) != SpResult::Ok || g[0] != kSent || g[1] != kBell[25] || g[2] != kSent) ++bad;
  g[1] = kSent;
  if (setpart_unrank(15u, 1u, &g[1]) != SpResult::Ok || g[0] != kSent || g[1] != 1u || g[2] != kSent) ++bad;
  g[1] = kSent;
  if (setpart_rank(0x12, 3u, &g[1]) != SpResult::Ok || g[0] != kSent || g[1] != 4u || g[2] != kSent) ++bad;
  g[1] = kSent;
  if (setpart_next(0x11, 3u, &g[1]) != SpResult::Ok || g[0] != kSent || g[1] != 0x12u || g[2] != kSent) ++bad;
  CHECK(bad == 0u);
}

TEST_CASE("setpart G4: every word for n = 0..12 against a depth-first odometer", "[setpart]") {
  u64 digest = kFnv0;
  u64 total = 0u;
  u64 bad = 0u;
  for (u32 n = 0u; n <= 12u; ++n) {
    Dfs dfs;
    dfs.first(n);
    if (do_count(n).val != kBell[n]) ++bad;
    u64 cur = dfs.mask();
    for (u64 r = 0u; r < kBell[n]; ++r) {
      digest = fold(digest, cur);
      ++total;
      const R u = do_unrank(n, r);
      const R k = do_rank(cur, n);
      if (u.res != SpResult::Ok || u.val != cur) ++bad;
      if (k.res != SpResult::Ok || k.val != r) ++bad;
      const R nx = do_next(cur, n);
      const bool more = dfs.step();
      if (more) {
        const u64 want = dfs.mask();
        if (nx.res != SpResult::Ok || nx.val != want) ++bad;
        cur = want;
      } else if (!fails_cleanly(nx, SpResult::NoNext)) {
        ++bad;
      }
      if (more != (r + 1u < kBell[n])) ++bad;
    }
  }
  CHECK(bad == 0u);
  CHECK(total == kTotalG4);
  CHECK(digest == kDigestG4);
}

TEST_CASE("setpart G5: full sweep of every mask below 16^n for n = 1..6", "[setpart]") {
  u64 bad = 0u;
  for (u32 n = 1u; n <= 6u; ++n) {
    u64 v = 0u;
    u64 cb = 0u;
    u64 cc = 0u;
    u64 d2 = 0u;
    u64 seen = 0u;  // valid masks seen so far: in numeric order they are in rank order
    const u64 limit = 1ull << (4u * n);
    for (u64 m = 0u; m < limit; ++m) {
      const char c = classify(m, n);
      const R r = do_rank(m, n);
      const R nx = do_next(m, n);
      if (c == 'V') {
        ++v;
        if (r.res != SpResult::Ok || r.val != seen) ++bad;
        if (seen + 1u < kBell[n]) {
          if (nx.res != SpResult::Ok || do_unrank(n, seen + 1u).val != nx.val) ++bad;
        } else if (!fails_cleanly(nx, SpResult::NoNext)) {
          ++bad;
        }
        if (do_unrank(n, seen).val != m) ++bad;
        ++seen;
      } else {
        if (!fails_cleanly(r, SpResult::BadMask) || !fails_cleanly(nx, SpResult::BadMask)) ++bad;
        if (c == 'B') {
          ++cb;
          if (skip_after(m, n)) ++d2;
        } else if (c == 'C') {
          ++cc;
        } else {
          ++bad;  // class A cannot occur below 16^n
        }
      }
    }
    if (v != kBell[n]) ++bad;
    if (cb != 15u * (limit >> 4u)) ++bad;
    if (cc != (limit >> 4u) - kBell[n]) ++bad;
    if (v + cb + cc != limit) ++bad;
    const u64 d2want[7] = {0u, 0u, 91u, 2080u, 38494u, 665807u, 11176141u};
    if (d2 != d2want[n]) ++bad;
  }
  CHECK(bad == 0u);
}

TEST_CASE("setpart G8: invalid-mask classes A to D2, seeded samples", "[setpart]") {
  u64 bad = 0u;
  for (const ClassRow& row : kClassRows) {
    const u32 n = row.n;
    const u64 low_mask = n == 0u ? 0u : (1ull << (4u * n)) - 1u;
    const u32 target = row.kind <= 3u ? 400u : 200u;
    u64 seed = 0x5E7A27C0DEull ^ (static_cast<u64>(row.kind) << 40u) ^ n;
    std::set<u64> seen;
    u32 attempts = 0u;
    u64 digest = kFnv0;
    while (seen.size() < target && attempts < 100000u) {
      const u64 x = sm(&seed);
      const u64 y = sm(&seed);
      ++attempts;
      u64 m = 0u;
      if (row.kind == 1u || row.kind == 4u) {
        const u64 hi = (y >> (4u * n)) << (4u * n);
        if (hi == 0u) continue;
        const u64 low = x & low_mask;
        if (row.kind == 4u && classify(low, n) == 'V') continue;
        m = low | hi;
      } else {
        m = x & low_mask;
        const char c = classify(m, n);
        if (row.kind == 2u && c != 'B') continue;
        if (row.kind == 3u && c != 'C') continue;
        if (row.kind == 5u && !(c == 'B' && skip_after(m, n))) continue;
      }
      if (!seen.insert(m).second) continue;
      digest = fold(digest, m);
      const char want = row.kind == 1u || row.kind == 4u ? 'A' : (row.kind == 2u || row.kind == 5u ? 'B' : 'C');
      if (classify(m, n) != want) ++bad;
      if (!fails_cleanly(do_rank(m, n), SpResult::BadMask)) ++bad;
      if (!fails_cleanly(do_next(m, n), SpResult::BadMask)) ++bad;
    }
    if (attempts != row.attempts || seen.size() != row.distinct || digest != row.digest) ++bad;
  }
  // class A edges: the lowest high bit, bit 63, every high bit at once, with the valid word 0 and the last word, for every n
  for (u32 n = 0u; n <= 15u; ++n) {
    const u64 lowest = 1ull << (4u * n);
    const u64 cand[] = {lowest, 1ull << 63u, ~0ull, ~0ull << (4u * n), lowest | last_mask(n), (1ull << 63u) | last_mask(n), lowest << 1u};
    for (u64 m : cand) {
      if (classify(m, n) != 'A') ++bad;
      if (!fails_cleanly(do_rank(m, n), SpResult::BadMask)) ++bad;
      if (!fails_cleanly(do_next(m, n), SpResult::BadMask)) ++bad;
    }
  }
  CHECK(bad == 0u);
}

TEST_CASE("setpart G6: last word of each prefix class, and the first word after it", "[setpart]") {
  u64 bad = 0u;
  u64 digest = kFnv0;
  u32 cases = 0u;
  u32 short_cases = 0u;
  u32 per_n[16] = {};
  for (u32 n = 1u; n <= 15u; ++n) {
    for (u32 p = 1u; p <= n; ++p) {
      const bool all = p <= 7u;
      const u32 count = all ? static_cast<u32>(kBell[p]) : 256u;
      u64 seed = 0x9E1F0000ull + static_cast<u64>(n) * 64u + p;
      for (u32 i = 0u; i < count; ++i) {
        const u64 pr = all ? i : sm(&seed) % kBell[p];
        const R pm = do_unrank(p, pr);
        if (pm.res != SpResult::Ok || classify(pm.val, p) != 'V') {
          ++bad;
          continue;
        }
        const u64 prefix = pm.val;
        const u64 first = prefix << (4u * (n - p));
        const u64 last = prefix_last(prefix, p, n);
        u32 top = 0u;
        for (u32 j = 0u; j < p; ++j) {
          const u32 v = static_cast<u32>((prefix >> (4u * (p - 1u - j))) & 15u);
          if (v > top) top = v;
        }
        const u64 size = finish_count(n - p, top + 1u);  // words with this prefix
        const R rf = do_rank(first, n);
        const R rl = do_rank(last, n);
        if (rf.res != SpResult::Ok || rl.res != SpResult::Ok || classify(last, n) != 'V') {
          ++bad;
          continue;
        }
        if (rl.val != rf.val + size - 1u) ++bad;
        if (do_unrank(n, rl.val).val != last || do_unrank(n, rf.val).val != first) ++bad;
        const R nx = do_next(last, n);
        u64 nv = kNone;
        if (rl.val + 1u < kBell[n]) {
          const R un = do_unrank(n, rl.val + 1u);
          if (nx.res != SpResult::Ok || nx.val != un.val || do_rank(nx.val, n).val != rl.val + 1u) ++bad;
          // the next word is the first word of the next prefix class of the same length
          const R succ = do_next(prefix, p);
          if (succ.res != SpResult::Ok || (succ.val << (4u * (n - p))) != nx.val) ++bad;
          nv = nx.val;
        } else {
          if (!fails_cleanly(nx, SpResult::NoNext)) ++bad;
          if (!fails_cleanly(do_next(prefix, p), SpResult::NoNext)) ++bad;
        }
        digest = fold(fold(fold(fold(fold(digest, n), p), prefix), last), nv);
        ++cases;
        ++per_n[n];
        if (p <= 3u) ++short_cases;
      }
    }
  }
  CHECK(bad == 0u);
  CHECK(cases == kCasesG6);
  CHECK(short_cases == 108u);
  CHECK(digest == kDigestG6);
  u32 per_bad = 0u;
  for (u32 n = 1u; n <= 15u; ++n) {
    if (per_n[n] != kPerNG6[n]) ++per_bad;
  }
  CHECK(per_bad == 0u);
}

TEST_CASE("setpart G6b: seeded prefix boundaries at n = 13, 14, 15", "[setpart]") {
  u64 bad = 0u;
  for (u32 t = 0u; t < 3u; ++t) {
    const u32 n = 13u + t;
    u64 seed = 0xB00D0000ull + n;
    u64 digest = kFnv0;
    for (u32 i = 0u; i < 1000u; ++i) {
      const u64 z1 = sm(&seed);
      const u64 z2 = sm(&seed);
      const u32 p = 4u + static_cast<u32>(z1 % 9u);
      const R pm = do_unrank(p, z2 % kBell[p]);
      const u64 last = prefix_last(pm.val, p, n);
      const R rl = do_rank(last, n);
      const R nx = do_next(last, n);
      u64 nv = kNone;
      if (rl.res != SpResult::Ok || do_unrank(n, rl.val).val != last) ++bad;
      if (rl.val + 1u < kBell[n]) {
        if (nx.res != SpResult::Ok || nx.val != do_unrank(n, rl.val + 1u).val) ++bad;
        nv = nx.val;
      } else if (!fails_cleanly(nx, SpResult::NoNext)) {
        ++bad;
      }
      digest = fold(fold(fold(fold(digest, p), pm.val), last), nv);
    }
    if (digest != kDigestG6b[t]) ++bad;
  }
  CHECK(bad == 0u);
}

TEST_CASE("setpart G7: n = 13, 14, 15 first and last 200000 words as next chains, and 300000 seeded ranks", "[setpart]") {
  u64 bad = 0u;
  for (u32 t = 0u; t < 3u; ++t) {
    const u32 n = 13u + t;
    for (u32 part = 0u; part < 2u; ++part) {
      const u64 start = part == 0u ? 0u : kBell[n] - 200000u;
      u64 digest = kFnv0;
      u64 cur = do_unrank(n, start).val;
      for (u64 i = 0u; i < 200000u; ++i) {
        const u64 r = start + i;
        digest = fold(fold(digest, r), cur);
        if (do_rank(cur, n).val != r) ++bad;
        const R nx = do_next(cur, n);
        if (r + 1u < kBell[n]) {
          if (nx.res != SpResult::Ok || nx.val != do_unrank(n, r + 1u).val) ++bad;
          cur = nx.val;
        } else if (!fails_cleanly(nx, SpResult::NoNext)) {
          ++bad;
        }
      }
      if (digest != (part == 0u ? kDigestChainFirst : kDigestChainLast[t])) ++bad;
    }
    u64 seed = 0x5EED5000ull + n;
    u64 digest = kFnv0;
    for (u32 i = 0u; i < 300000u; ++i) {
      const u64 r = sm(&seed) % kBell[n];
      const R u = do_unrank(n, r);
      digest = fold(fold(digest, r), u.val);
      if (u.res != SpResult::Ok || do_rank(u.val, n).val != r) ++bad;
      const R nx = do_next(u.val, n);
      if (r + 1u < kBell[n]) {
        if (nx.res != SpResult::Ok || nx.val != do_unrank(n, r + 1u).val) ++bad;
      } else if (!fails_cleanly(nx, SpResult::NoNext)) {
        ++bad;
      }
    }
    if (digest != kDigestSample[t]) ++bad;
  }
  CHECK(bad == 0u);
}
