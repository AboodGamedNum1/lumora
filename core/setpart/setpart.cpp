// Set partition ranking (contract in setpart.h); the method, the proofs and the bounds are in docs/setpart.md.
// A partition is a restricted growth string a_0 ... a_(n-1) (a_0 = 0, a_i at most 1 plus the largest earlier digit), four bits per digit, a_0 in the top used nibble.
// Counts: F(r, k) is the number of ways to finish r more digits when k blocks are open: F(0, k) = 1 and F(r, k) = k F(r - 1, k) + F(r - 1, k + 1) (the next digit is
// one of the k open blocks or opens a new one). B_n = F(n - 1, 1) for n at least 1 and B_0 = 1. F(r, k) is at most B_(r + k) (the partitions of r + k elements in which
// the first k elements are in different blocks), so with r + k at most 15 no cell leaves u64. setpart_count uses another method: the Aitken (Bell) triangle, whose
// row i holds i + 1 values ending with B_(i + 1); only rows 0 to n - 1 are made, so the largest cell is B_n and nothing above B_25 is ever formed.
#include "setpart.h"

namespace lumora::setpart {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

constexpr u32 kNoDigits = 16u;  // size of the per-call digit arrays (n is at most 15)

// Valid mask for n (n at most 15, so 4 n is at most 60 and nothing is shifted by 64): no bit at 4 n or above, a_0 = 0, every digit at most 1 plus the largest before it.
// On success d[0..n-1] holds the digits.
bool read_digits(u64 mask, u32 n, u32* d) {
  if ((mask >> (4u * n)) != 0u) return false;
  u32 top = 0u;  // the largest digit so far (a_0 = 0 is checked at i = 0)
  for (u32 i = 0u; i < n; ++i) {
    const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);
    d[i] = v;
    if (i == 0u) {
      if (v != 0u) return false;
    } else {
      if (v > top + 1u) return false;
      if (v > top) top = v;
    }
  }
  return true;
}

// F(r, k) for r + k at most n, r from 0 to n - 1 (cells with a larger r + k stay 0 and are never read).
struct Fin {
  u64 f[kNoDigits][kNoDigits + 1u];
};

void fill(Fin* t, u32 n) {
  for (u32 r = 0u; r < kNoDigits; ++r)
    for (u32 k = 0u; k <= kNoDigits; ++k) t->f[r][k] = 0u;
  for (u32 k = 0u; k <= n; ++k) t->f[0][k] = 1u;
  for (u32 r = 1u; r < n; ++r)
    for (u32 k = 1u; k + r <= n; ++k) t->f[r][k] = k * t->f[r - 1u][k] + t->f[r - 1u][k + 1u];
}

u32 opened(u32 c, u32 k) { return c == k ? k + 1u : k; }  // blocks open after digit c with k open (c = k opens a new block)
}  // namespace

SpResult setpart_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) return SpResult::NullArgument;
  if (n > kMaxCountN) return SpResult::TooLarge;  // decided on n alone, before any cell is formed
  if (n == 0u) {
    *out = 1u;
    return SpResult::Ok;
  }
  u64 prev[kMaxCountN + 1u];
  u64 cur[kMaxCountN + 1u];
  prev[0] = 1u;  // row 0
  for (u32 i = 1u; i < n; ++i) {  // rows 1 to n - 1; row i starts with the last value of row i - 1
    cur[0] = prev[i - 1u];
    for (u32 j = 1u; j <= i; ++j) cur[j] = cur[j - 1u] + prev[j - 1u];
    for (u32 j = 0u; j <= i; ++j) prev[j] = cur[j];
  }
  *out = prev[n - 1u];  // the last value of row n - 1 is B_n (for n = 1 this is row 0, which is 1)
  return SpResult::Ok;
}

SpResult setpart_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) return SpResult::NullArgument;
  if (n > kMaxN) return SpResult::BadArgument;
  u32 d[kNoDigits];
  if (!read_digits(mask, n, d)) return SpResult::BadMask;
  Fin t;
  fill(&t, n);
  u64 rank = 0u;
  u32 k = 1u;  // blocks open after digit 0
  for (u32 i = 1u; i < n; ++i) {
    for (u32 c = 0u; c < d[i]; ++c) rank += t.f[n - 1u - i][opened(c, k)];  // the words with a smaller digit here come first
    k = opened(d[i], k);
  }
  *out = rank;
  return SpResult::Ok;
}

SpResult setpart_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return SpResult::NullArgument;
  if (n > kMaxN) return SpResult::BadArgument;
  if (n == 0u) {
    if (rank != 0u) return SpResult::RankTooLarge;
    *out = 0u;
    return SpResult::Ok;
  }
  Fin t;
  fill(&t, n);
  if (rank >= t.f[n - 1u][1]) return SpResult::RankTooLarge;  // B_n
  u64 mask = 0u;
  u32 k = 1u;
  for (u32 i = 1u; i < n; ++i) {
    u32 c = 0u;
    for (;;) {
      const u64 w = t.f[n - 1u - i][opened(c, k)];
      if (rank < w) break;
      rank -= w;
      ++c;
    }
    k = opened(c, k);
    mask = (mask << 4u) | c;
  }
  *out = mask;
  return SpResult::Ok;
}

SpResult setpart_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) return SpResult::NullArgument;
  if (n > kMaxN) return SpResult::BadArgument;
  u32 d[kNoDigits];
  if (!read_digits(mask, n, d)) return SpResult::BadMask;
  u32 top[kNoDigits];  // top[i] is the largest digit before position i
  u32 run = 0u;
  for (u32 i = 0u; i < n; ++i) {
    top[i] = run;
    if (d[i] > run) run = d[i];
  }
  // The next word raises the rightmost digit that is at most the largest digit before it (it may grow by one) and zeroes everything after it.
  for (u32 i = n; i > 1u; --i) {
    const u32 p = i - 1u;
    if (d[p] <= top[p]) {
      u64 next = 0u;
      for (u32 j = 0u; j < n; ++j) {
        const u32 v = j < p ? d[j] : (j == p ? d[p] + 1u : 0u);
        next = (next << 4u) | v;
      }
      *out = next;
      return SpResult::Ok;
    }
  }
  return SpResult::NoNext;
}
}  // namespace lumora::setpart
