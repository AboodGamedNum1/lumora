// 321-avoiding permutation ranking (contract in av321.h). Pure integer, no allocation, no recursion, no global state, no static tables; local arrays of at most 37 entries (count) or
// 17 x 17 entries (rank, unrank) per call.
#include "av321.h"
namespace lumora::av321 {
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

// Completion counts. A word is built left to right. After some positions let M be the largest value so far, r the number of positions still to fill and s the number of unused values
// below M. The unused values below M must all come later, in increasing order (two of them in the wrong order, or one of them out of order, would form a pattern 321 with M), and then the
// word can be completed. The values above M are all unused, so M + 1 = n - r + s. The next value is either (a) the smallest unused value, possible when s is above 0, which leaves
// r - 1 positions and s - 1 unused values below the maximum, or (b_j), the j-th value above M (the value M + j, j = 1 to r - s), a new maximum that leaves r - 1 positions and s + j - 1
// unused values below it. Any other value gives a pattern 321 or a repeat. f[r][s] is the number of completions, f[0][0] = 1, and K_n = f[n][0]. Entries with s above r are never used.
// For r at most 16 each f[r][s] counts some of the r! orders of the r remaining values, so each entry and each partial sum is at most 16! < 2^64.
void build_counts(u64 (*f)[17], u32 n) {
  f[0][0] = 1u;
  for (u32 r = 1u; r <= n; ++r) {
    // suffix = f[r - 1][s] + ... + f[r - 1][r - 1], the options b_1 to b_(r-s) of f[r][s]; it starts at s = r (empty sum) and gains f[r - 1][s] on the way down.
    u64 suffix = 0u;
    for (u32 s = r + 1u; s > 0u; --s) {
      const u32 t = s - 1u;
      if (t < r) {
        suffix += f[r - 1u][t];
      }
      u64 c = suffix;
      if (t > 0u) {
        c += f[r - 1u][t - 1u];
      }
      f[r][t] = c;
    }
  }
}

// The value at word position j (position 0 is the most significant of the n nibbles). n is at most 16 and j below n, so the shift is at most 60.
u32 nibble(u64 mask, u32 n, u32 j) {
  return static_cast<u32>((mask >> (4u * (n - 1u - j))) & 15u);
}

// The smallest value below 16 that is not in the set (a bit set of used values). Callers use it only when an unused value below n exists.
u32 smallest_unused(u32 used) {
  u32 v = 0u;
  while (((used >> v) & 1u) != 0u) {
    ++v;
  }
  return v;
}

// Tests the mask and computes its rank: at each position the value must be unused, below n, and either the smallest unused value (option a, adds nothing) or the j-th value above the
// maximum (option b_j, adds the counts of the options before it: option a when s is above 0, and b_1 to b_(j-1)).
bool rank_of(u64 mask, u32 n, const u64 (*f)[17], u64* rank) {
  if (n < 16u && (mask >> (4u * n)) != 0u) {
    return false;
  }
  u32 used = 0u;
  u32 s = 0u;
  u64 r = 0u;
  for (u32 left = n; left > 0u; --left) {
    const u32 x = nibble(mask, n, n - left);
    if (x >= n || ((used >> x) & 1u) != 0u) {
      return false;
    }
    const u32 m1 = n - left + s;
    if (x < m1) {
      if (x != smallest_unused(used)) {
        return false;
      }
      --s;
    } else {
      const u32 j = x + 1u - m1;
      if (s > 0u) {
        r += f[left - 1u][s - 1u];
      }
      for (u32 t = 1u; t < j; ++t) {
        r += f[left - 1u][s + t - 1u];
      }
      s += j - 1u;
    }
    used |= 1u << x;
  }
  *rank = r;
  return true;
}

// The inverse walk: at each position take the first option whose count is above the rest of the rank, subtracting the counts of the options before it.
u64 unrank_of(u32 n, u64 rank, const u64 (*f)[17]) {
  u32 used = 0u;
  u32 s = 0u;
  u64 mask = 0u;
  for (u32 left = n; left > 0u; --left) {
    u32 x = 0u;
    bool placed = false;
    if (s > 0u) {
      const u64 c = f[left - 1u][s - 1u];
      if (rank < c) {
        x = smallest_unused(used);
        --s;
        placed = true;
      } else {
        rank -= c;
      }
    }
    if (!placed) {
      u32 j = 1u;
      while (rank >= f[left - 1u][s + j - 1u]) {
        rank -= f[left - 1u][s + j - 1u];
        ++j;
      }
      x = n - left + s + j - 1u;
      s += j - 1u;
    }
    used |= 1u << x;
    mask = (mask << 4u) | x;
  }
  return mask;
}
}  // namespace

A3Result av321_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return A3Result::NullArgument;
  }
  if (n > kMaxCountN) {
    return A3Result::TooLarge;
  }
  u64 k[37];
  build_catalan(k, n);
  *out = k[n];
  return A3Result::Ok;
}

A3Result av321_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return A3Result::NullArgument;
  }
  if (n > kMaxN) {
    return A3Result::BadArgument;
  }
  u64 f[17][17];
  build_counts(f, n);
  u64 r = 0u;
  if (!rank_of(mask, n, f, &r)) {
    return A3Result::BadMask;
  }
  *out = r;
  return A3Result::Ok;
}

A3Result av321_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) {
    return A3Result::NullArgument;
  }
  if (n > kMaxN) {
    return A3Result::BadArgument;
  }
  u64 f[17][17];
  build_counts(f, n);
  if (rank >= f[n][0]) {
    return A3Result::RankTooLarge;
  }
  *out = unrank_of(n, rank, f);
  return A3Result::Ok;
}

A3Result av321_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return A3Result::NullArgument;
  }
  if (n > kMaxN) {
    return A3Result::BadArgument;
  }
  u64 f[17][17];
  build_counts(f, n);
  u64 r = 0u;
  if (!rank_of(mask, n, f, &r)) {
    return A3Result::BadMask;
  }
  if (r + 1u == f[n][0]) {
    return A3Result::NoNext;
  }
  *out = unrank_of(n, r + 1u, f);
  return A3Result::Ok;
}
}  // namespace lumora::av321
