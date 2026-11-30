// Gap-limited subset ranking (contract in sparsek.h; method, bounds and proofs in docs/sparsek.md). Owned by the sparsek contributor.
// Method: gap compression. The element j of a valid subset (j = 0 the lowest) maps to c_j = e_j - j(g - 1); the valid subsets are exactly the plain k-subsets of {0, ..., t - 1} with t = n - (k - 1)(g - 1),
// and the order is preserved. One per-call Pascal table c[i][j] (rows 0..t, columns 0..k) gives the count, the rank (a sum of table entries) and the unrank (a greedy walk from the top element).
// Every table entry is at most C(64, 32), and no shift amount reaches 64: every shifted position is below n <= 64. Pure integer, no recursion, no static tables, no allocation.
#include "sparsek.h"
namespace lumora::sparsek {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kOne = 1u;

bool args_ok(u32 n, u32 k, u32 g) { return n <= kMaxN && k <= kMaxN && g >= 1u && g <= kMaxN; }

// Compressed size t = n - (k - 1)(g - 1) for k >= 1. False when no valid subset exists (n < k + (k - 1)(g - 1), at most 4033 in u32, so nothing wraps).
bool shape(u32 n, u32 k, u32 g, u32* t) {
  const u32 span = (k - 1u) * (g - 1u);
  if (n < k + span) return false;
  *t = n - span;
  return true;
}

// c[i][j] = C(i, j) for i = 0..t and j = 0..k (t <= 64, k <= t). Every cell read is written first; the sum stays at most C(64, 32).
void build_table(u32 t, u32 k, u64 (*c)[65]) {
  for (u32 i = 0; i <= t; ++i) {
    c[i][0] = 1u;
    for (u32 j = 1; j <= k; ++j) c[i][j] = (i == 0u) ? u64{0} : c[i - 1u][j - 1u] + c[i - 1u][j];
  }
}

// Valid: no bit at n or above (tested only for n < 64), exactly k bits, any two set bits at least g apart.
bool mask_ok(u64 mask, u32 n, u32 k, u32 g) {
  if (n < 64u && (mask >> n) != 0u) return false;
  u32 cnt = 0, last = 0;
  for (u32 i = 0; i < n; ++i) {
    if (((mask >> i) & 1u) != 0u) {
      if (cnt > 0u && i - last < g) return false;
      last = i;
      ++cnt;
    }
  }
  return cnt == k;
}
}  // namespace

SkResult sparsek_count(std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t* out) {
  if (out == nullptr) return SkResult::NullArgument;
  if (!args_ok(n, k, g)) return SkResult::BadArgument;
  if (k == 0u) {
    *out = 1u;
    return SkResult::Ok;
  }
  u32 t = 0;
  if (!shape(n, k, g, &t)) {
    *out = 0u;
    return SkResult::Ok;
  }
  u64 c[65][65];
  build_table(t, k, c);
  *out = c[t][k];
  return SkResult::Ok;
}

SkResult sparsek_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t* out) {
  if (out == nullptr) return SkResult::NullArgument;
  if (!args_ok(n, k, g)) return SkResult::BadArgument;
  if (!mask_ok(mask, n, k, g)) return SkResult::BadMask;
  if (k == 0u) {
    *out = 0u;
    return SkResult::Ok;
  }
  const u32 t = n - (k - 1u) * (g - 1u);  // a valid mask implies n >= k + (k - 1)(g - 1), so t >= k and nothing wraps
  u64 c[65][65];
  build_table(t, k, c);
  u64 sum = 0;
  u32 j = 0;
  for (u32 i = 0; i < n; ++i) {
    if (((mask >> i) & 1u) != 0u) {
      sum += c[i - j * (g - 1u)][j + 1u];
      ++j;
    }
  }
  *out = sum;
  return SkResult::Ok;
}

SkResult sparsek_unrank(std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return SkResult::NullArgument;
  if (!args_ok(n, k, g)) return SkResult::BadArgument;
  if (k == 0u) {
    if (rank != 0u) return SkResult::RankTooLarge;
    *out = 0u;
    return SkResult::Ok;
  }
  u32 t = 0;
  if (!shape(n, k, g, &t)) return SkResult::RankTooLarge;
  u64 c[65][65];
  build_table(t, k, c);
  if (rank >= c[t][k]) return SkResult::RankTooLarge;
  u64 mask = 0;
  u32 cc = t;  // exclusive bound for the next compressed element
  for (u32 j = k; j >= 1u; --j) {
    while (c[cc - 1u][j] > rank) --cc;
    const u32 e = cc - 1u;
    rank -= c[e][j];
    mask |= kOne << (e + (j - 1u) * (g - 1u));
    cc = e;
  }
  *out = mask;
  return SkResult::Ok;
}

SkResult sparsek_next(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint32_t g, std::uint64_t* out) {
  if (out == nullptr) return SkResult::NullArgument;
  if (!args_ok(n, k, g)) return SkResult::BadArgument;
  if (!mask_ok(mask, n, k, g)) return SkResult::BadMask;
  if (k == 0u) return SkResult::NoNext;
  u32 e[64];
  u32 m = 0;
  for (u32 i = 0; i < n; ++i) {
    if (((mask >> i) & 1u) != 0u) e[m++] = i;
  }
  // The lowest element that can move up by one: the gap to the element above is more than g (or it is the top element and not at n - 1).
  u32 j = 0;
  while (j < k) {
    const bool room = (j + 1u < k) ? (e[j + 1u] - e[j] > g) : (e[j] + 1u < n);
    if (room) break;
    ++j;
  }
  if (j == k) return SkResult::NoNext;
  u64 next = 0;
  for (u32 i = j + 1u; i < k; ++i) next |= kOne << e[i];
  next |= kOne << (e[j] + 1u);
  for (u32 i = 0; i < j; ++i) next |= kOne << (i * g);
  *out = next;
  return SkResult::Ok;
}
}  // namespace lumora::sparsek
