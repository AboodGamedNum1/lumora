// Integer partition ranking (contract in ipart.h; method, bounds and proofs in docs/ipart.md). Owned by the ipart contributor.
// Method: one per-call table w[kk][mm][nn] = P(nn, kk, mm), the number of partitions of nn into exactly kk parts of at most mm, filled by
// P(nn, kk, mm) = P(nn, kk, mm - 1) + P(nn - mm, kk - 1, mm) (no part equal to mm, or at least one) over the reachable cells only
// (kk <= nn <= kk * mm). count = w[k][m][n]. rank walks the parts: at every position it adds the completions of every smaller first
// part, w[rp - 1][a][n - a]. unrank picks the smallest feasible part greedily. next is table-free: the rightmost part that can grow by
// 1 (capped by the previous part and m) with a still-feasible shorter tail, then the tail is refilled lex-smallest by the greedy
// ceil(remaining / parts-left) rule. Every table entry is a partition count with nn, kk, mm at most 32, so it is at most 919 and a u32
// holds it. Pure integer, no allocation, no recursion, no shift by 64 (no shifts at all beyond byte indexing).
#include "ipart.h"
namespace lumora::ipart {
namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using u8 = std::uint8_t;

constexpr u32 kL = kMaxN + 1u;  // 33: n, k and m are at most 32

// 35,937 u32 = 143,748 bytes, under 300,000.
struct Table {
  u32 w[kL * kL * kL];
};
constexpr u32 idx(u32 kk, u32 mm, u32 nn) { return (kk * kL + mm) * kL + nn; }

// Fills the reachable cells of w[kk][mm][nn] for 0 <= kk <= k, 0 <= mm <= m, kk <= nn <= min(n, kk * mm), and the base w[0][mm][0] = 1.
// Only reachable cells are filled, so each recurrence term is read only when its cell is reachable; otherwise the term is 0 (infeasible).
void build_table(u32 n, u32 k, u32 m, Table& t) {
  for (u32 mm = 0; mm <= m; ++mm) t.w[idx(0, mm, 0)] = 1u;
  for (u32 kk = 1; kk <= k; ++kk) {
    for (u32 mm = 1; mm <= m; ++mm) {
      const u32 hi = (n < kk * mm) ? n : kk * mm;
      for (u32 nn = kk; nn <= hi; ++nn) {
        const u32 below = (nn <= kk * (mm - 1u)) ? t.w[idx(kk, mm - 1u, nn)] : 0u;  // P(nn, kk, mm - 1): 0 when nn > kk * (mm - 1)
        const u32 drop = (nn >= mm && nn - mm >= kk - 1u) ? t.w[idx(kk - 1u, mm, nn - mm)] : 0u;  // P(nn - mm, kk - 1, mm): 0 when infeasible
        t.w[idx(kk, mm, nn)] = below + drop;
      }
    }
  }
}

// P(n, k, m), reading the table only at a reachable cell; 0 when the box (n, k, m) is infeasible.
u32 table_count(const Table& t, u32 n, u32 k, u32 m) {
  if (k == 0u) return (n == 0u) ? 1u : 0u;
  if (n < k || n > k * m) return 0u;
  return t.w[idx(k, m, n)];
}

bool args_ok(u32 n, u32 k, u32 m) { return n <= kMaxN && k <= kMaxN && m >= 1u && m <= kMaxN; }

// Valid: k = 0 only for n = 0; otherwise every part from 1 to m, the parts not increasing, and the sum equal to n.
bool parts_ok(const u8* parts, u32 k, u32 n, u32 m) {
  if (k == 0u) return n == 0u;
  u32 sum = 0;
  for (u32 i = 0; i < k; ++i) {
    if (parts[i] < 1u || parts[i] > m) return false;
    if (i > 0u && parts[i] > parts[i - 1u]) return false;
    sum += parts[i];
  }
  return sum == n;
}
}  // namespace

IpResult ipart_count(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t* out) {
  if (out == nullptr) return IpResult::NullArgument;
  if (!args_ok(n, k, m)) return IpResult::BadArgument;
  Table t;
  build_table(n, k, m, t);
  *out = table_count(t, n, k, m);
  return IpResult::Ok;
}

IpResult ipart_rank(const std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m, std::uint64_t* out) {
  if (parts == nullptr || out == nullptr) return IpResult::NullArgument;
  if (!args_ok(n, k, m)) return IpResult::BadArgument;
  if (!parts_ok(parts, k, n, m)) return IpResult::BadParts;
  Table t;
  build_table(n, k, m, t);
  u64 r = 0;
  u32 cap = m;
  for (u32 i = 0; i < k; ++i) {
    const u32 rp = k - i;                     // parts left including this one
    const u32 lo = (n + rp - 1u) / rp;        // smallest feasible first part, ceil(n / rp)
    for (u32 a = lo; a < parts[i] && a <= cap; ++a) r += t.w[idx(rp - 1u, a, n - a)];
    if (parts[i] < cap) cap = parts[i];
    n -= parts[i];
  }
  *out = r;
  return IpResult::Ok;
}

IpResult ipart_unrank(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t rank, std::uint8_t* parts) {
  if (parts == nullptr) return IpResult::NullArgument;
  if (!args_ok(n, k, m)) return IpResult::BadArgument;
  Table t;
  build_table(n, k, m, t);
  if (rank >= table_count(t, n, k, m)) return IpResult::RankTooLarge;
  u32 cap = m;
  for (u32 i = 0; i < k; ++i) {
    const u32 rp = k - i;
    const u32 lo = (n + rp - 1u) / rp;
    const u32 hi = (cap < n - (rp - 1u)) ? cap : n - (rp - 1u);
    for (u32 a = lo; a <= hi; ++a) {
      const u32 c = t.w[idx(rp - 1u, a, n - a)];
      if (rank < c) {
        parts[i] = (u8)a;
        n -= a;
        if (a < cap) cap = a;
        break;
      }
      rank -= c;
    }
  }
  return IpResult::Ok;
}

IpResult ipart_next(std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m) {
  if (parts == nullptr) return IpResult::NullArgument;
  if (!args_ok(n, k, m)) return IpResult::BadArgument;
  if (!parts_ok(parts, k, n, m)) return IpResult::BadParts;
  // The rightmost part that can grow by 1 while the shorter tail stays feasible. The tail is then the lex-smallest completion.
  for (u32 ii = k; ii-- > 0;) {
    const u32 cap = (ii == 0u) ? m : parts[ii - 1u];
    if ((u32)parts[ii] + 1u > cap) continue;
    u32 tail = 0;
    for (u32 j = ii + 1u; j < k; ++j) tail += parts[j];
    if (tail == 0u) continue;
    const u32 s = tail - 1u, left = k - ii - 1u;
    if (s < left || s > left * ((u32)parts[ii] + 1u)) continue;
    parts[ii] += 1u;
    u32 c2 = parts[ii];
    u32 rem = s;
    for (u32 j = ii + 1u; j < k; ++j) {
      const u32 l = k - j;
      u32 a = (rem + l - 1u) / l;
      if (a > c2) a = c2;
      parts[j] = (u8)a;
      rem -= a;
      if (a < c2) c2 = a;
    }
    return IpResult::Ok;
  }
  return IpResult::NoNext;
}
}  // namespace lumora::ipart
