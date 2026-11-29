// Tests for core/cycperm. Evidence label: unit tests only. Expected digests come from tools/cycperm_ref.py (stdlib only); the in-test oracles use methods that differ from the library:
// a table-free direct successor rule on the value list (walks along the assigned edges, no counting), a cycle decomposition for the invalid-mask classes, the product (n - 1)! for the
// count, Sattolo's algorithm for random cyclic permutations, and round trips. Digest: word-wise FNV-1a 64: h = (h ^ x) * 0x100000001B3, offset 0xCBF29CE484222325.
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "cycperm.h"

namespace {
using lumora::cycperm::CycResult;
using lumora::cycperm::cycperm_count;
using lumora::cycperm::cycperm_next;
using lumora::cycperm::cycperm_rank;
using lumora::cycperm::cycperm_unrank;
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

CycResult do_count(u32 n, u64* out) { return cycperm_count(n, out); }
CycResult do_rank(u64 m, u32 n, u64* out) { return cycperm_rank(m, n, out); }
CycResult do_unrank(u32 n, u64 r, u64* out) { return cycperm_unrank(n, r, out); }
CycResult do_next(u64 m, u32 n, u64* out) { return cycperm_next(m, n, out); }

u64 fact_oracle(u32 k) {
  u64 f = 1u;
  for (u32 j = 2u; j <= k; ++j) {
    f *= static_cast<u64>(j);
  }
  return f;
}

// C_n by the product (n - 1)!.
u64 c_oracle(u32 n) { return n < 2u ? 1u : fact_oracle(n - 1u); }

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

// Test-side classification by first failing property: 'V' valid, 'A' a bit at 4n or above, 'B' a value at or above n, 'C' a repeated value (all values below n), 'D' a permutation
// with at least one fixed point (n at least 2), 'E' a permutation without fixed point and with at least two cycles. The cycles are found by decomposition.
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
  if (n == 0u) {
    return 'V';
  }
  u32 seen = 0u;
  u32 cycles = 0u;
  bool fixed_point = false;
  for (u32 i = 0u; i < n; ++i) {
    if (((seen >> i) & 1u) != 0u) {
      continue;
    }
    ++cycles;
    u32 len = 0u;
    u32 j = i;
    while (((seen >> j) & 1u) == 0u) {
      seen |= 1u << j;
      j = p[j];
      ++len;
    }
    if (len == 1u) {
      fixed_point = true;
    }
  }
  if (cycles == 1u) {
    return 'V';
  }
  return fixed_point ? 'D' : 'E';
}

// True when p(i) = v would close a cycle with the assigned positions 0 to i - 1: a walk from v along the assigned edges ends in i.
bool closes_at(const u32* p, u32 i, u32 v) {
  u32 x = v;
  while (x < i) {
    x = p[x];
  }
  return x == i;
}

// Completes the prefix p[0..from-1]: every position takes the smallest (or largest) value that is unused and closes no short cycle; the last position takes the only unused value.
void fill_from(u32 n, u32* p, u32 from, bool largest) {
  for (u32 j = from; j < n; ++j) {
    u32 used = 0u;
    for (u32 k = 0u; k < j; ++k) {
      used |= 1u << p[k];
    }
    bool have = false;
    u32 best = 0u;
    for (u32 v = 0u; v < n; ++v) {
      if (((used >> v) & 1u) != 0u) {
        continue;
      }
      if (j + 1u < n && closes_at(p, j, v)) {
        continue;
      }
      if (!have || (largest && v > best)) {
        best = v;
        have = true;
      }
    }
    p[j] = best;
  }
}

// Table-free direct successor: the rightmost position that can take a larger allowed value, then every later position the smallest allowed value. False for the last word.
bool succ_oracle(u32 n, u32* p) {
  for (u32 s = 0u; s + 2u <= n; ++s) {
    const u32 i = n - 2u - s;
    u32 used = 0u;
    for (u32 k = 0u; k < i; ++k) {
      used |= 1u << p[k];
    }
    for (u32 v = p[i] + 1u; v < n; ++v) {
      if (((used >> v) & 1u) != 0u || closes_at(p, i, v)) {
        continue;
      }
      p[i] = v;
      fill_from(n, p, i + 1u, false);
      return true;
    }
  }
  return false;
}

void expect_count(Bad& b, u32 n, CycResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_count(n, &v) == res);
  b.chk(v == want);
}
void expect_rank(Bad& b, u64 m, u32 n, CycResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_rank(m, n, &v) == res);
  b.chk(v == want);
}
void expect_unrank(Bad& b, u32 n, u64 r, CycResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_unrank(n, r, &v) == res);
  b.chk(v == want);
}
void expect_next(Bad& b, u64 m, u32 n, CycResult res, u64 want) {
  u64 v = kSentinel;
  b.chk(do_next(m, n, &v) == res);
  b.chk(v == want);
}

// Digests from tools/cycperm_ref.py.
constexpr u64 kCountGold = 0x5223FA3C8F967FA6ull;
constexpr u64 kSeqGold[13] = {0xF7CD76F84B148E60ull, 0xF7CD76F84B148E60ull, 0xF79716F84AE65BD0ull, 0xEC2CB2ED1EB8841Full, 0x37692027DA810D48ull, 0xF8A94BD8FE10217Cull, 0x8A4527BAA2DD2CA6ull, 0x937CBB817DC1BDFAull, 0xB5877406E13FAA8Aull, 0x66617E04B8AF6B9Eull, 0xD7883A66695D9976ull, 0xD6040137DC19BF3Eull, 0x83F9960BCB27BB66ull};
constexpr u64 kGroup12Gold[12] = {0u, 0x90B78B159C237325ull, 0xEB22737DB704675Dull, 0x48086D6AE011C6CDull, 0x118C85338A308DCDull, 0xFD888786A1E3F0C5ull, 0x450A4FDFF81821CDull, 0x81D619EB08AD443Dull, 0x87990C4653385BBDull, 0x85B791DBF194394Dull, 0x9025750CFCA2C005ull, 0x137D950FAEADC9FEull};
constexpr u64 kSampleGold[17] = {0u, 0u, 0u, 0u, 0u, 0xFE2E7DFFE0EAB717ull, 0x0303CB45161283ABull, 0xD77C924E997921B3ull, 0x12D137F9DB3EB320ull, 0xD4693BD3F406B320ull, 0xD1C51759A52E4FE8ull, 0x30A7C16DC8406348ull, 0x0387BDDBFB2C77A9ull, 0x8478B845BBEBFCBEull, 0xBC5A451993041812ull, 0x8398D742D73143BDull, 0x303873EC8898B7C3ull};
constexpr u64 kWindowGold[17] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0x567AF783F8600CD4ull, 0xC95F55AE34C338F5ull, 0x9DB3BC21BFDCD016ull, 0xFE7AD03C9E0719F9ull};
constexpr u64 kAnchorGold[17] = {0u, 0u, 0xC28DD67F4F4E4475ull, 0xE67FFE2F856656EDull, 0x2E11FE7FE64F309Cull, 0xD6ABE10E1118DCDDull, 0xF4EAEA1EDCC7C00Eull, 0x1F8C8DC1D44F6543ull, 0x028BFF443B92D39Bull, 0x50A49FC69D8F761Eull, 0x0933E51B39E1CA50ull, 0x44EBA82002120065ull, 0x050C71A821588CA9ull, 0x3AB8B7AAB6DE067Cull, 0xFD0794112C54B21Eull, 0x581E930C51C0BAE7ull, 0x9ED1CD9417B03A57ull};
constexpr u64 kBoundaryGold[17] = {0x241599DB5DFB2158ull, 0x241599DB5DFB2158ull, 0x229C1ED6F2C53B55ull, 0x60768F35D77B52D2ull, 0x00A907892F5AD766ull, 0xEC76F3DE5F042DF2ull, 0x404E9EE53D5D0E4Aull, 0x4BC83FFB84151F5Aull, 0xA100D75048651E25ull, 0xA28597C5CF1CB61Aull, 0x62A73F2FC7611CB9ull, 0x994768128F38F640ull, 0xAC3677A34E008151ull, 0x8AB169306A42CD70ull, 0xF3848DFEF17C2A15ull, 0xFF7B86EBF7A8F55Eull, 0x899718F4C2B5A865ull};
constexpr u64 kBoundaryWords[17] = {3u, 3u, 4u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u};
constexpr u64 kADistinct[16] = {65u, 61u, 57u, 106u, 245u, 225u, 205u, 185u, 165u, 145u, 125u, 105u, 85u, 65u, 45u, 25u};
// Attempts and distinct masks per class (B, C, D, E) and n = 3 to 16 (index n); the reference replays the same generator (tools/cycperm_ref.py constructed).
constexpr u64 kAttempts[4][17] = {{0u, 0u, 0u, 780u, 720u, 660u, 600u, 540u, 480u, 420u, 360u, 300u, 240u, 180u, 120u, 60u, 0u}, {0u, 0u, 0u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u, 240u}, {0u, 0u, 0u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}, {0u, 0u, 0u, 0u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}};
constexpr u64 kDistinct[4][17] = {{0u, 0u, 0u, 78u, 276u, 506u, 570u, 531u, 480u, 420u, 360u, 300u, 240u, 180u, 120u, 60u, 0u}, {0u, 0u, 0u, 12u, 69u, 173u, 220u, 228u, 237u, 238u, 236u, 239u, 238u, 238u, 239u, 238u, 239u}, {0u, 0u, 0u, 4u, 15u, 40u, 53u, 59u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}, {0u, 0u, 0u, 0u, 3u, 19u, 51u, 59u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u, 60u}};

// All words with a first value in [kfirst, klast] (n at least 2; for n below 2 the single word), in order from the successor rule: per word unrank at the rank, rank, next equal to the
// successor of the oracle (NoNext after the last word); one digest of the words (and the NoNext word when the run ends at the last word) against the reference.
void run_words(Bad& b, u32 n, u32 kfirst, u32 klast, u64 gold) {
  u32 p[16];
  u64 r = 0u;
  if (n < 2u) {
    fill_from(n, p, 0u, false);
  } else {
    p[0] = kfirst;
    fill_from(n, p, 1u, false);
    r = static_cast<u64>(kfirst - 1u) * fact_oracle(n - 2u);
  }
  Dig d;
  for (;;) {
    const u64 m = pack_p(p, n);
    u64 v = kSentinel;
    b.chk(do_unrank(n, r, &v) == CycResult::Ok);
    b.chk(v == m);
    u64 rr = kSentinel;
    b.chk(do_rank(m, n, &rr) == CycResult::Ok);
    b.chk(rr == r);
    d.put(m);
    u32 q[16];
    for (u32 i = 0u; i < n; ++i) {
      q[i] = p[i];
    }
    const bool more = succ_oracle(n, q);
    u64 nx = kSentinel;
    const CycResult res = do_next(m, n, &nx);
    if (more) {
      b.chk(res == CycResult::Ok);
      b.chk(nx == pack_p(q, n));
    } else {
      b.chk(res == CycResult::NoNext);
      b.chk(nx == kSentinel);
      d.put(kNoNextWord);
      break;
    }
    if (b.n != 0u) {
      break;
    }
    for (u32 i = 0u; i < n; ++i) {
      p[i] = q[i];
    }
    ++r;
    if (n >= 2u && p[0] > klast) {
      break;
    }
  }
  b.chk(d.h == gold);
}

void run_n(Bad& b, u32 n) {
  if (n < 2u) {
    run_words(b, n, 0u, 0u, kSeqGold[n]);
  } else {
    run_words(b, n, 1u, n - 1u, kSeqGold[n]);
  }
}

u64 sample_rank(u32 n, u32 k) { return (static_cast<u64>(k) * kGold) % c_oracle(n); }

void run_samples(Bad& b, u32 n) {
  Dig d;
  for (u32 k = 0u; k < 2000u; ++k) {
    const u64 r = sample_rank(n, k);
    u64 m = kSentinel;
    b.chk(do_unrank(n, r, &m) == CycResult::Ok);
    u64 rr = kSentinel;
    b.chk(do_rank(m, n, &rr) == CycResult::Ok);
    b.chk(rr == r);
    b.chk(classify(m, n) == 'V');
    u32 q[16];
    unpack_p(m, n, q);
    const bool more = succ_oracle(n, q);
    u64 nx = kSentinel;
    const CycResult res = do_next(m, n, &nx);
    if (more) {
      b.chk(res == CycResult::Ok);
      b.chk(nx == pack_p(q, n));
      u64 r2 = kSentinel;
      b.chk(do_rank(nx, n, &r2) == CycResult::Ok);
      b.chk(r2 == r + 1u);
    } else {
      b.chk(res == CycResult::NoNext);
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
    b.chk(do_unrank(n, r, &m) == CycResult::Ok);
    for (u32 j = 0u; j < 64u; ++j) {
      u64 rr = kSentinel;
      b.chk(do_rank(m, n, &rr) == CycResult::Ok);
      b.chk(rr == r + j);
      d.put(m);
      u32 q[16];
      unpack_p(m, n, q);
      const bool more = succ_oracle(n, q);
      u64 nx = kSentinel;
      const CycResult res = do_next(m, n, &nx);
      if (!more) {
        b.chk(res == CycResult::NoNext);
        d.put(kNoNextWord);
        break;
      }
      b.chk(res == CycResult::Ok);
      b.chk(nx == pack_p(q, n));
      m = nx;
    }
  }
  b.chk(d.h == kWindowGold[n]);
}

// The first and the last word of every p(0) group (rank (k - 1) (n - 2)! and k (n - 2)! - 1) and of every p(1) group inside the first and the last p(0) group; the ranks come from the
// group sizes, the words are the library's and are compared with the greedy words of the oracle; the digest of (rank, word) equals the reference.
void anchor_one(Bad& b, Dig& d, u32 n, u64 r, const u32* prefix, u32 plen, bool largest) {
  u32 p[16];
  for (u32 i = 0u; i < plen; ++i) {
    p[i] = prefix[i];
  }
  fill_from(n, p, plen, largest);
  const u64 want = pack_p(p, n);
  u64 m = kSentinel;
  b.chk(do_unrank(n, r, &m) == CycResult::Ok);
  b.chk(m == want);
  u64 rr = kSentinel;
  b.chk(do_rank(m, n, &rr) == CycResult::Ok);
  b.chk(rr == r);
  d.put(r);
  d.put(m);
}

void run_anchors(Bad& b, u32 n) {
  Dig d;
  const u64 g0 = fact_oracle(n - 2u);
  for (u32 k = 1u; k < n; ++k) {
    u32 pre[2] = {k, 0u};
    anchor_one(b, d, n, static_cast<u64>(k - 1u) * g0, pre, 1u, false);
    anchor_one(b, d, n, static_cast<u64>(k) * g0 - 1u, pre, 1u, true);
  }
  if (n >= 3u) {
    const u64 g1 = fact_oracle(n - 3u);
    const u32 groups[2] = {1u, n - 1u};
    const u32 count_groups = (n - 1u == 1u) ? 1u : 2u;
    for (u32 gi = 0u; gi < count_groups; ++gi) {
      const u32 a = groups[gi];
      u32 j = 0u;
      for (u32 bv = 0u; bv < n; ++bv) {
        u32 pre[2] = {a, bv};
        if (bv == a || closes_at(pre, 1u, bv)) {
          continue;
        }
        const u64 base = static_cast<u64>(a - 1u) * g0 + static_cast<u64>(j) * g1;
        anchor_one(b, d, n, base, pre, 2u, false);
        anchor_one(b, d, n, base + g1 - 1u, pre, 2u, true);
        ++j;
      }
    }
  }
  b.chk(d.h == kAnchorGold[n]);
}

// Words checked for next: the first, the second, the middle, the second last and the last word, and for every q the last word that shares the first q values with the first word
// (its successor changes position q - 1 or an earlier one, so every pivot position is covered). Each is checked against the oracle successor and rank + 1; digest against the reference.
void run_boundary(Bad& b, u32 n) {
  u32 first[16];
  fill_from(n, first, 0u, false);
  std::vector<u64> ws;
  ws.push_back(pack_p(first, n));
  u32 q[16];
  for (u32 i = 0u; i < n; ++i) {
    q[i] = first[i];
  }
  if (succ_oracle(n, q)) {
    ws.push_back(pack_p(q, n));
  }
  const u64 c = c_oracle(n);
  u64 v = kSentinel;
  b.chk(do_unrank(n, c / 2u, &v) == CycResult::Ok);
  ws.push_back(v);
  if (c >= 2u) {
    v = kSentinel;
    b.chk(do_unrank(n, c - 2u, &v) == CycResult::Ok);
    ws.push_back(v);
  }
  v = kSentinel;
  b.chk(do_unrank(n, c - 1u, &v) == CycResult::Ok);
  ws.push_back(v);
  for (u32 s = 0u; s + 1u < n; ++s) {
    u32 p[16];
    for (u32 i = 0u; i < s; ++i) {
      p[i] = first[i];
    }
    fill_from(n, p, s, true);
    ws.push_back(pack_p(p, n));
  }
  Dig d;
  for (std::size_t i = 0u; i < ws.size(); ++i) {
    const u64 m = ws[i];
    u32 t[16];
    unpack_p(m, n, t);
    const bool more = succ_oracle(n, t);
    u64 nx = kSentinel;
    const CycResult res = do_next(m, n, &nx);
    u64 rm = kSentinel;
    b.chk(do_rank(m, n, &rm) == CycResult::Ok);
    if (more) {
      b.chk(res == CycResult::Ok);
      b.chk(nx == pack_p(t, n));
      u64 rn = kSentinel;
      b.chk(do_rank(nx, n, &rn) == CycResult::Ok);
      b.chk(rn == rm + 1u);
    } else {
      b.chk(res == CycResult::NoNext);
      b.chk(nx == kSentinel);
      b.chk(rm + 1u == c);
    }
    d.put(m);
    d.put(more ? nx : kNoNextWord);
  }
  b.chk(d.h == kBoundaryGold[n]);
  b.chk(ws.size() == kBoundaryWords[n]);
}

// Random cyclic permutation by Sattolo's algorithm (a single n-cycle by construction) and random permutation by Fisher-Yates, from a fixed xorshift64 seed.
void sattolo(u64* rng, u32 n, u32* p) {
  for (u32 i = 0u; i < n; ++i) {
    p[i] = i;
  }
  for (u32 s = 1u; s < n; ++s) {
    const u32 i = n - s;
    *rng = rng_step(*rng);
    const u32 j = static_cast<u32>(*rng % i);
    const u32 t = p[i];
    p[i] = p[j];
    p[j] = t;
  }
}
void shuffle(u64* rng, u32 n, u32* p) {
  for (u32 i = 0u; i < n; ++i) {
    p[i] = i;
  }
  for (u32 s = 1u; s < n; ++s) {
    const u32 i = n - s;
    *rng = rng_step(*rng);
    const u32 j = static_cast<u32>(*rng % (i + 1u));
    const u32 t = p[i];
    p[i] = p[j];
    p[j] = t;
  }
}

// A mask that must be BadMask from rank and next with the stated class; nothing is written.
void expect_bad(Bad& b, u64 m, u32 n, char cls) {
  b.chk(classify(m, n) == cls);
  u64 v = kSentinel;
  u64 w = kSentinel;
  b.chk(do_rank(m, n, &v) == CycResult::BadMask);
  b.chk(do_next(m, n, &w) == CycResult::BadMask);
  b.chk(v == kSentinel);
  b.chk(w == kSentinel);
}
}  // namespace

TEST_CASE("cycperm header examples", "[cycperm]") {
  Bad b;
  const u64 ex[] = {1u, 1u, 1u, 2u, 6u, 24u, 120u, 720u, 5040u, 40320u, 362880u, 3628800u, 39916800u};
  for (u32 n = 0u; n < 13u; ++n) {
    expect_count(b, n, CycResult::Ok, ex[n]);
  }
  expect_count(b, 16u, CycResult::Ok, 1307674368000ull);
  expect_count(b, 20u, CycResult::Ok, 121645100408832000ull);
  expect_count(b, 21u, CycResult::Ok, 2432902008176640000ull);
  expect_count(b, 22u, CycResult::TooLarge, kSentinel);
  expect_count(b, 4294967295u, CycResult::TooLarge, kSentinel);

  expect_rank(b, 0x10u, 2u, CycResult::Ok, 0u);
  expect_rank(b, 0x120u, 3u, CycResult::Ok, 0u);
  expect_rank(b, 0x201u, 3u, CycResult::Ok, 1u);
  const u64 four[6] = {0x1230u, 0x1302u, 0x2031u, 0x2310u, 0x3012u, 0x3201u};
  for (u32 i = 0u; i < 6u; ++i) {
    expect_rank(b, four[i], 4u, CycResult::Ok, i);
    expect_unrank(b, 4u, i, CycResult::Ok, four[i]);
  }
  expect_rank(b, 0x24103u, 5u, CycResult::Ok, 10u);
  expect_rank(b, 0x12340u, 5u, CycResult::Ok, 0u);
  expect_rank(b, 0x43102u, 5u, CycResult::Ok, 23u);
  expect_rank(b, 0x340152u, 6u, CycResult::Ok, 60u);
  expect_rank(b, 0x123456789ABCDEF0ull, 16u, CycResult::Ok, 0u);
  expect_rank(b, 0xFEDCBA9865432107ull, 16u, CycResult::Ok, 1307674367999ull);
  expect_rank(b, 0u, 0u, CycResult::Ok, 0u);
  expect_rank(b, 0u, 1u, CycResult::Ok, 0u);
  expect_rank(b, 0x1u, 1u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x01u, 2u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x012u, 3u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x102u, 3u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x1000u, 3u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x1032u, 4u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x1123u, 4u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x1034u, 4u, CycResult::BadMask, kSentinel);
  expect_rank(b, 0x1u, 0u, CycResult::BadMask, kSentinel);

  expect_unrank(b, 5u, 10u, CycResult::Ok, 0x24103u);
  expect_unrank(b, 6u, 60u, CycResult::Ok, 0x340152u);
  expect_unrank(b, 8u, 2000u, CycResult::Ok, 0x36521470u);
  expect_unrank(b, 10u, 100000u, CycResult::Ok, 0x3589167042ull);
  expect_unrank(b, 12u, 10000000u, CycResult::Ok, 0x39710B48A256ull);
  expect_unrank(b, 14u, 1000000000u, CycResult::Ok, 0x3209B8AD47C156ull);
  expect_unrank(b, 16u, 1000000000000ull, CycResult::Ok, 0xC79B12F54E38D60Aull);
  expect_unrank(b, 16u, 653837184000ull, CycResult::Ok, 0x890123457ABCDEF6ull);
  expect_unrank(b, 16u, 0u, CycResult::Ok, 0x123456789ABCDEF0ull);
  expect_unrank(b, 16u, 1u, CycResult::Ok, 0x123456789ABCDF0Eull);
  expect_unrank(b, 16u, 1307674367999ull, CycResult::Ok, 0xFEDCBA9865432107ull);
  expect_unrank(b, 0u, 0u, CycResult::Ok, 0u);
  expect_unrank(b, 1u, 0u, CycResult::Ok, 0u);
  expect_unrank(b, 4u, 6u, CycResult::RankTooLarge, kSentinel);
  expect_unrank(b, 1u, 1u, CycResult::RankTooLarge, kSentinel);
  expect_unrank(b, 0u, 1u, CycResult::RankTooLarge, kSentinel);

  expect_next(b, 0x1230u, 4u, CycResult::Ok, 0x1302u);
  expect_next(b, 0x1302u, 4u, CycResult::Ok, 0x2031u);
  expect_next(b, 0x2031u, 4u, CycResult::Ok, 0x2310u);
  expect_next(b, 0x2310u, 4u, CycResult::Ok, 0x3012u);
  expect_next(b, 0x3012u, 4u, CycResult::Ok, 0x3201u);
  expect_next(b, 0x3201u, 4u, CycResult::NoNext, kSentinel);
  expect_next(b, 0x120u, 3u, CycResult::Ok, 0x201u);
  expect_next(b, 0x201u, 3u, CycResult::NoNext, kSentinel);
  expect_next(b, 0x10u, 2u, CycResult::NoNext, kSentinel);
  expect_next(b, 0x123456789ABCDEF0ull, 16u, CycResult::Ok, 0x123456789ABCDF0Eull);
  expect_next(b, 0xFEDCBA9865432071ull, 16u, CycResult::Ok, 0xFEDCBA9865432107ull);
  expect_next(b, 0xFEDCBA9865432107ull, 16u, CycResult::NoNext, kSentinel);
  expect_next(b, 0u, 1u, CycResult::NoNext, kSentinel);
  expect_next(b, 0u, 0u, CycResult::NoNext, kSentinel);
  CHECK(b.checks > 150u);
  CHECK(b.n == 0u);
}

TEST_CASE("cycperm count", "[cycperm]") {
  Bad b;
  Dig d;
  for (u32 n = 0u; n <= 21u; ++n) {
    u64 v = kSentinel;
    b.chk(do_count(n, &v) == CycResult::Ok);
    b.chk(v == c_oracle(n));
    d.put(v);
    if (n >= 3u) {
      u64 a = kSentinel;
      b.chk(do_count(n - 1u, &a) == CycResult::Ok);
      b.chk(v == a * static_cast<u64>(n - 1u));
    }
  }
  b.chk(d.h == kCountGold);
  // The overflow bound: 21 * C_21 = 21! does not fit a u64, so n = 22 is the first TooLarge.
  u64 c21 = kSentinel;
  b.chk(do_count(21u, &c21) == CycResult::Ok);
  b.chk(c21 > 0xFFFFFFFFFFFFFFFFull / 21u);
  const u32 big[] = {22u, 23u, 32u, 33u, 40u, 64u, 100u, 65536u, 4294967294u, 4294967295u};
  for (u32 i = 0u; i < 10u; ++i) {
    expect_count(b, big[i], CycResult::TooLarge, kSentinel);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("cycperm exhaustive n 0 to 10", "[cycperm]") {
  Bad b;
  for (u32 n = 0u; n <= 10u; ++n) {
    run_n(b, n);
  }
  CHECK(b.n == 0u);
}
TEST_CASE("cycperm exhaustive n 11", "[cycperm]") {
  Bad b;
  run_n(b, 11u);
  CHECK(b.n == 0u);
}
TEST_CASE("cycperm n 12 groups 1 to 3", "[cycperm]") {
  Bad b;
  for (u32 k = 1u; k <= 3u; ++k) {
    run_words(b, 12u, k, k, kGroup12Gold[k]);
  }
  CHECK(b.n == 0u);
}
TEST_CASE("cycperm n 12 groups 4 to 6", "[cycperm]") {
  Bad b;
  for (u32 k = 4u; k <= 6u; ++k) {
    run_words(b, 12u, k, k, kGroup12Gold[k]);
  }
  CHECK(b.n == 0u);
}
TEST_CASE("cycperm n 12 groups 7 to 9", "[cycperm]") {
  Bad b;
  for (u32 k = 7u; k <= 9u; ++k) {
    run_words(b, 12u, k, k, kGroup12Gold[k]);
  }
  CHECK(b.n == 0u);
}
TEST_CASE("cycperm n 12 groups 10 to 11", "[cycperm]") {
  Bad b;
  for (u32 k = 10u; k <= 11u; ++k) {
    run_words(b, 12u, k, k, kGroup12Gold[k]);
  }
  CHECK(b.n == 0u);
}

// Every mask below 16^n for n = 0 to 6 (no bit at 4n or above): the valid masks in numeric order have the ranks 0, 1, 2, ..., every other mask is BadMask from rank and next, and the
// class counts equal the reference (tools/cycperm_ref.py classes N).
TEST_CASE("cycperm invalid classes exhaustive n 0 to 6", "[cycperm]") {
  struct Cls {
    u64 v, b, c, d, e;
  };
  const Cls gold[7] = {{1u, 0u, 0u, 0u, 0u}, {1u, 15u, 0u, 0u, 0u}, {1u, 252u, 2u, 1u, 0u}, {2u, 4069u, 21u, 4u, 0u}, {6u, 65280u, 232u, 15u, 3u}, {24u, 1045451u, 3005u, 76u, 20u}, {120u, 16730560u, 45936u, 455u, 145u}};
  Bad b;
  for (u32 n = 0u; n <= 6u; ++n) {
    u64 limit = 1u;
    for (u32 i = 0u; i < n; ++i) {
      limit *= 16u;
    }
    u64 cnt[5] = {0u, 0u, 0u, 0u, 0u};
    for (u64 m = 0u; m < limit; ++m) {
      const char k = classify(m, n);
      u64 v = kSentinel;
      u64 w = kSentinel;
      const CycResult rr = do_rank(m, n, &v);
      const CycResult rn = do_next(m, n, &w);
      if (k == 'V') {
        b.chk(rr == CycResult::Ok);
        b.chk(v == cnt[0]);
        b.chk(rn == CycResult::Ok || rn == CycResult::NoNext);
        ++cnt[0];
      } else {
        b.chk(rr == CycResult::BadMask);
        b.chk(rn == CycResult::BadMask);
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
    b.chk(cnt[0] == c_oracle(n));
  }
  CHECK(b.n == 0u);
}

// Class A: a valid low part and one or more bits at 4n or above. The valid words are the first, the second, the middle, the second last and the last cyclic permutation of n.
TEST_CASE("cycperm class A valid low part plus high bits", "[cycperm]") {
  Bad b;
  for (u32 n = 0u; n < 16u; ++n) {
    const u64 c = c_oracle(n);
    u64 ranks[5] = {0u, 1u, c / 2u, c >= 2u ? c - 2u : 0u, c - 1u};
    std::vector<u64> masks;
    for (u32 i = 0u; i < 5u; ++i) {
      if (ranks[i] >= c) {
        continue;
      }
      u64 w = kSentinel;
      b.chk(do_unrank(n, ranks[i], &w) == CycResult::Ok);
      u64 all = 0u;
      for (u32 bit = 4u * n; bit < 64u; ++bit) {
        const u64 hi = 1ull << bit;
        all |= hi;
        masks.push_back(w | hi);
      }
      masks.push_back(w | all);
    }
    std::sort(masks.begin(), masks.end());
    masks.erase(std::unique(masks.begin(), masks.end()), masks.end());
    b.chk(masks.size() == kADistinct[n]);
    for (std::size_t i = 0u; i < masks.size(); ++i) {
      expect_bad(b, masks[i], n, 'A');
    }
  }
  CHECK(b.n == 0u);
}

// Classes B, C, D, E by construction for n = 3 to 16 (60 words per n). B and C start from a valid word and change one nibble (B: one nibble set to every value from n to 15; C: one nibble
// overwritten with the value of another position, 4 times per word); D (a fixed point) and E (no fixed point, at least 2 cycles) are random permutations. The test classifies each mask itself.
TEST_CASE("cycperm classes B C D E by construction n 3 to 16", "[cycperm]") {
  Bad b;
  u64 rng = 0x2545F4914F6CDD1Dull;
  for (u32 n = 3u; n <= 16u; ++n) {
    std::vector<u64> mb, mc, md, me;
    u64 attempts[4] = {0u, 0u, 0u, 0u};
    for (u32 w = 0u; w < 60u; ++w) {
      u32 p[16];
      sattolo(&rng, n, p);
      b.chk(classify(pack_p(p, n), n) == 'V');
      rng = rng_step(rng);
      const u32 j = static_cast<u32>(rng % n);
      for (u32 v = n; v < 16u; ++v) {
        u32 t[16];
        for (u32 i = 0u; i < n; ++i) {
          t[i] = p[i];
        }
        t[j] = v;
        mb.push_back(pack_p(t, n));
        ++attempts[0];
      }
      for (u32 rep = 0u; rep < 4u; ++rep) {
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
        mc.push_back(pack_p(t, n));
        ++attempts[1];
      }
      for (;;) {
        u32 t[16];
        shuffle(&rng, n, t);
        if (classify(pack_p(t, n), n) == 'D') {
          md.push_back(pack_p(t, n));
          ++attempts[2];
          break;
        }
      }
      if (n >= 4u) {
        for (;;) {
          u32 t[16];
          shuffle(&rng, n, t);
          if (classify(pack_p(t, n), n) == 'E') {
            me.push_back(pack_p(t, n));
            ++attempts[3];
            break;
          }
        }
      }
    }
    std::vector<u64>* sets[4] = {&mb, &mc, &md, &me};
    const char names[4] = {'B', 'C', 'D', 'E'};
    for (u32 s = 0u; s < 4u; ++s) {
      std::vector<u64>& v = *sets[s];
      for (std::size_t i = 0u; i < v.size(); ++i) {
        expect_bad(b, v[i], n, names[s]);
      }
      b.chk(attempts[s] == kAttempts[s][n]);
      std::sort(v.begin(), v.end());
      v.erase(std::unique(v.begin(), v.end()), v.end());
      b.chk(v.size() == kDistinct[s][n]);
    }
  }
  CHECK(b.n == 0u);
}

TEST_CASE("cycperm next boundaries for every n", "[cycperm]") {
  Bad b;
  for (u32 n = 0u; n <= 16u; ++n) {
    run_boundary(b, n);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("cycperm nothing written on failure and check order", "[cycperm]") {
  Bad b;
  // Null pointer first, whatever else is wrong.
  b.chk(cycperm_count(5u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_count(22u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_rank(0x1u, 17u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_rank(0x120u, 3u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_unrank(17u, 5u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_unrank(3u, 5u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_next(0x1u, 17u, nullptr) == CycResult::NullArgument);
  b.chk(cycperm_next(0x201u, 3u, nullptr) == CycResult::NullArgument);
  // The size before the mask: n = 17 and above is BadArgument with a bad mask, and n = 16 with a bad mask is BadMask.
  const u32 sizes[] = {17u, 18u, 21u, 22u, 100u, 4294967295u};
  for (u32 i = 0u; i < 6u; ++i) {
    expect_rank(b, 0x1u, sizes[i], CycResult::BadArgument, kSentinel);
    expect_rank(b, 0x123u, sizes[i], CycResult::BadArgument, kSentinel);
    expect_next(b, 0x1u, sizes[i], CycResult::BadArgument, kSentinel);
    expect_unrank(b, sizes[i], 0u, CycResult::BadArgument, kSentinel);
    expect_unrank(b, sizes[i], 0xFFFFFFFFFFFFFFFFull, CycResult::BadArgument, kSentinel);
  }
  expect_rank(b, 0x1u, 16u, CycResult::BadMask, kSentinel);
  expect_next(b, 0x1u, 16u, CycResult::BadMask, kSentinel);
  // The mask before the NoNext test: the last word gives NoNext, a bad mask never does.
  expect_next(b, 0x3201u, 4u, CycResult::NoNext, kSentinel);
  expect_next(b, 0x3200u, 4u, CycResult::BadMask, kSentinel);
  expect_next(b, 0x13201u, 4u, CycResult::BadMask, kSentinel);
  // RankTooLarge at C_n, C_n + 1 and 2^64 - 1 for every n; the largest rank is accepted.
  for (u32 n = 0u; n <= 16u; ++n) {
    const u64 c = c_oracle(n);
    expect_unrank(b, n, c, CycResult::RankTooLarge, kSentinel);
    expect_unrank(b, n, c + 1u, CycResult::RankTooLarge, kSentinel);
    expect_unrank(b, n, 0xFFFFFFFFFFFFFFFFull, CycResult::RankTooLarge, kSentinel);
    u64 m = kSentinel;
    b.chk(do_unrank(n, c - 1u, &m) == CycResult::Ok);
    b.chk(classify(m, n) == 'V');
  }
  CHECK(b.n == 0u);
}

TEST_CASE("cycperm sampled ranks against the reference", "[cycperm]") {
  Bad b;
  for (u32 n = 5u; n <= 16u; ++n) {
    run_samples(b, n);
  }
  CHECK(b.n == 0u);
}

TEST_CASE("cycperm windows and group anchors for the large n", "[cycperm]") {
  Bad b;
  for (u32 n = 13u; n <= 16u; ++n) {
    run_windows(b, n);
  }
  for (u32 n = 2u; n <= 16u; ++n) {
    run_anchors(b, n);
  }
  CHECK(b.n == 0u);
}
