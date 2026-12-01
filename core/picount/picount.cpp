#include "picount.h"
namespace lumora::picount {
namespace {
// Integer square root: largest r with r * r <= x. Pure integer, no shifts.
std::uint32_t isqrt_u32(std::uint32_t x) {
  std::uint32_t lo = 0;
  std::uint32_t hi = 65535;
  while (lo < hi) {
    const std::uint32_t mid = lo + (hi - lo + 1) / 2;
    if (static_cast<std::uint64_t>(mid) * mid <= x) {
      lo = mid;
    } else {
      hi = mid - 1;
    }
  }
  return lo;
}
// Lucy_Hedgehog over the values floor(x / i), odd numbers only. After the prime 2 is sieved out,
// cnt(v) is the number of odd numbers in [3, v] with no prime factor below the current prime p, and
// the step for an odd prime p is cnt(v) -= cnt(v / p) - cnt(p - 1). cnt(w) is the same for w and for
// w - 1 when w is even, so only odd arguments are stored: small[j] = cnt(2j + 1) for 2j + 1 <= r,
// large[k] = cnt(floor(x / (2k + 1))) for 2k + 1 <= r. pi(x) = cnt(x) + 1 for x >= 2.
std::uint32_t lucy_count(std::uint32_t x) {
  if (x < 2) return 0;
  const std::uint32_t r = isqrt_u32(x);
  const std::uint32_t h = (r + 1) / 2;  // number of odd values 1, 3, ..., <= r
  std::uint32_t small[15811];
  std::uint32_t large[15811];
  for (std::uint32_t j = 0; j < h; ++j) {
    small[j] = j;                          // cnt(2j + 1) = j
    large[j] = (x / (2u * j + 1u) - 1u) / 2u;  // cnt(w) = (w - 1) / 2
  }
  for (std::uint32_t p = 3; p <= r; p += 2) {
    const std::uint32_t jp = (p - 1) / 2;
    if (small[jp] == small[jp - 1]) continue;  // p is not prime
    const std::uint32_t pc = small[jp - 1];    // cnt(p - 1): the odd primes below p
    const std::uint64_t p2 = static_cast<std::uint64_t>(p) * p;
    if (p2 > x) break;
    const std::uint32_t lim = x / static_cast<std::uint32_t>(p2);
    const std::uint32_t imax = lim < r ? lim : r;
    const std::uint32_t kmax = (imax - 1) / 2;  // odd i = 2k + 1 <= imax (imax >= 1 here)
    std::uint32_t k = 0;
    for (; k <= kmax && (2u * k + 1u) * p <= r; ++k) large[k] -= large[((2u * k + 1u) * p - 1u) / 2u] - pc;
    for (; k <= kmax; ++k) large[k] -= small[(x / ((2u * k + 1u) * p) - 1u) / 2u] - pc;
    // small[j] for 2j + 1 >= p^2: cnt(v / p) at w = v / p, whose index is (w - 1) / 2.
    // small[j] for 2j + 1 >= p^2 loses cnt(v / p) - cnt(p - 1). v / p is constant on the block
    // [q * p, q * p + p - 1], so there is no division per v. Blocks run from the top down so each
    // small[(q - 1) / 2] is still the old value when it is read (q < q * p).
    if (p2 <= r) {
      for (std::uint32_t q = r / p; q >= p; --q) {
        const std::uint32_t sub = small[(q - 1u) / 2u] - pc;
        std::uint32_t top = q * p + (p - 1u);
        if (top > r) top = r;
        for (std::uint32_t j = (top - 1u) / 2u; j >= (q * p) / 2u; --j) small[j] -= sub;
      }
    }
  }
  return large[0] + 1u;
}
std::uint64_t lucy_sum(std::uint32_t x) {
  if (x < 2) return 0;
  const std::uint32_t r = isqrt_u32(x);
  const std::uint32_t h = (r + 1) / 2;
  std::uint64_t small[5000];
  std::uint64_t large[5000];
  for (std::uint32_t j = 0; j < h; ++j) {
    const std::uint64_t a = (2ull * j + 2ull) / 2ull;  // (v + 1) / 2 for v = 2j + 1, that is j + 1
    const std::uint64_t w = x / (2u * j + 1u);
    const std::uint64_t b = (w + 1ull) / 2ull;
    small[j] = a * a - 1ull;  // sum of the odd numbers in [3, v] = ((v + 1) / 2)^2 - 1
    large[j] = b * b - 1ull;
  }
  for (std::uint32_t p = 3; p <= r; p += 2) {
    const std::uint32_t jp = (p - 1) / 2;
    if (small[jp] == small[jp - 1]) continue;
    const std::uint64_t sp = small[jp - 1];  // the sum of the odd primes below p
    const std::uint64_t p2 = static_cast<std::uint64_t>(p) * p;
    if (p2 > x) break;
    const std::uint32_t lim = x / static_cast<std::uint32_t>(p2);
    const std::uint32_t imax = lim < r ? lim : r;
    const std::uint32_t kmax = (imax - 1) / 2;
    std::uint32_t k = 0;
    for (; k <= kmax && (2u * k + 1u) * p <= r; ++k) {
      large[k] -= p * (large[((2u * k + 1u) * p - 1u) / 2u] - sp);
    }
    for (; k <= kmax; ++k) large[k] -= p * (small[(x / ((2u * k + 1u) * p) - 1u) / 2u] - sp);
    if (p2 <= r) {
      for (std::uint32_t q = r / p; q >= p; --q) {
        const std::uint64_t sub = p * (small[(q - 1u) / 2u] - sp);
        std::uint32_t top = q * p + (p - 1u);
        if (top > r) top = r;
        for (std::uint32_t j = (top - 1u) / 2u; j >= (q * p) / 2u; --j) small[j] -= sub;
      }
    }
  }
  return large[0] + 2u;  // plus the prime 2
}
}  // namespace
PcResult pi_count(std::uint32_t x, std::uint64_t* out) {
  if (out == nullptr) return PcResult::NullArgument;
  if (x > kMaxPiX) return PcResult::BadArgument;
  *out = lucy_count(x);
  return PcResult::Ok;
}
PcResult prime_sum(std::uint32_t x, std::uint64_t* out) {
  if (out == nullptr) return PcResult::NullArgument;
  if (x > kMaxSumX) return PcResult::BadArgument;
  *out = lucy_sum(x);
  return PcResult::Ok;
}
PcResult nth_prime(std::uint32_t n, std::uint32_t* out) {
  if (out == nullptr) return PcResult::NullArgument;
  if (n == 0 || n > kMaxNthN) return PcResult::BadArgument;
  // Smallest x with pi(x) >= n. Invariant: pi(lo) = clo < n <= chi = pi(hi). Steps alternate between
  // linear interpolation of pi and bisection, so the bracket at least halves every two steps.
  std::uint32_t lo = 1;
  std::uint32_t hi = 99999989u;
  std::uint32_t clo = 0;
  std::uint32_t chi = kMaxNthN;
  bool interpolate = true;
  while (hi - lo > 1) {
    std::uint32_t mid = lo + (hi - lo) / 2;
    if (interpolate) {
      mid = lo + static_cast<std::uint32_t>(static_cast<std::uint64_t>(n - clo) * (hi - lo) / (chi - clo));
      if (mid <= lo) mid = lo + 1;
      if (mid >= hi) mid = hi - 1;
    }
    interpolate = !interpolate;
    const std::uint32_t c = lucy_count(mid);
    if (c >= n) {
      hi = mid;
      chi = c;
    } else {
      lo = mid;
      clo = c;
    }
  }
  *out = hi;
  return PcResult::Ok;
}
}  // namespace lumora::picount
