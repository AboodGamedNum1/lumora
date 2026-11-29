// Multiset permutation ranking (contract in mperm.h). Evidence label: unit tests only (see docs/mperm.md for what was run).
// Pure integer, no allocation, no recursion, no global or static state, no tables: only per-call local arrays of at most 20 digits and 8 counts.
// Method: the multinomial M is a product of binomials C(n_rem, c_s) each built by an exact multiply/divide ladder. Rank and unrank walk the n positions;
// at a position with n_rem letters left, m_rem words and rem[s] copies of letter s, exactly m_rem * rem[s] / n_rem words start with letter s (the division is exact).
// next is the rightmost-ascent / smallest-larger / reverse-suffix step on the digit array.
#include "mperm.h"
namespace lumora::mperm {
namespace {
// Reads counts[0..k-1] into c[] and the total into n. Returns Ok or BadArgument. counts is not read when k is 0 or above kMaxK.
MpResult read_counts(const std::uint32_t* counts, std::uint32_t k, std::uint32_t* c, std::uint32_t* n) {
    if (k == 0u || k > kMaxK) {
        return MpResult::BadArgument;
    }
    std::uint32_t total = 0u;
    for (std::uint32_t s = 0u; s < k; ++s) {
        const std::uint32_t v = counts[s];
        if (v > kMaxN) {
            return MpResult::BadArgument;
        }
        total += v;  // at most 8 * 20 + 20 before the check below stops the loop
        if (total > kMaxN) {
            return MpResult::BadArgument;
        }
        c[s] = v;
    }
    *n = total;
    return MpResult::Ok;
}
// C(r, j) for r at most 20, j at most r: every intermediate value r' * (r-j+i) / i is an exact binomial times a factor of at most 20.
std::uint64_t binom(std::uint32_t r, std::uint32_t j) {
    std::uint64_t res = 1u;
    for (std::uint32_t i = 1u; i <= j; ++i) {
        res = res * static_cast<std::uint64_t>(r - j + i) / static_cast<std::uint64_t>(i);
    }
    return res;
}
std::uint64_t multinomial(const std::uint32_t* c, std::uint32_t k, std::uint32_t n) {
    std::uint64_t m = 1u;
    std::uint32_t left = n;
    for (std::uint32_t s = 0u; s < k; ++s) {
        m *= binom(left, c[s]);
        left -= c[s];
    }
    return m;
}
// Fills d[0..n-1] (first letter first) from a mask and checks validity: no bit at 3n or above, letters below k, letter s exactly c[s] times.
bool read_word(std::uint64_t mask, const std::uint32_t* c, std::uint32_t k, std::uint32_t n, std::uint32_t* d) {
    if ((mask >> (3u * n)) != 0u) {
        return false;
    }
    std::uint32_t used[kMaxK] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    for (std::uint32_t i = 0u; i < n; ++i) {
        const std::uint32_t letter = static_cast<std::uint32_t>((mask >> (3u * (n - 1u - i))) & 7u);
        if (letter >= k) {
            return false;
        }
        d[i] = letter;
        ++used[letter];
    }
    for (std::uint32_t s = 0u; s < k; ++s) {
        if (used[s] != c[s]) {
            return false;
        }
    }
    return true;
}
}  // namespace

MpResult mperm_count(const std::uint32_t* counts, std::uint32_t k, std::uint64_t* out) {
    if (counts == nullptr || out == nullptr) {
        return MpResult::NullArgument;
    }
    std::uint32_t c[kMaxK];
    std::uint32_t n = 0u;
    const MpResult r = read_counts(counts, k, c, &n);
    if (r != MpResult::Ok) {
        return r;
    }
    *out = multinomial(c, k, n);
    return MpResult::Ok;
}

MpResult mperm_rank(std::uint64_t mask, const std::uint32_t* counts, std::uint32_t k, std::uint64_t* out) {
    if (counts == nullptr || out == nullptr) {
        return MpResult::NullArgument;
    }
    std::uint32_t c[kMaxK];
    std::uint32_t n = 0u;
    const MpResult r = read_counts(counts, k, c, &n);
    if (r != MpResult::Ok) {
        return r;
    }
    std::uint32_t d[kMaxN];
    if (!read_word(mask, c, k, n, d)) {
        return MpResult::BadMask;
    }
    std::uint64_t m_rem = multinomial(c, k, n);
    std::uint32_t n_rem = n;
    std::uint64_t rank = 0u;
    for (std::uint32_t i = 0u; i < n; ++i) {
        std::uint32_t smaller = 0u;
        for (std::uint32_t s = 0u; s < d[i]; ++s) {
            smaller += c[s];
        }
        rank += m_rem * static_cast<std::uint64_t>(smaller) / static_cast<std::uint64_t>(n_rem);
        m_rem = m_rem * static_cast<std::uint64_t>(c[d[i]]) / static_cast<std::uint64_t>(n_rem);
        --c[d[i]];
        --n_rem;
    }
    *out = rank;
    return MpResult::Ok;
}

MpResult mperm_unrank(const std::uint32_t* counts, std::uint32_t k, std::uint64_t rank, std::uint64_t* out) {
    if (counts == nullptr || out == nullptr) {
        return MpResult::NullArgument;
    }
    std::uint32_t c[kMaxK];
    std::uint32_t n = 0u;
    const MpResult r = read_counts(counts, k, c, &n);
    if (r != MpResult::Ok) {
        return r;
    }
    std::uint64_t m_rem = multinomial(c, k, n);
    if (rank >= m_rem) {
        return MpResult::RankTooLarge;
    }
    std::uint32_t n_rem = n;
    std::uint64_t mask = 0u;
    for (std::uint32_t i = 0u; i < n; ++i) {
        std::uint32_t s = 0u;
        std::uint64_t w = 0u;
        for (; s < k; ++s) {
            w = m_rem * static_cast<std::uint64_t>(c[s]) / static_cast<std::uint64_t>(n_rem);
            if (rank < w) {
                break;
            }
            rank -= w;
        }
        mask = (mask << 3u) | static_cast<std::uint64_t>(s);
        m_rem = w;
        --c[s];
        --n_rem;
    }
    *out = mask;
    return MpResult::Ok;
}

MpResult mperm_next(std::uint64_t mask, const std::uint32_t* counts, std::uint32_t k, std::uint64_t* out) {
    if (counts == nullptr || out == nullptr) {
        return MpResult::NullArgument;
    }
    std::uint32_t c[kMaxK];
    std::uint32_t n = 0u;
    const MpResult r = read_counts(counts, k, c, &n);
    if (r != MpResult::Ok) {
        return r;
    }
    std::uint32_t d[kMaxN];
    if (!read_word(mask, c, k, n, d)) {
        return MpResult::BadMask;
    }
    // Pivot: the rightmost position p with d[p] < d[p + 1]. The suffix after it is non-increasing.
    std::uint32_t p = n;  // p == n means no pivot found yet; the loop stops at the first ascent from the right
    while (p >= 2u) {
        if (d[p - 2u] < d[p - 1u]) {
            break;
        }
        --p;
    }
    if (p < 2u) {
        return MpResult::NoNext;
    }
    const std::uint32_t piv = p - 2u;
    std::uint32_t j = n - 1u;
    while (d[j] <= d[piv]) {
        --j;
    }
    const std::uint32_t t = d[piv];
    d[piv] = d[j];
    d[j] = t;
    std::uint32_t lo = piv + 1u;
    std::uint32_t hi = n - 1u;
    while (lo < hi) {
        const std::uint32_t u = d[lo];
        d[lo] = d[hi];
        d[hi] = u;
        ++lo;
        --hi;
    }
    std::uint64_t m = 0u;
    for (std::uint32_t i = 0u; i < n; ++i) {
        m = (m << 3u) | static_cast<std::uint64_t>(d[i]);
    }
    *out = m;
    return MpResult::Ok;
}
}  // namespace lumora::mperm
