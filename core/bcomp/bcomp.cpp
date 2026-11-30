// Bounded composition ranking (contract in bcomp.h). Owned by the bcomp contributor. Method in docs/bcomp.md.
//
// A per-call local table T[j][s] holds the number of compositions of s into j parts, each from 1 to m, for j up to k and s up to n. Row 0 is (s == 0). Every other entry is a sliding window
// sum over the row above, T[j][s] = T[j-1][s-1] + ... + T[j-1][s-min(m,s)], so a row costs n steps. Every entry is the count C(s, j, m) with s and j at most 64, and the header bounds
// that by C(63, 31) = 916312070471295267. The running window sum equals T[j][s] after the subtraction and is at most twice that before it, far below 2^64. The subtraction is guarded by
// s > m (no index below 0) and never wraps, because the window sum always holds the term that is removed.
#include "bcomp.h"
namespace lumora::bcomp {
namespace {
constexpr std::uint32_t kDim = kMaxN + 1u;
using Table = std::uint64_t[kDim][kDim];
// Fills rows 0..k and columns 0..n of t. The arguments are already checked (n, k, m at most 64, m at least 1).
void build_table(Table& t, std::uint32_t n, std::uint32_t k, std::uint32_t m) {
  for (std::uint32_t s = 0; s <= n; ++s) t[0][s] = (s == 0u) ? 1u : 0u;
  for (std::uint32_t j = 1; j <= k; ++j) {
    t[j][0] = 0u;
    std::uint64_t window = 0u;
    for (std::uint32_t s = 1; s <= n; ++s) {
      window += t[j - 1u][s - 1u];
      if (s > m) window -= t[j - 1u][s - 1u - m];
      t[j][s] = window;
    }
  }
}
bool bad_args(std::uint32_t n, std::uint32_t k, std::uint32_t m) { return n > kMaxN || k > kMaxN || m == 0u || m > kMaxN; }
// Every part from 1 to m and the sum equal to n (k = 0: valid only for n = 0).
bool valid_parts(const std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m) {
  std::uint32_t sum = 0;
  for (std::uint32_t i = 0; i < k; ++i) {
    const std::uint32_t p = parts[i];
    if (p == 0u || p > m) return false;
    sum += p;
  }
  return sum == n;
}
}  // namespace
BcResult bcomp_count(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t* out) {
  if (out == nullptr) return BcResult::NullArgument;
  if (bad_args(n, k, m)) return BcResult::BadArgument;
  Table t;
  build_table(t, n, k, m);
  *out = t[k][n];
  return BcResult::Ok;
}
BcResult bcomp_rank(const std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m, std::uint64_t* out) {
  if (parts == nullptr || out == nullptr) return BcResult::NullArgument;
  if (bad_args(n, k, m)) return BcResult::BadArgument;
  if (!valid_parts(parts, k, n, m)) return BcResult::BadParts;
  Table t;
  build_table(t, n, k, m);
  // The compositions that start with a smaller part at position i come first: for each smaller value v the rest has sum rem - v in k - i - 1 parts.
  std::uint64_t rank = 0;
  std::uint32_t rem = n;
  for (std::uint32_t i = 0; i < k; ++i) {
    const std::uint32_t p = parts[i];
    for (std::uint32_t v = 1; v < p; ++v) {
      if (v <= rem) rank += t[k - i - 1u][rem - v];
    }
    rem -= p;
  }
  *out = rank;
  return BcResult::Ok;
}
BcResult bcomp_unrank(std::uint32_t n, std::uint32_t k, std::uint32_t m, std::uint64_t rank, std::uint8_t* parts) {
  if (parts == nullptr) return BcResult::NullArgument;
  if (bad_args(n, k, m)) return BcResult::BadArgument;
  Table t;
  build_table(t, n, k, m);
  if (rank >= t[k][n]) return BcResult::RankTooLarge;
  std::uint32_t rem = n;
  for (std::uint32_t i = 0; i < k; ++i) {
    std::uint32_t v = 1;
    // Skip the values whose block of compositions lies entirely below the rank. rank < the count of the remaining problem, so a value is always found at or below min(m, rem).
    while (v < m && v < rem && rank >= t[k - i - 1u][rem - v]) {
      rank -= t[k - i - 1u][rem - v];
      ++v;
    }
    parts[i] = static_cast<std::uint8_t>(v);
    rem -= v;
  }
  return BcResult::Ok;
}
BcResult bcomp_next(std::uint8_t* parts, std::uint32_t k, std::uint32_t n, std::uint32_t m) {
  if (parts == nullptr) return BcResult::NullArgument;
  if (bad_args(n, k, m)) return BcResult::BadArgument;
  if (!valid_parts(parts, k, n, m)) return BcResult::BadParts;
  // Find the last position i whose part can grow by 1: the part is below m and the parts after it sum to more than their number (they can each drop to 1 only after giving up 1).
  std::uint32_t after = 0;  // the sum of the parts after position i
  std::uint32_t i = k;
  bool found = false;
  while (i > 0u) {
    --i;
    const std::uint32_t q = k - i - 1u;  // the number of parts after position i
    if (parts[i] < m && after > q) {
      found = true;
      break;
    }
    after += parts[i];
  }
  if (!found) return BcResult::NoNext;
  ++parts[i];
  std::uint32_t left = after - 1u;  // the sum to give to the q parts after i
  std::uint32_t q = k - i - 1u;
  // The smallest completion: each part is 1 unless the parts after it cannot hold the rest (each at most m).
  for (std::uint32_t j = i + 1u; j < k; ++j) {
    --q;
    const std::uint32_t room = q * m;  // what the q parts after j can hold at most
    const std::uint32_t v = (left > room) ? (left - room) : 1u;
    parts[j] = static_cast<std::uint8_t>(v);
    left -= v;
  }
  return BcResult::Ok;
}
}  // namespace lumora::bcomp
