// Derangement ranking (contract in derange.h). Pure integer, no allocation, no recursion, no global state, no static tables; one local table per call.
#include "derange.h"
namespace lumora::derange {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// t[m][k] = the number of permutations of m items in which k given items each have one forbidden position (the forbidden positions are all different).
// t[m][0] = m!, t[m][k] = t[m][k - 1] - t[m - 1][k - 1], and t[n][n] = D_n. Every entry is at most 16! and the minuend is never below the subtrahend.
struct Table {
  u64 t[17][17];
};

void build_table(Table& tb, u32 n) {
  u64 fact = 1u;
  for (u32 m = 0u; m <= n; ++m) {
    if (m > 0u) {
      fact *= m;
    }
    tb.t[m][0] = fact;
    for (u32 k = 1u; k <= m; ++k) {
      tb.t[m][k] = tb.t[m][k - 1u] - tb.t[m - 1u][k - 1u];
    }
  }
}

// Reads the digits of a mask (the value of position i is d[i]); false when the mask is not a derangement of n elements.
bool decode(u64 mask, u32 n, u32* d) {
  if (n < 16u && (mask >> (4u * n)) != 0u) {
    return false;
  }
  u32 used = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 v = static_cast<u32>((mask >> (4u * (n - 1u - i))) & 15u);
    if (v >= n || v == i || ((used >> v) & 1u) != 0u) {
      return false;
    }
    used |= 1u << v;
    d[i] = v;
  }
  return true;
}

// The number of values in [from, n) that are not in the used set.
u32 free_from(u32 used, u32 n, u32 from) {
  u32 c = 0u;
  for (u32 v = from; v < n; ++v) {
    if (((used >> v) & 1u) == 0u) {
      ++c;
    }
  }
  return c;
}

u64 pack(const u32* d, u32 n) {
  u64 mask = 0u;
  for (u32 i = 0u; i < n; ++i) {
    mask = (mask << 4u) | d[i];
  }
  return mask;
}
}  // namespace

DrResult derange_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return DrResult::NullArgument;
  }
  if (n > kMaxCountN) {
    return DrResult::TooLarge;
  }
  u64 prev = 1u;  // D_0
  u64 cur = 0u;   // D_1
  if (n == 0u) {
    *out = 1u;
    return DrResult::Ok;
  }
  for (u32 i = 2u; i <= n; ++i) {
    const u64 nxt = static_cast<u64>(i - 1u) * (cur + prev);
    prev = cur;
    cur = nxt;
  }
  *out = cur;
  return DrResult::Ok;
}

DrResult derange_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return DrResult::NullArgument;
  }
  if (n > kMaxN) {
    return DrResult::BadArgument;
  }
  u32 d[16];
  if (!decode(mask, n, d)) {
    return DrResult::BadMask;
  }
  Table tb;
  build_table(tb, n);
  u64 rank = 0u;
  u32 used = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 m1 = n - i - 1u;
    const u32 c1 = free_from(used, n, i + 1u);
    for (u32 v = 0u; v < d[i]; ++v) {
      if (v == i || ((used >> v) & 1u) != 0u) {
        continue;
      }
      rank += tb.t[m1][(v > i) ? c1 - 1u : c1];
    }
    used |= 1u << d[i];
  }
  *out = rank;
  return DrResult::Ok;
}

DrResult derange_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) {
    return DrResult::NullArgument;
  }
  if (n > kMaxN) {
    return DrResult::BadArgument;
  }
  Table tb;
  build_table(tb, n);
  if (rank >= tb.t[n][n]) {
    return DrResult::RankTooLarge;
  }
  u32 d[16];
  u32 used = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 m1 = n - i - 1u;
    const u32 c1 = free_from(used, n, i + 1u);
    bool found = false;
    for (u32 v = 0u; v < n; ++v) {
      if (v == i || ((used >> v) & 1u) != 0u) {
        continue;
      }
      const u64 w = tb.t[m1][(v > i) ? c1 - 1u : c1];
      if (rank < w) {
        d[i] = v;
        used |= 1u << v;
        found = true;
        break;
      }
      rank -= w;
    }
    if (!found) {
      return DrResult::BadArgument;  // not reachable: the rank is below D_n
    }
  }
  *out = pack(d, n);
  return DrResult::Ok;
}

DrResult derange_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return DrResult::NullArgument;
  }
  if (n > kMaxN) {
    return DrResult::BadArgument;
  }
  u32 d[16];
  if (!decode(mask, n, d)) {
    return DrResult::BadMask;
  }
  Table tb;
  build_table(tb, n);
  // Scan positions from the right; prefix is the set of the values at positions below p.
  u32 prefix = (n >= 16u) ? 0xFFFFu : ((1u << n) - 1u);
  for (u32 q = n; q > 0u; --q) {
    const u32 p = q - 1u;
    prefix &= ~(1u << d[p]);
    const u32 m1 = n - p - 1u;
    const u32 c1 = free_from(prefix, n, p + 1u);
    u32 pick = n;  // n means none
    for (u32 v = d[p] + 1u; v < n; ++v) {
      if (v == p || ((prefix >> v) & 1u) != 0u) {
        continue;
      }
      if (tb.t[m1][(v > p) ? c1 - 1u : c1] != 0u) {
        pick = v;
        break;
      }
    }
    if (pick == n) {
      continue;
    }
    // Place pick at p, then complete the suffix with the smallest valid values.
    d[p] = pick;
    u32 used = prefix | (1u << pick);
    for (u32 i = p + 1u; i < n; ++i) {
      const u32 mm = n - i - 1u;
      const u32 cc = free_from(used, n, i + 1u);
      for (u32 v = 0u; v < n; ++v) {
        if (v == i || ((used >> v) & 1u) != 0u) {
          continue;
        }
        if (tb.t[mm][(v > i) ? cc - 1u : cc] != 0u) {
          d[i] = v;
          used |= 1u << v;
          break;
        }
      }
    }
    *out = pack(d, n);
    return DrResult::Ok;
  }
  return DrResult::NoNext;
}
}  // namespace lumora::derange
