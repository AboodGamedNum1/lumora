// Cyclic permutation ranking (contract in cycperm.h). Pure integer, no allocation, no recursion, no global state, no static tables; local arrays of 16 or 17 entries per call.
#include "cycperm.h"
namespace lumora::cycperm {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;

// f[k] = k! for k = 0 to n (n at most 16, the array has 17 entries). C_n = f[n - 1] for n at least 2, and C_0 = C_1 = 1.
void build_fact(u64* f, u32 n) {
  f[0] = 1u;
  for (u32 k = 1u; k <= n; ++k) {
    f[k] = f[k - 1u] * static_cast<u64>(k);
  }
}

// Reads the values of a mask (the value of position i is p[i]) and tests that p is one cycle of length n: no bit at 4n or above, every value below n, and the walk 0, p(0), p(p(0)), ...
// returns to 0 for the first time after exactly n steps. Such a walk visits n different elements, so all values are different as well. n = 0 has only the mask 0.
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
  u32 x = 0u;
  for (u32 s = 1u; s <= n; ++s) {
    x = p[x];
    if (x == 0u) {
      return s == n;
    }
  }
  return n == 0u;
}

// The chains of the positions assigned so far: head[t] is the first element of the chain that ends in t, tail[h] the last element of the chain that starts in h (an unassigned element
// is a chain of its own). Assigning p(i) = v joins the chain that ends in i to the chain that starts in v. `used` has bit v set when some earlier position has the value v, so the
// chain heads are the elements outside `used`. A value v is allowed at position i (not the last) when v is a chain head and v is not the head of the chain that ends in i, since that
// would close a cycle shorter than n. With c = n - i chains before the assignment, c - 1 values are allowed and each leaves (c - 2)! completions, (c - 1)! in all.
struct Chains {
  u32 head[16];
  u32 tail[16];
  u32 used;
};

void chains_init(Chains* ch) {
  for (u32 j = 0u; j < 16u; ++j) {
    ch->head[j] = j;
    ch->tail[j] = j;
  }
  ch->used = 0u;
}

void chains_assign(Chains* ch, u32 i, u32 v) {
  const u32 h = ch->head[i];
  const u32 t = ch->tail[v];
  ch->used |= 1u << v;
  ch->head[t] = h;
  ch->tail[h] = t;
}

// The rank of a valid p: the sum over the positions i before the last of (the number of allowed values below p(i)) times (n - i - 2)!.
u64 rank_of(const u32* p, u32 n, const u64* f) {
  Chains ch;
  chains_init(&ch);
  u64 r = 0u;
  for (u32 i = 0u; i + 1u < n; ++i) {
    u32 cnt = 0u;
    for (u32 v = 0u; v < p[i]; ++v) {
      if (((ch.used >> v) & 1u) == 0u) {
        if (v != ch.head[i]) {
          ++cnt;
        }
      }
    }
    r += static_cast<u64>(cnt) * f[n - i - 2u];
    chains_assign(&ch, i, p[i]);
  }
  return r;
}

// The mask of the cyclic permutation of n elements with rank `rank` (below C_n).
u64 unrank_of(u32 n, u64 rank, const u64* f) {
  Chains ch;
  chains_init(&ch);
  u64 m = 0u;
  for (u32 i = 0u; i < n; ++i) {
    const u32 c = n - i;
    u32 w = 0u;
    if (c == 1u) {
      for (u32 v = 0u; v < n; ++v) {
        if (((ch.used >> v) & 1u) == 0u) {
          w = v;
        }
      }
    } else {
      const u64 idx = rank / f[c - 2u];
      rank -= idx * f[c - 2u];
      u64 seen = 0u;
      for (u32 v = 0u; v < n; ++v) {
        if (((ch.used >> v) & 1u) != 0u || v == ch.head[i]) {
          continue;
        }
        if (seen == idx) {
          w = v;
          break;
        }
        ++seen;
      }
    }
    m = (m << 4u) | static_cast<u64>(w);
    chains_assign(&ch, i, w);
  }
  return m;
}
}  // namespace

CycResult cycperm_count(std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return CycResult::NullArgument;
  }
  if (n > kMaxCountN) {
    return CycResult::TooLarge;
  }
  u64 c = 1u;
  for (u32 k = 2u; k < n; ++k) {
    c *= static_cast<u64>(k);
  }
  *out = c;
  return CycResult::Ok;
}

CycResult cycperm_rank(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return CycResult::NullArgument;
  }
  if (n > kMaxN) {
    return CycResult::BadArgument;
  }
  u32 p[16];
  if (!decode(mask, n, p)) {
    return CycResult::BadMask;
  }
  u64 f[17];
  build_fact(f, n);
  *out = rank_of(p, n, f);
  return CycResult::Ok;
}

CycResult cycperm_unrank(std::uint32_t n, std::uint64_t rank, std::uint64_t* out) {
  if (out == nullptr) {
    return CycResult::NullArgument;
  }
  if (n > kMaxN) {
    return CycResult::BadArgument;
  }
  u64 f[17];
  build_fact(f, n);
  const u64 total = n < 2u ? 1u : f[n - 1u];
  if (rank >= total) {
    return CycResult::RankTooLarge;
  }
  *out = unrank_of(n, rank, f);
  return CycResult::Ok;
}

CycResult cycperm_next(std::uint64_t mask, std::uint32_t n, std::uint64_t* out) {
  if (out == nullptr) {
    return CycResult::NullArgument;
  }
  if (n > kMaxN) {
    return CycResult::BadArgument;
  }
  u32 p[16];
  if (!decode(mask, n, p)) {
    return CycResult::BadMask;
  }
  u64 f[17];
  build_fact(f, n);
  const u64 total = n < 2u ? 1u : f[n - 1u];
  const u64 r = rank_of(p, n, f);
  if (r + 1u == total) {
    return CycResult::NoNext;
  }
  *out = unrank_of(n, r + 1u, f);
  return CycResult::Ok;
}
}  // namespace lumora::cycperm
