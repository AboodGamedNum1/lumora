// Narayana Dyck word ranking (contract in dpeak.h; method, bounds and proofs in docs/dpeak.md). Owned by the dpeak contributor.
// Method: one per-call table w[r][y][q][f] = the number of ways to write the last r characters from height y, when the previous character is '(' (f = 1) or not (f = 0), so that the
// word ends at height 0 and has exactly q more peaks (a peak is completed by a ')' that follows a '('). count = w[2n][0][k][0]; rank adds, at every ')', the words that took '(' there;
// unrank walks the same way; next turns the rightmost '(' with prefix height at least 1 into ')' when the tail can still hold the missing peaks, and refills the tail with the smallest
// word. Every entry is a count of paths of at most 40 steps ending at height 0, so it is at most C(40, 20). Pure integer, no recursion, no shift by 64 (2n is at most 40, every shift
// amount is at most 40).
#include "dpeak.h"
namespace lumora::dpeak {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kOne = 1u;

using Table = u64[41][21][21][2];

bool args_ok(u32 n, u32 k) { return n <= kMaxN && k <= kMaxN; }

// w[r][y][q][f] for r = 0..2n, the reachable heights only: y <= r (it must come back to 0), y <= 2n - r (it was reached from 0 in the 2n - r characters before), y of the parity of r,
// q = 0..k, f = 0..1. At most 41 x 11 x 21 x 2 cells are filled, and every read stays inside the filled area: w[r - 1][y + 1] only when y + 2 <= r (then y + 1 <= r - 1, and
// y + 1 <= 2n - (r - 1) because y <= 2n - r), w[r - 1][y - 1] only when y >= 1.
void build_table(u32 n, u32 k, Table& w) {
  for (u32 q = 0; q <= k; ++q) {
    w[0][0][q][0] = (q == 0u) ? u64{1} : u64{0};
    w[0][0][q][1] = (q == 0u) ? u64{1} : u64{0};
  }
  for (u32 r = 1; r <= 2u * n; ++r) {
    const u32 ymax = (r < 2u * n - r) ? r : 2u * n - r;
    for (u32 y = r & 1u; y <= ymax; y += 2u) {
      for (u32 q = 0; q <= k; ++q) {
        for (u32 f = 0; f < 2u; ++f) {
          u64 v = 0;
          if (y + 2u <= r) v += w[r - 1u][y + 1u][q][1];
          if (y >= 1u && q >= f) v += w[r - 1u][y - 1u][q - f][0];
          w[r][y][q][f] = v;
        }
      }
    }
  }
}

// Valid: no bit at 2n or above (2n is at most 40), every prefix height at least 0, final height 0, exactly k peaks. Bit i - 1 is the character i from the end: 0 is '(' and 1 is ')'.
bool mask_ok(u64 mask, u32 n, u32 k) {
  if ((mask >> (2u * n)) != 0u) return false;
  u32 y = 0, peaks = 0, prev = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      if (y == 0u) return false;
      if (prev == 1u) ++peaks;
      --y;
      prev = 0;
    } else {
      ++y;
      prev = 1;
    }
  }
  return y == 0u && peaks == k;
}
}  // namespace

DpResult dpeak_count(std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
  if (out == nullptr) return DpResult::NullArgument;
  if (!args_ok(n, k)) return DpResult::BadArgument;
  Table w;
  build_table(n, k, w);
  *out = w[2u * n][0][k][0];
  return DpResult::Ok;
}

DpResult dpeak_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
  if (out == nullptr) return DpResult::NullArgument;
  if (!args_ok(n, k)) return DpResult::BadArgument;
  if (!mask_ok(mask, n, k)) return DpResult::BadMask;
  Table w;
  build_table(n, k, w);
  u64 sum = 0;
  u32 y = 0, q = k, f = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      if (y + 2u <= i) sum += w[i - 1u][y + 1u][q][1];
      q -= f;
      --y;
      f = 0;
    } else {
      ++y;
      f = 1;
    }
  }
  *out = sum;
  return DpResult::Ok;
}

DpResult dpeak_unrank(std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return DpResult::NullArgument;
  if (!args_ok(n, k)) return DpResult::BadArgument;
  Table w;
  build_table(n, k, w);
  if (rank >= w[2u * n][0][k][0]) return DpResult::RankTooLarge;
  u64 mask = 0;
  u32 y = 0, q = k, f = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    const u64 open = (y + 2u <= i) ? w[i - 1u][y + 1u][q][1] : u64{0};
    if (rank < open) {
      ++y;
      f = 1;
    } else {
      rank -= open;
      mask |= kOne << (i - 1u);
      q -= f;
      --y;
      f = 0;
    }
  }
  *out = mask;
  return DpResult::Ok;
}

DpResult dpeak_next(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
  if (out == nullptr) return DpResult::NullArgument;
  if (!args_ok(n, k)) return DpResult::BadArgument;
  if (!mask_ok(mask, n, k)) return DpResult::BadMask;
  Table w;
  build_table(n, k, w);
  // Prefix facts before character i from the end (i = 1..2n): the height, the peaks so far and whether the previous character is '('.
  u32 hy[41], hp[41], hf[41];
  {
    u32 y = 0, peaks = 0, f = 0;
    for (u32 i = 2u * n; i > 0u; --i) {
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
  // The carry: the rightmost '(' (smallest i) with prefix height at least 1 whose flip to ')' leaves a tail that can hold the missing peaks.
  u32 cand = 0, qneed = 0;
  for (u32 i = 1; i <= 2u * n; ++i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) continue;
    if (hy[i] < 1u) continue;
    const u32 used = hp[i] + hf[i];
    if (used > k) continue;
    const u32 need = k - used;
    if (w[i - 1u][hy[i] - 1u][need][0] != 0u) {
      cand = i;
      qneed = need;
      break;
    }
  }
  if (cand == 0u) return DpResult::NoNext;
  u64 next = (mask >> cand) << cand;
  next |= kOne << (cand - 1u);
  u32 y = hy[cand] - 1u, q = qneed, f = 0;
  for (u32 i = cand - 1u; i > 0u; --i) {
    const u64 open = (y + 2u <= i) ? w[i - 1u][y + 1u][q][1] : u64{0};
    if (open != 0u) {
      ++y;
      f = 1;
    } else {
      next |= kOne << (i - 1u);
      q -= f;
      --y;
      f = 0;
    }
  }
  *out = next;
  return DpResult::Ok;
}
}  // namespace lumora::dpeak
