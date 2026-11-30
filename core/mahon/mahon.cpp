// Mahonian permutation ranking (contract in mahon.h).
//
// Method: a per-call table T[m][c] = M(m, c) for 0 <= m <= n and 0 <= c <= k,
// filled by the recurrence M(m, c) = sum_{j=0..min(m-1,c)} M(m-1, c-j) with
// prefix sums over the previous row (O(1) per cell). Ranking walks the
// positions left to right: placing value v at position i creates as many new
// inversions as there are still-unused values below v, and the completions of
// each skipped candidate are counted with the table. Unranking is the inverse
// walk. mahon_next ranks, adds one and unranks. Everything is a per-call
// local array; the table is 17 * 121 u64 = 16496 bytes at most.
#include "mahon.h"

namespace lumora::mahon {
namespace {

constexpr std::uint32_t kCols = kMaxK + 1u;  // 121

struct Table {
    std::uint64_t t[kMaxN + 1u][kCols];
};

// Fill rows 0..n, columns 0..k of T with the Mahonian numbers.
void build_table(Table& T, std::uint32_t n, std::uint32_t k) {
    for (std::uint32_t c = 0; c <= k; ++c) {
        T.t[0][c] = (c == 0u) ? 1u : 0u;
    }
    std::uint64_t prefix[kCols];
    for (std::uint32_t m = 1; m <= n; ++m) {
        std::uint64_t run = 0;
        for (std::uint32_t c = 0; c <= k; ++c) {
            run += T.t[m - 1u][c];
            prefix[c] = run;
        }
        for (std::uint32_t c = 0; c <= k; ++c) {
            // sum_{j=0..min(m-1,c)} T[m-1][c-j] = P[c] - P[c-m] when c >= m.
            T.t[m][c] = prefix[c] - ((c >= m) ? prefix[c - m] : 0u);
        }
    }
}

// Valid: the n bytes are a permutation of 0..n-1 with exactly k inversions.
// n = 0 is valid only for k = 0.
bool valid_perm(const std::uint8_t* perm, std::uint32_t n, std::uint32_t k) {
    bool used[kMaxN] = {};
    for (std::uint32_t i = 0; i < n; ++i) {
        if (perm[i] >= n || used[perm[i]]) {
            return false;
        }
        used[perm[i]] = true;
    }
    std::uint32_t inv = 0;
    for (std::uint32_t i = 0; i < n; ++i) {
        for (std::uint32_t j = i + 1u; j < n; ++j) {
            if (perm[i] > perm[j]) {
                ++inv;
            }
        }
    }
    return inv == k;
}

// Rank of a valid permutation, table built for (n, k).
std::uint64_t rank_of(const Table& T, const std::uint8_t* perm, std::uint32_t n, std::uint32_t k) {
    bool used[kMaxN] = {};
    std::uint64_t rank = 0;
    std::uint32_t inv = 0;  // inversions contributed by positions before i
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t rem = n - 1u - i;  // positions after i
        std::uint32_t below = 0;               // unused values below the current v
        for (std::uint32_t v = 0; v < perm[i]; ++v) {
            if (used[v]) {
                continue;
            }
            if (inv + below <= k) {
                rank += T.t[rem][k - inv - below];
            }
            ++below;
        }
        inv += below;  // unused values strictly below perm[i]
        used[perm[i]] = true;
    }
    return rank;
}

// The permutation of the given rank, written to buf (n bytes). Caller checked
// rank < T[n][k].
void unrank_into(const Table& T, std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint8_t* buf) {
    bool used[kMaxN] = {};
    std::uint32_t rem_k = k;
    for (std::uint32_t i = 0; i < n; ++i) {
        const std::uint32_t rem = n - 1u - i;
        std::uint32_t below = 0;  // unused values strictly below v
        for (std::uint32_t v = 0; v < n; ++v) {
            if (used[v]) {
                continue;
            }
            const std::uint64_t cnt = (rem_k >= below) ? T.t[rem][rem_k - below] : 0u;
            if (rank < cnt) {
                buf[i] = static_cast<std::uint8_t>(v);
                used[v] = true;
                rem_k -= below;
                break;
            }
            rank -= cnt;
            ++below;
        }
    }
}

bool bad_args(std::uint32_t n, std::uint32_t k) {
    return n > kMaxN || k > kMaxK;
}

}  // namespace

MhResult mahon_count(std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
    if (out == nullptr) {
        return MhResult::NullArgument;
    }
    if (bad_args(n, k)) {
        return MhResult::BadArgument;
    }
    Table T;
    build_table(T, n, k);
    *out = T.t[n][k];
    return MhResult::Ok;
}

MhResult mahon_rank(const std::uint8_t* perm, std::uint32_t n, std::uint32_t k, std::uint64_t* out) {
    if (perm == nullptr || out == nullptr) {
        return MhResult::NullArgument;
    }
    if (bad_args(n, k)) {
        return MhResult::BadArgument;
    }
    if (!valid_perm(perm, n, k)) {
        return MhResult::BadPerm;
    }
    Table T;
    build_table(T, n, k);
    *out = rank_of(T, perm, n, k);
    return MhResult::Ok;
}

MhResult mahon_unrank(std::uint32_t n, std::uint32_t k, std::uint64_t rank, std::uint8_t* perm) {
    if (perm == nullptr) {
        return MhResult::NullArgument;
    }
    if (bad_args(n, k)) {
        return MhResult::BadArgument;
    }
    Table T;
    build_table(T, n, k);
    if (rank >= T.t[n][k]) {
        return MhResult::RankTooLarge;
    }
    std::uint8_t buf[kMaxN];
    unrank_into(T, n, k, rank, buf);
    for (std::uint32_t i = 0; i < n; ++i) {
        perm[i] = buf[i];
    }
    return MhResult::Ok;
}

MhResult mahon_next(std::uint8_t* perm, std::uint32_t n, std::uint32_t k) {
    if (perm == nullptr) {
        return MhResult::NullArgument;
    }
    if (bad_args(n, k)) {
        return MhResult::BadArgument;
    }
    if (!valid_perm(perm, n, k)) {
        return MhResult::BadPerm;
    }
    Table T;
    build_table(T, n, k);
    const std::uint64_t rank = rank_of(T, perm, n, k);
    if (rank + 1u >= T.t[n][k]) {
        return MhResult::NoNext;
    }
    std::uint8_t buf[kMaxN];
    unrank_into(T, n, k, rank + 1u, buf);
    for (std::uint32_t i = 0; i < n; ++i) {
        perm[i] = buf[i];
    }
    return MhResult::Ok;
}

}  // namespace lumora::mahon
