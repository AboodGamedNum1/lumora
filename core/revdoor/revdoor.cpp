// Revolving door ranking of the k-subsets of n elements as u64 masks (contract in revdoor.h; method and bounds in docs/revdoor.md).
// Method: R(n, k) = R(n - 1, k) followed by the reverse of R(n - 1, k - 1) with n - 1 added. Writing the chosen elements as c_1 < ... < c_t, the rank of the set among the t-subsets is
//   rank_t = C(c_t + 1, t) - 1 - rank_{t-1}   (rank_0 = 0),
// because the sets whose largest element is c_t form the reversed block R(c_t, t - 1) that starts at C(c_t, t) and has C(c_t, t - 1) sets. The unrank walks down: c_t is the largest c with C(c, t) at most
// the rank, and the rank for the lower part is C(c_t + 1, t) - 1 - rank. The successor is Knuth's direct rule (TAOCP 7.2.1.3, Algorithm R) on the positions c_1 < ... < c_k, not rank and unrank.
// One per-call Pascal table (65 x 65 u64 = 33,800 bytes, every entry at most C(64, 32) so nothing wraps). Pure integer, no recursion, no shift by 64 (every shift amount is at most 63).
#include "revdoor.h"
namespace lumora::revdoor {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kOne = 1u;

using Pascal = u64[65][65];

// c[i][j] = C(i, j) for 0 <= j <= i <= 64 (and 0 for j above i).
void build_pascal(Pascal& c) {
  for (u32 i = 0; i <= 64u; ++i) {
    for (u32 j = 0; j <= 64u; ++j) {
      if (j == 0u) {
        c[i][j] = 1u;
      } else if (i == 0u || j > i) {
        c[i][j] = 0u;
      } else {
        c[i][j] = c[i - 1u][j - 1u] + c[i - 1u][j];
      }
    }
  }
}

u32 popcount(u64 m) {
  u32 n = 0u;
  while (m != 0u) {
    m &= m - 1u;
    ++n;
  }
  return n;
}

bool mask_ok(u64 mask, u32 n, u32 k) {
  if (n < 64u && (mask >> n) != 0u) return false;
  return popcount(mask) == k;
}

bool args_ok(u32 n, u32 k) { return n <= kMaxN && k <= n; }
}  // namespace

RdResult rdoor_count(std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
  if (out == nullptr) return RdResult::NullArgument;
  if (!args_ok(n, k)) return RdResult::BadArgument;
  Pascal c;
  build_pascal(c);
  *out = c[n][k];
  return RdResult::Ok;
}

RdResult rdoor_rank(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
  if (out == nullptr) return RdResult::NullArgument;
  if (!args_ok(n, k)) return RdResult::BadArgument;
  if (!mask_ok(mask, n, k)) return RdResult::BadMask;
  Pascal c;
  build_pascal(c);
  u64 r = 0;
  u32 j = 0;
  for (u32 pos = 0; pos < n; ++pos) {
    if (((mask >> pos) & 1u) == 0u) continue;
    ++j;
    r = c[pos + 1u][j] - 1u - r;
  }
  *out = r;
  return RdResult::Ok;
}

RdResult rdoor_unrank(std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) return RdResult::NullArgument;
  if (!args_ok(n, k)) return RdResult::BadArgument;
  Pascal c;
  build_pascal(c);
  if (rank >= c[n][k]) return RdResult::RankTooLarge;
  u64 mask = 0;
  u32 top = n;  // the next element is below top
  u64 r = rank;
  for (u32 t = k; t >= 1u; --t) {
    u32 e = top - 1u;  // largest candidate
    while (c[e][t] > r) --e;
    mask |= kOne << e;
    r = c[e + 1u][t] - 1u - r;
    top = e;
  }
  *out = mask;
  return RdResult::Ok;
}

RdResult rdoor_next(std::uint64_t mask, std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
  if (out == nullptr) return RdResult::NullArgument;
  if (!args_ok(n, k)) return RdResult::BadArgument;
  if (!mask_ok(mask, n, k)) return RdResult::BadMask;
  if (k == 0u) return RdResult::NoNext;
  // c[1..k] the chosen elements in increasing order, c[k + 1] = n as the sentinel.
  u32 c[67];
  {
    u32 j = 0;
    for (u32 pos = 0; pos < n; ++pos) {
      if (((mask >> pos) & 1u) != 0u) c[++j] = pos;
    }
    c[k + 1u] = n;
  }
  u32 j = 2;
  bool decrease;  // true: try to decrease c_j (step R4), false: try to increase c_j (step R5)
  bool moved = false;
  if ((k & 1u) != 0u) {
    if (c[1] + 1u < c[2]) {
      ++c[1];
      moved = true;
    }
    decrease = true;
  } else {
    if (c[1] > 0u) {
      --c[1];
      moved = true;
    }
    decrease = false;
  }
  while (!moved) {
    if (j > k) return RdResult::NoNext;
    if (decrease) {
      if (c[j] >= j) {
        c[j] = c[j - 1u];
        c[j - 1u] = j - 2u;
        moved = true;
      } else {
        ++j;
        decrease = false;
      }
    } else {
      if (c[j] + 1u < c[j + 1u]) {
        c[j - 1u] = c[j];
        ++c[j];
        moved = true;
      } else {
        ++j;
        decrease = true;
      }
    }
  }
  u64 next = 0;
  for (u32 i = 1; i <= k; ++i) next |= kOne << c[i];
  *out = next;
  return RdResult::Ok;
}
}  // namespace lumora::revdoor
