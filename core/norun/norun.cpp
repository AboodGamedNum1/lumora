// Run-limited binary word ranking (contract in norun.h; method, bounds and proofs in docs/norun.md). Owned by the norun contributor.
// Method: one per-call table t[j] = N(j, r) for j up to n, built by a sliding window sum; rank adds t[i] for every set bit i, unrank walks from the top bit, next raises the lowest
// zero bit that can take a one and clears everything below it. Pure integer, no recursion, no static tables, no shift by 64 (every shift amount is at most 63).
#include "norun.h"
namespace lumora::norun {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kOne = 1u;

bool args_ok(u32 n, u32 r) { return n <= kMaxN && r >= 1u && r <= kMaxN; }

// t[j] = N(j, r) for j = 0..n (n <= 64, 1 <= r <= 64). The window w holds t[j - r .. j - 1] when j >= r; before the subtraction it is N(j) + N(j - 1 - r), which stays below 2^64.
void build_table(u32 n, u32 r, u64* t) {
  u64 w = 0;
  for (u32 j = 0; j <= n; ++j) {
    if (j >= 1u) w += t[j - 1u];
    if (j > r) w -= t[j - 1u - r];
    t[j] = (j < r) ? (kOne << j) : w;
  }
}

// A mask is valid when it has no bit at position n or above (tested only for n < 64) and no r adjacent set bits.
bool mask_ok(u64 mask, u32 n, u32 r) {
  if (n < 64u && (mask >> n) != 0u) return false;
  u32 run = 0;
  for (u32 i = n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      ++run;
      if (run >= r) return false;
    } else {
      run = 0;
    }
  }
  return true;
}
}  // namespace

NrResult norun_count(std::uint32_t n, std::uint32_t r, std::uint64_t* out) {
  if (out == nullptr) return NrResult::NullArgument;
  if (!args_ok(n, r)) return NrResult::BadArgument;
  u64 t[65];
  build_table(n, r, t);
  *out = t[n];
  return NrResult::Ok;
}

NrResult norun_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t r, std::uint64_t* out) {
  if (out == nullptr) return NrResult::NullArgument;
  if (!args_ok(n, r)) return NrResult::BadArgument;
  if (!mask_ok(mask, n, r)) return NrResult::BadMask;
  u64 t[65];
  build_table(n, r, t);
  u64 rank = 0;
  for (u32 i = 0; i < n; ++i) {
    if (((mask >> i) & 1u) != 0u) rank += t[i];
  }
  *out = rank;
  return NrResult::Ok;
}

NrResult norun_unrank(std::uint32_t n, std::uint32_t r, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return NrResult::NullArgument;
  if (!args_ok(n, r)) return NrResult::BadArgument;
  u64 t[65];
  build_table(n, r, t);
  if (rank >= t[n]) return NrResult::RankTooLarge;
  // Walk from the top bit: the words with a zero here and the same prefix number t[i - 1] (any valid completion of the i - 1 lower bits), so a rank of at least t[i - 1] takes the one.
  // No run counter is needed: after r - 1 ones in a row the remaining rank is below t[i - 1] (only the zero branch is left), so the one is never taken there.
  u64 mask = 0;
  for (u32 i = n; i > 0u; --i) {
    const u64 block = t[i - 1u];
    if (rank >= block) {
      mask |= kOne << (i - 1u);
      rank -= block;
    }
  }
  *out = mask;
  return NrResult::Ok;
}

NrResult norun_next(std::uint64_t mask, std::uint32_t n, std::uint32_t r, std::uint64_t* out) {
  if (out == nullptr) return NrResult::NullArgument;
  if (!args_ok(n, r)) return NrResult::BadArgument;
  if (!mask_ok(mask, n, r)) return NrResult::BadMask;
  // Scan from the top bit with the length of the run of ones just above. A zero bit with a run of u ones above it can become one when u + 1 < r (the run through it then has length
  // u + 1 < r); the lowest such zero bit p is the one to raise, and every bit below p is cleared (the word with zeros below is always valid and is the smallest).
  bool found = false;
  u32 p = 0;
  u32 run = 0;
  for (u32 i = n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      ++run;
    } else {
      if (run + 1u < r) {
        found = true;
        p = i - 1u;
      }
      run = 0;
    }
  }
  if (found) {
    const u64 low = (kOne << p) - 1u;
    *out = (mask & ~low) | (kOne << p);
    return NrResult::Ok;
  }
  return NrResult::NoNext;
}
}  // namespace lumora::norun
