// Ballot Dyck word ranking (contract in dret.h; method, bounds and proofs in docs/dret.md). Owned by the dret contributor.
// Method: one per-call table w[r][y][q] = the number of ways to write the last r characters from height y so that the word ends at height 0 and has exactly q more returns (a return is a ')' taken from
// height 1). count = w[2n][0][d]; rank adds, at every ')', the words that took '(' there; unrank walks the same way; next turns the rightmost '(' with prefix height at least 1 into ')' when the tail
// can still hold the missing returns, and refills the tail with the smallest word. Every entry is a count of paths of at most 48 steps ending at height 0, so it is at most C(48, 24). Pure integer, no
// recursion, no shift by 64 (2n is at most 48, every shift amount is at most 48).
#include "dret.h"
namespace lumora::dret {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kOne = 1u;

using Table = u64[49][25][25];

bool args_ok(u32 n, u32 d) { return n <= kMaxN && d <= kMaxN; }

// w[r][y][q] for r = 0..2n, the reachable heights only: y <= r (it must come back to 0), y <= 2n - r (it was reached from 0 in the 2n - r characters before), y of the parity of r, q = 0..d.
// Reads stay inside the filled area: w[r - 1][y + 1] only when y + 2 <= r (then y + 1 <= r - 1, and y + 1 <= 2n - (r - 1) because y <= 2n - r), w[r - 1][y - 1] only when y >= 1.
void build_table(u32 n, u32 d, Table& w) {
  for (u32 q = 0; q <= d; ++q) w[0][0][q] = (q == 0u) ? u64{1} : u64{0};
  for (u32 r = 1; r <= 2u * n; ++r) {
    const u32 ymax = (r < 2u * n - r) ? r : 2u * n - r;
    for (u32 y = r & 1u; y <= ymax; y += 2u) {
      const u32 ret = (y == 1u) ? 1u : 0u;
      for (u32 q = 0; q <= d; ++q) {
        u64 v = 0;
        if (y + 2u <= r) v += w[r - 1u][y + 1u][q];
        if (y >= 1u && q >= ret) v += w[r - 1u][y - 1u][q - ret];
        w[r][y][q] = v;
      }
    }
  }
}

// Valid: no bit at 2n or above (2n is at most 48), every prefix height at least 0, final height 0, exactly d returns. Bit i - 1 is the character i from the end: 0 is '(' and 1 is ')'.
bool mask_ok(u64 mask, u32 n, u32 d) {
  if ((mask >> (2u * n)) != 0u) return false;
  u32 y = 0, rets = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      if (y == 0u) return false;
      if (y == 1u) ++rets;
      --y;
    } else {
      ++y;
    }
  }
  return y == 0u && rets == d;
}
}  // namespace

DrResult dret_count(std::uint32_t n, std::uint32_t d, std::uint64_t* out) {
  if (out == nullptr) return DrResult::NullArgument;
  if (!args_ok(n, d)) return DrResult::BadArgument;
  Table w;
  build_table(n, d, w);
  *out = w[2u * n][0][d];
  return DrResult::Ok;
}

DrResult dret_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t d, std::uint64_t* out) {
  if (out == nullptr) return DrResult::NullArgument;
  if (!args_ok(n, d)) return DrResult::BadArgument;
  if (!mask_ok(mask, n, d)) return DrResult::BadMask;
  Table w;
  build_table(n, d, w);
  u64 sum = 0;
  u32 y = 0, q = d;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      if (y + 2u <= i) sum += w[i - 1u][y + 1u][q];
      if (y == 1u) --q;
      --y;
    } else {
      ++y;
    }
  }
  *out = sum;
  return DrResult::Ok;
}

DrResult dret_unrank(std::uint32_t n, std::uint32_t d, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return DrResult::NullArgument;
  if (!args_ok(n, d)) return DrResult::BadArgument;
  Table w;
  build_table(n, d, w);
  if (rank >= w[2u * n][0][d]) return DrResult::RankTooLarge;
  u64 mask = 0;
  u32 y = 0, q = d;
  for (u32 i = 2u * n; i > 0u; --i) {
    const u64 open = (y + 2u <= i) ? w[i - 1u][y + 1u][q] : u64{0};
    if (rank < open) {
      ++y;
    } else {
      rank -= open;
      mask |= kOne << (i - 1u);
      if (y == 1u) --q;
      --y;
    }
  }
  *out = mask;
  return DrResult::Ok;
}

DrResult dret_next(std::uint64_t mask, std::uint32_t n, std::uint32_t d, std::uint64_t* out) {
  if (out == nullptr) return DrResult::NullArgument;
  if (!args_ok(n, d)) return DrResult::BadArgument;
  if (!mask_ok(mask, n, d)) return DrResult::BadMask;
  Table w;
  build_table(n, d, w);
  // Prefix facts before character i from the end (i = 1..2n): the height and the returns so far.
  u32 hy[49], hr[49];
  {
    u32 y = 0, rets = 0;
    for (u32 i = 2u * n; i > 0u; --i) {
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
  // The carry: the rightmost '(' (smallest i) with prefix height at least 1 whose flip to ')' leaves a tail that can hold the missing returns (the flip is itself a return from height 1).
  u32 cand = 0, qneed = 0;
  for (u32 i = 1; i <= 2u * n; ++i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) continue;
    if (hy[i] < 1u) continue;
    const u32 used = hr[i] + ((hy[i] == 1u) ? 1u : 0u);
    if (used > d) continue;
    const u32 need = d - used;
    if (w[i - 1u][hy[i] - 1u][need] != 0u) {
      cand = i;
      qneed = need;
      break;
    }
  }
  if (cand == 0u) return DrResult::NoNext;
  u64 next = (mask >> cand) << cand;
  next |= kOne << (cand - 1u);
  u32 y = hy[cand] - 1u, q = qneed;
  for (u32 i = cand - 1u; i > 0u; --i) {
    const u64 open = (y + 2u <= i) ? w[i - 1u][y + 1u][q] : u64{0};
    if (open != 0u) {
      ++y;
    } else {
      next |= kOne << (i - 1u);
      if (y == 1u) --q;
      --y;
    }
  }
  *out = next;
  return DrResult::Ok;
}
}  // namespace lumora::dret
