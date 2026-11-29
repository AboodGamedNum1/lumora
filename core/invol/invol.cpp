// Involution ranking (contract in invol.h). Pure integer, no allocation, no recursion, no global state, no static tables; one local table per call.
#include "invol.h"
namespace lumora::invol {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// t[k] = I_k for k = 0 to n (n at most 16), by I_k = I_(k-1) + (k - 1) I_(k-2). The array has 17 entries, so t[1] is always in range. Every entry is at most I_16 = 46206736.
void build_table(u64* t, u32 n) {
  t[0] = 1u;
  t[1] = 1u;
  for (u32 k = 2u; k <= n; ++k) {
    t[k] = t[k - 1u] + static_cast<u64>(k - 1u) * t[k - 2u];
  }
}

// Reads the values of a mask (the value of position i is p[i]); false when the mask is not an involution of n elements. The test p(p(i)) = i also rejects a repeated value,
// since two positions with the same value v would both be the image of p(v).
bool decode(u64 mask, u32 n, u32* p) {
  if (n < 16u && (mask >> (4u * n)) != 0u) {
    return false;
  }
  for (u32 i = 0u; i < n; ++i) {
    const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);
    if (v >= n) {
      return false;
    }
    p[i] = v;
  }
  for (u32 i = 0u; i < n; ++i) {
    if (p[p[i]] != i) {
      return false;
    }
  }
  return true;
}

// The number of positions above i that no earlier position forces (position v is forced when some earlier position j has p(j) = v).
u32 free_above(u32 forced, u32 n, u32 i) {
  u32 f = 0u;
  for (u32 v = i + 1u; v < n; ++v) {
    if (((forced >> v) & 1u) == 0u) {
      ++f;
    }
  }
  return f;
}

// The rank of a valid involution. A forced position has one choice. At a free position i with f free positions above it, p(i) = i leaves I_f completions and p(i) = v
// leaves I_(f - 1), so the choices below p(i) contribute I_f plus one I_(f - 1) for each free position between i and v.
u64 rank_of(const u32* p, u32 n, const u64* t) {
  u32 forced = 0u;
  u64 r = 0u;
  for (u32 i = 0u; i < n; ++i) {
    if (((forced >> i) & 1u) != 0u) {
      continue;
    }
    if (p[i] != i) {
      const u32 f = free_above(forced, n, i);
      u32 between = 0u;
      for (u32 v = i + 1u; v < p[i]; ++v) {
        if (((forced >> v) & 1u) == 0u) {
          ++between;
        }
      }
      r += t[f] + static_cast<u64>(between) * t[f - 1u];
      forced |= 1u << p[i];
    }
  }
  return r;
}

// The mask of the involution of n elements with rank r (r below I_n), the inverse of rank_of.
u64 unrank_of(u32 n, u64 r, const u64* t) {
  u32 p[16];
  u32 forced = 0u;
  for (u32 i = 0u; i < n; ++i) {
    if (((forced >> i) & 1u) != 0u) {
      continue;
    }
    const u32 f = free_above(forced, n, i);
    if (r < t[f]) {
      p[i] = i;
      continue;
    }
    r -= t[f];
    const u64 idx = r / t[f - 1u];
    r %= t[f - 1u];
    u32 seen = 0u;
    u32 w = 0u;
    for (u32 v = i + 1u; v < n; ++v) {
      if (((forced >> v) & 1u) != 0u) {
        continue;
      }
      if (seen == idx) {
        w = v;
        break;
      }
      ++seen;
    }
    p[i] = w;
    p[w] = i;
    forced |= 1u << w;
  }
  u64 mask = 0u;
  for (u32 i = 0u; i < n; ++i) {
    mask = (mask << 4u) | p[i];
  }
  return mask;
}
}  // namespace

InvResult invol_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return InvResult::NullArgument;
  }
  if (n > kMaxCountN) {
    return InvResult::TooLarge;
  }
  // prev = I_(k - 1) and cur = I_k, starting at k = 1. The step k = 31 adds 30 I_29 to I_30 and gives I_31 < 2^64, so no step overflows.
  u64 prev = 1u;
  u64 cur = 1u;
  for (u32 k = 2u; k <= n; ++k) {
    const u64 nxt = cur + static_cast<u64>(k - 1u) * prev;
    prev = cur;
    cur = nxt;
  }
  *out = cur;
  return InvResult::Ok;
}

InvResult invol_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return InvResult::NullArgument;
  }
  if (n > kMaxN) {
    return InvResult::BadArgument;
  }
  u32 p[16];
  if (!decode(mask, n, p)) {
    return InvResult::BadMask;
  }
  u64 t[17];
  build_table(t, n);
  *out = rank_of(p, n, t);
  return InvResult::Ok;
}

InvResult invol_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) {
    return InvResult::NullArgument;
  }
  if (n > kMaxN) {
    return InvResult::BadArgument;
  }
  u64 t[17];
  build_table(t, n);
  if (rank >= t[n]) {
    return InvResult::RankTooLarge;
  }
  *out = unrank_of(n, rank, t);
  return InvResult::Ok;
}

InvResult invol_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return InvResult::NullArgument;
  }
  if (n > kMaxN) {
    return InvResult::BadArgument;
  }
  u32 p[16];
  if (!decode(mask, n, p)) {
    return InvResult::BadMask;
  }
  u64 t[17];
  build_table(t, n);
  const u64 r = rank_of(p, n, t);
  if (r + 1u == t[n]) {
    return InvResult::NoNext;
  }
  *out = unrank_of(n, r + 1u, t);
  return InvResult::Ok;
}
}  // namespace lumora::invol
