// 231-avoiding permutation ranking (contract in av231.h). Pure integer, no allocation, no recursion, no global state, no static tables; local arrays of at most 37 entries per call.
#include "av231.h"
namespace lumora::av231 {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// k[t] = K_t for t = 0 to m, by the sum K_t = K_0 K_(t-1) + ... + K_(t-1) K_0. The products pair up (K_i K_j and K_j K_i), so the sum is twice the first half plus, for odd t, the middle
// product. Every product K_i K_j with i + j = t - 1 is at most K_t, and every partial sum is at most K_t, so for m up to 36 no intermediate exceeds K_36 < 2^64. The array of the caller
// has m + 1 entries.
void build_catalan(u64* k, u32 m) {
  k[0] = 1u;
  for (u32 t = 1u; t <= m; ++t) {
    u64 s = 0u;
    for (u32 i = 0u; i < t / 2u; ++i) {
      s += k[i] * k[t - 1u - i];
    }
    s += s;
    if (t % 2u == 1u) {
      s += k[t / 2u] * k[t / 2u];
    }
    k[t] = s;
  }
}

// The value at word position j (position 0 is the most significant of the n nibbles). n is at most 16 and j below n, so the shift is at most 60.
u32 nibble(u64 mask, u32 n, u32 j) {
  return static_cast<u32>((mask >> (4u * (n - 1u - j))) & 15u);
}

// Tests the mask and computes its rank. A 231-avoiding word of the values base to base + len - 1 in len positions starting at lo is: a first value v, then a 231-avoiding word of the
// a = v - base values below v (a positions), then a 231-avoiding word of the values above v (the other len - 1 - a positions). Its rank inside the segment is the number of words
// with a smaller first value, sum of K_u K_(len-1-u) for u below a, plus the rank of the first part times K_(len-1-a), plus the rank of the second part. An explicit stack of the open
// segments replaces the recursion (the segments are disjoint and not empty, so at most 16 are open); the weight of a segment is the factor its rank gets in the total rank. Every
// position is the first value of exactly one segment, and each first value is range-checked, so the values are different and below n whenever the walk succeeds.
bool rank_of(u64 mask, u32 n, const u64* k, u64* rank) {
  if (n < 16u && (mask >> (4u * n)) != 0u) {
    return false;
  }
  u32 slo[16];
  u32 slen[16];
  u32 sbase[16];
  u64 sw[16];
  u32 top = 0u;
  u64 r = 0u;
  if (n > 0u) {
    slo[0] = 0u;
    slen[0] = n;
    sbase[0] = 0u;
    sw[0] = 1u;
    top = 1u;
  }
  while (top > 0u) {
    --top;
    const u32 lo = slo[top];
    const u32 len = slen[top];
    const u32 base = sbase[top];
    const u64 w = sw[top];
    const u32 v = nibble(mask, n, lo);
    if (v < base || v >= base + len) {
      return false;
    }
    const u32 a = v - base;
    u64 off = 0u;
    for (u32 u = 0u; u < a; ++u) {
      off += k[u] * k[len - 1u - u];
    }
    r += w * off;
    if (v > base) {
      slo[top] = lo + 1u;
      slen[top] = a;
      sbase[top] = base;
      sw[top] = w * k[len - 1u - a];
      ++top;
    }
    if (v + 1u < base + len) {
      slo[top] = lo + 1u + a;
      slen[top] = len - 1u - a;
      sbase[top] = v + 1u;
      sw[top] = w;
      ++top;
    }
  }
  *rank = r;
  return true;
}

// The inverse walk. For a segment (lo, len, base) and a rank r below K_len, the first value is base + a with a the smallest index such that r is below the number of words with a first
// value up to base + a; the rest of the rank splits into the rank of the first part (r div K_(len-1-a)) and of the second part (r mod K_(len-1-a)).
u64 unrank_of(u32 n, u64 rank, const u64* k) {
  u32 slo[16];
  u32 slen[16];
  u32 sbase[16];
  u64 sr[16];
  u32 top = 0u;
  u64 mask = 0u;
  if (n > 0u) {
    slo[0] = 0u;
    slen[0] = n;
    sbase[0] = 0u;
    sr[0] = rank;
    top = 1u;
  }
  while (top > 0u) {
    --top;
    const u32 lo = slo[top];
    const u32 len = slen[top];
    const u32 base = sbase[top];
    u64 r = sr[top];
    u32 a = 0u;
    while (r >= k[a] * k[len - 1u - a]) {
      r -= k[a] * k[len - 1u - a];
      ++a;
    }
    const u32 b = len - 1u - a;
    mask |= static_cast<u64>(base + a) << (4u * (n - 1u - lo));
    if (a > 0u) {
      slo[top] = lo + 1u;
      slen[top] = a;
      sbase[top] = base;
      sr[top] = r / k[b];
      ++top;
    }
    if (a + 1u < len) {
      slo[top] = lo + 1u + a;
      slen[top] = b;
      sbase[top] = base + a + 1u;
      sr[top] = r % k[b];
      ++top;
    }
  }
  return mask;
}
}  // namespace

AvResult av231_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return AvResult::NullArgument;
  }
  if (n > kMaxCountN) {
    return AvResult::TooLarge;
  }
  u64 k[37];
  build_catalan(k, n);
  *out = k[n];
  return AvResult::Ok;
}

AvResult av231_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return AvResult::NullArgument;
  }
  if (n > kMaxN) {
    return AvResult::BadArgument;
  }
  u64 k[17];
  build_catalan(k, n);
  u64 r = 0u;
  if (!rank_of(mask, n, k, &r)) {
    return AvResult::BadMask;
  }
  *out = r;
  return AvResult::Ok;
}

AvResult av231_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) {
    return AvResult::NullArgument;
  }
  if (n > kMaxN) {
    return AvResult::BadArgument;
  }
  u64 k[17];
  build_catalan(k, n);
  if (rank >= k[n]) {
    return AvResult::RankTooLarge;
  }
  *out = unrank_of(n, rank, k);
  return AvResult::Ok;
}

AvResult av231_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return AvResult::NullArgument;
  }
  if (n > kMaxN) {
    return AvResult::BadArgument;
  }
  u64 k[17];
  build_catalan(k, n);
  u64 r = 0u;
  if (!rank_of(mask, n, k, &r)) {
    return AvResult::BadMask;
  }
  if (r + 1u == k[n]) {
    return AvResult::NoNext;
  }
  *out = unrank_of(n, r + 1u, k);
  return AvResult::Ok;
}
}  // namespace lumora::av231
