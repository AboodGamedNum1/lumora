// Height-bounded Dyck word ranking (contract in hdyck.h; method, bounds and proofs in docs/hdyck.md). Owned by the hdyck contributor.
// Method: one per-call table w[l][y] = the number of ways to write the last l characters from height y so that the word ends at height 0 and no prefix leaves [0, h] (rows 0..2n, columns 0..h).
// count = w[2n][0]; rank adds, at every ')' (1 bit), the words that took '(' there; unrank walks the same way; next turns the rightmost '(' with prefix height at least 1 into ')' and fills
// the rest with the smallest valid tail. Every entry of w is at most C(64, 32) (a count of paths of at most 64 steps ending at height 0), so nothing wraps. Pure integer, no recursion, no static
// tables, no allocation, no shift by 64 (every shift amount is at most 63; mask >> 2n only for n < 32).
#include "hdyck.h"
namespace lumora::hdyck {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kOne = 1u;

bool args_ok(u32 n, u32 h) { return n <= kMaxN && h <= kMaxN; }

// w[l][y] for l = 0..2n and y = 0..h. Reads stay inside the filled area: w[l - 1][y + 1] only when y + 1 <= h, w[l - 1][y - 1] only when y >= 1.
void build_table(u32 n, u32 h, u64 (*w)[33]) {
  for (u32 y = 0; y <= h; ++y) w[0][y] = (y == 0u) ? u64{1} : u64{0};
  for (u32 l = 1; l <= 2u * n; ++l) {
    for (u32 y = 0; y <= h; ++y) {
      u64 v = 0;
      if (y + 1u <= h) v += w[l - 1u][y + 1u];
      if (y >= 1u) v += w[l - 1u][y - 1u];
      w[l][y] = v;
    }
  }
}

// Valid: no bit at 2n or above (tested only for 2n < 64), every prefix height in [0, h], final height 0. Bit i is the character i from the end: 0 is '(' and 1 is ')'.
bool mask_ok(u64 mask, u32 n, u32 h) {
  if (n < 32u && (mask >> (2u * n)) != 0u) return false;
  u32 y = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      if (y == 0u) return false;
      --y;
    } else {
      if (y >= h) return false;
      ++y;
    }
  }
  return y == 0u;
}
}  // namespace

HdResult hdyck_count(std::uint32_t n, std::uint32_t h, std::uint64_t* out) {
  if (out == nullptr) return HdResult::NullArgument;
  if (!args_ok(n, h)) return HdResult::BadArgument;
  u64 w[65][33];
  build_table(n, h, w);
  *out = w[2u * n][0];
  return HdResult::Ok;
}

HdResult hdyck_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t h, std::uint64_t* out) {
  if (out == nullptr) return HdResult::NullArgument;
  if (!args_ok(n, h)) return HdResult::BadArgument;
  if (!mask_ok(mask, n, h)) return HdResult::BadMask;
  u64 w[65][33];
  build_table(n, h, w);
  u64 sum = 0;
  u32 y = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      if (y + 1u <= h) sum += w[i - 1u][y + 1u];
      --y;
    } else {
      ++y;
    }
  }
  *out = sum;
  return HdResult::Ok;
}

HdResult hdyck_unrank(std::uint32_t n, std::uint32_t h, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return HdResult::NullArgument;
  if (!args_ok(n, h)) return HdResult::BadArgument;
  u64 w[65][33];
  build_table(n, h, w);
  if (rank >= w[2u * n][0]) return HdResult::RankTooLarge;
  u64 mask = 0;
  u32 y = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    const u64 open = (y + 1u <= h) ? w[i - 1u][y + 1u] : u64{0};
    if (rank < open) {
      ++y;
    } else {
      rank -= open;
      mask |= kOne << (i - 1u);
      --y;
    }
  }
  *out = mask;
  return HdResult::Ok;
}

HdResult hdyck_next(std::uint64_t mask, std::uint32_t n, std::uint32_t h, std::uint64_t* out) {
  if (out == nullptr) return HdResult::NullArgument;
  if (!args_ok(n, h)) return HdResult::BadArgument;
  if (!mask_ok(mask, n, h)) return HdResult::BadMask;
  // The carry: the rightmost '(' whose prefix height is at least 1. cand is its character index from the end plus one (0 = none), ycand the prefix height before it.
  u32 cand = 0, ycand = 0, y = 0;
  for (u32 i = 2u * n; i > 0u; --i) {
    if (((mask >> (i - 1u)) & 1u) != 0u) {
      --y;
    } else {
      if (y >= 1u) {
        cand = i;
        ycand = y;
      }
      ++y;
    }
  }
  if (cand == 0u) return HdResult::NoNext;
  u64 next = 0;
  for (u32 i = 2u * n; i > cand; --i) next |= mask & (kOne << (i - 1u));
  next |= kOne << (cand - 1u);
  y = ycand - 1u;
  for (u32 i = cand - 1u; i > 0u; --i) {
    // '(' while the height can still rise within h and the rest can come back to 0; otherwise ')'.
    if (y + 1u <= h && y + 1u <= i - 1u) {
      ++y;
    } else {
      next |= kOne << (i - 1u);
      --y;
    }
  }
  *out = next;
  return HdResult::Ok;
}
}  // namespace lumora::hdyck
