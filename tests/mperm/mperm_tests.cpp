// Tests for core/mperm. Evidence label: unit tests only. Expected values come from tools/mperm_ref.py (golden FNV-1a 64 digests, exact counts) and from in-test oracles
// of a different method: a Pascal triangle for the multinomial, a swap-and-reverse next-permutation on a digit array for successors, and a direct multiplicity count for
// mask validity. Nothing here compares an unsigned difference with zero. Extents are described in docs/mperm.md.
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include "mperm.h"

using namespace lumora::mperm;

namespace {
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kSentinel = 0xDEADBEEFDEADBEEFull;
constexpr u64 kFnvOff = 0xCBF29CE484222325ull;
constexpr u64 kFnvPrime = 0x100000001B3ull;
constexpr u64 kTExh = 500u;
constexpr u64 kTLight = 3000u;
constexpr u64 kQ3 = 4000u;
constexpr u32 kChain = 100000u;

struct Fnv {
    u64 h = kFnvOff;
    void put(u64 v) {
        for (u32 i = 0u; i < 8u; ++i) {
            h = (h ^ ((v >> (8u * i)) & 0xFFu)) * kFnvPrime;
        }
    }
};

struct Pascal {
    u64 c[21][21];
    Pascal() {
        for (u32 n = 0u; n < 21u; ++n) {
            for (u32 j = 0u; j < 21u; ++j) {
                c[n][j] = 0u;
            }
            c[n][0] = 1u;
            for (u32 j = 1u; j <= n; ++j) {
                c[n][j] = c[n - 1u][j - 1u] + (j < n ? c[n - 1u][j] : 0u);
            }
        }
    }
    u64 multinomial(const u32* c3, u32 k) const {
        u32 n = 0u;
        for (u32 s = 0u; s < k; ++s) {
            n += c3[s];
        }
        u64 m = 1u;
        u32 left = n;
        for (u32 s = 0u; s < k; ++s) {
            m *= c[left][c3[s]];
            left -= c3[s];
        }
        return m;
    }
};

u32 total_of(const u32* c, u32 k) {
    u32 n = 0u;
    for (u32 s = 0u; s < k; ++s) {
        n += c[s];
    }
    return n;
}

// Canonical vector order: lexicographic counts, each 0..20, total at most 20. Start from all zeros.
bool next_vec(u32* c, u32 k) {
    for (u32 ii = k; ii > 0u; --ii) {
        const u32 i = ii - 1u;
        u32 prefix = 0u;
        for (u32 s = 0u; s <= i; ++s) {
            prefix += c[s];
        }
        if (prefix < 20u) {
            ++c[i];
            for (u32 s = i + 1u; s < k; ++s) {
                c[s] = 0u;
            }
            return true;
        }
    }
    return false;
}

template <class F>
void for_each_vector(F f) {
    u64 idx = 0u;
    for (u32 k = 1u; k <= 8u; ++k) {
        u32 c[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
        do {
            f(idx, k, c);
            ++idx;
        } while (next_vec(c, k));
    }
}

void first_word(const u32* c, u32 k, u32* d) {
    u32 p = 0u;
    for (u32 s = 0u; s < k; ++s) {
        for (u32 j = 0u; j < c[s]; ++j) {
            d[p] = s;
            ++p;
        }
    }
}
u64 pack(const u32* d, u32 n) {
    u64 w = 0u;
    for (u32 i = 0u; i < n; ++i) {
        w = (w << 3u) | d[i];
    }
    return w;
}
void unpack(u64 w, u32 n, u32* d) {
    for (u32 i = 0u; i < n; ++i) {
        d[i] = static_cast<u32>((w >> (3u * (n - 1u - i))) & 7u);
    }
}
// Swap-and-reverse next permutation: no counting, no ranking.
bool oracle_next(u32* d, u32 n) {
    u32 p = n;
    while (p >= 2u) {
        if (d[p - 2u] < d[p - 1u]) {
            break;
        }
        --p;
    }
    if (p < 2u) {
        return false;
    }
    const u32 i = p - 2u;
    u32 j = n - 1u;
    while (d[j] <= d[i]) {
        --j;
    }
    std::swap(d[i], d[j]);
    std::reverse(d + i + 1u, d + n);
    return true;
}
u64 lcg(u64 x) { return x * 6364136223846793005ull + 1442695040888963407ull; }
void seeded_ranks(u64 idx, u64 m, u32 count, u64* out) {
    u64 x = 0x9E3779B97F4A7C15ull * (idx + 1u);
    for (u32 i = 0u; i < count; ++i) {
        x = lcg(x);
        out[i] = (x >> 11u) % m;
    }
}
struct Draw {
    u64 s;
    u64 operator()() {
        s = lcg(s);
        return s >> 33u;
    }
};

// One library-versus-oracle check of a rank: unrank gives w, rank gives r back, then up to `steps` successors from the swap-and-reverse oracle must agree
// with mperm_next, mperm_rank (r + i) and mperm_unrank (r + i); at the last word mperm_next is NoNext and leaves the output alone. Returns the number of failures.
u64 check_rank_chain(const u32* c, u32 k, u32 n, u64 m, u64 r, u32 steps, u64* word_out) {
    u64 bad = 0u;
    u64 w = 0u;
    if (mperm_unrank(c, k, r, &w) != MpResult::Ok) {
        return 1u;
    }
    *word_out = w;
    u64 back = kSentinel;
    if (mperm_rank(w, c, k, &back) != MpResult::Ok || back != r) {
        ++bad;
    }
    u32 d[20];
    unpack(w, n, d);
    u64 cur = w;
    u64 pos = r;
    for (u32 i = 0u; i < steps; ++i) {
        const bool has = oracle_next(d, n);
        u64 nx = kSentinel;
        const MpResult res = mperm_next(cur, c, k, &nx);
        if (has) {
            const u64 want = pack(d, n);
            u64 rr = kSentinel;
            u64 uu = kSentinel;
            if (res != MpResult::Ok || nx != want) {
                ++bad;
            }
            ++pos;
            if (pos >= m || mperm_rank(want, c, k, &rr) != MpResult::Ok || rr != pos) {
                ++bad;
            }
            if (mperm_unrank(c, k, pos, &uu) != MpResult::Ok || uu != want) {
                ++bad;
            }
            cur = want;
        } else {
            if (res != MpResult::NoNext || nx != kSentinel || pos + 1u != m) {
                ++bad;
            }
            return bad;
        }
    }
    return bad;
}
}  // namespace

TEST_CASE("mperm header examples and argument checks", "[mperm]") {
    u64 o = kSentinel;
    const u32 a21[] = {2u, 1u};
    const u32 a22[] = {2u, 2u};
    const u32 a111[] = {1u, 1u, 1u};
    const u32 a221[] = {2u, 2u, 1u};
    const u32 a03[] = {0u, 3u};
    const u32 a20[] = {20u};
    const u32 a0[] = {0u};
    const u32 a8[] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    const u32 a2x8[] = {2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u};
    const u32 a5555[] = {5u, 5u, 5u, 5u};
    const u32 a44444[] = {4u, 4u, 4u, 4u, 4u};
    const u32 a3x6[] = {3u, 3u, 3u, 3u, 3u, 3u, 2u};
    const u32 a1010[] = {10u, 10u};
    const u32 a1201[] = {1u, 2u, 0u, 1u};
    CHECK((mperm_count(a21, 2u, &o) == MpResult::Ok));
    CHECK(o == 3u);
    CHECK((mperm_count(a22, 2u, &o) == MpResult::Ok));
    CHECK(o == 6u);
    CHECK((mperm_count(a111, 3u, &o) == MpResult::Ok));
    CHECK(o == 6u);
    CHECK((mperm_count(a221, 3u, &o) == MpResult::Ok));
    CHECK(o == 30u);
    CHECK((mperm_count(a03, 2u, &o) == MpResult::Ok));
    CHECK(o == 1u);
    CHECK((mperm_count(a20, 1u, &o) == MpResult::Ok));
    CHECK(o == 1u);
    CHECK((mperm_count(a0, 1u, &o) == MpResult::Ok));
    CHECK(o == 1u);
    CHECK((mperm_count(a8, 8u, &o) == MpResult::Ok));
    CHECK(o == 40320u);
    CHECK((mperm_count(a2x8, 8u, &o) == MpResult::Ok));
    CHECK(o == 81729648000ull);
    CHECK((mperm_count(a5555, 4u, &o) == MpResult::Ok));
    CHECK(o == 11732745024ull);
    CHECK((mperm_count(a44444, 5u, &o) == MpResult::Ok));
    CHECK(o == 305540235000ull);
    CHECK((mperm_count(a3x6, 7u, &o) == MpResult::Ok));
    CHECK(o == 26072766720000ull);
    CHECK((mperm_count(a1010, 2u, &o) == MpResult::Ok));
    CHECK(o == 184756u);
    const u32 mx[] = {2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u};
    CHECK((mperm_count(mx, 8u, &o) == MpResult::Ok));
    CHECK(o == 117327450240000ull);

    // rank / unrank / next examples
    const u64 r21[] = {1u, 8u, 64u};
    for (u32 i = 0u; i < 3u; ++i) {
        u64 rk = kSentinel;
        CHECK((mperm_rank(r21[i], a21, 2u, &rk) == MpResult::Ok));
        CHECK(rk == i);
        u64 un = kSentinel;
        CHECK((mperm_unrank(a21, 2u, i, &un) == MpResult::Ok));
        CHECK(un == r21[i]);
    }
    const u64 r22[] = {9u, 65u, 72u, 513u, 520u, 576u};
    for (u32 i = 0u; i < 6u; ++i) {
        u64 rk = kSentinel;
        CHECK((mperm_rank(r22[i], a22, 2u, &rk) == MpResult::Ok));
        CHECK(rk == i);
        u64 nx = kSentinel;
        if (i < 5u) {
            CHECK((mperm_next(r22[i], a22, 2u, &nx) == MpResult::Ok));
            CHECK(nx == r22[i + 1u]);
        } else {
            CHECK((mperm_next(r22[i], a22, 2u, &nx) == MpResult::NoNext));
            CHECK(nx == kSentinel);
        }
    }
    const u64 r1201[] = {75u, 89u, 201u, 523u, 537u, 579u, 600u, 705u, 712u, 1545u, 1601u, 1608u};
    for (u32 i = 0u; i < 12u; ++i) {
        u64 rk = kSentinel;
        CHECK((mperm_rank(r1201[i], a1201, 4u, &rk) == MpResult::Ok));
        CHECK(rk == i);
        u64 un = kSentinel;
        CHECK((mperm_unrank(a1201, 4u, i, &un) == MpResult::Ok));
        CHECK(un == r1201[i]);
    }
    u64 q = kSentinel;
    CHECK((mperm_unrank(a1201, 4u, 5u, &q) == MpResult::Ok));
    CHECK(q == 0x243u);
    CHECK((mperm_unrank(a03, 2u, 0u, &q) == MpResult::Ok));
    CHECK(q == 0x49u);
    CHECK((mperm_unrank(a22, 2u, 3u, &q) == MpResult::Ok));
    CHECK(q == 0x201u);
    CHECK((mperm_unrank(a5555, 4u, 123456u, &q) == MpResult::Ok));
    CHECK(q == 0x526C944B49Bull);
    CHECK((mperm_unrank(a2x8, 8u, 1000000000ull, &q) == MpResult::Ok));
    CHECK(q == 0x55BC6D237CAull);
    CHECK((mperm_unrank(a3x6, 7u, 1000000000000ull, &q) == MpResult::Ok));
    CHECK(q == 0x73B6C0B3441913ull);
    CHECK((mperm_unrank(a44444, 5u, 5000000000ull, &q) == MpResult::Ok));
    CHECK(q == 0x142D14C888431Bull);
    CHECK((mperm_unrank(a1010, 2u, 100000u, &q) == MpResult::Ok));
    CHECK(q == 0x200209201041041ull);
    CHECK((mperm_unrank(a1010, 2u, 0u, &q) == MpResult::Ok));
    CHECK(q == 0x9249249u);
    CHECK((mperm_unrank(a1010, 2u, 184755u, &q) == MpResult::Ok));
    CHECK(q == 0x249249240000000ull);
    CHECK((mperm_unrank(a8, 8u, 0u, &q) == MpResult::Ok));
    CHECK(q == 0x53977u);
    CHECK((mperm_unrank(a8, 8u, 40319u, &q) == MpResult::Ok));
    CHECK(q == 0xFAC688u);
    u64 rk = kSentinel;
    CHECK((mperm_rank(0x5397Eull, a8, 8u, &rk) == MpResult::Ok));
    CHECK(rk == 1u);
    CHECK((mperm_rank(0xFAC688ull, a8, 8u, &rk) == MpResult::Ok));
    CHECK(rk == 40319u);
    CHECK((mperm_rank(66u, a111, 3u, &rk) == MpResult::Ok));
    CHECK(rk == 2u);
    CHECK((mperm_rank(0u, a0, 1u, &rk) == MpResult::Ok));
    CHECK(rk == 0u);
    const u32 a00[] = {0u, 0u};
    CHECK((mperm_rank(0u, a00, 2u, &rk) == MpResult::Ok));
    CHECK(rk == 0u);
    u64 nx = kSentinel;
    CHECK((mperm_next(0x53977ull, a8, 8u, &nx) == MpResult::Ok));
    CHECK(nx == 0x5397Eull);
    CHECK((mperm_next(0xFAC681ull, a8, 8u, &nx) == MpResult::Ok));
    CHECK(nx == 0xFAC688ull);
    CHECK((mperm_next(0x73B6C0B3441913ull, a3x6, 7u, &nx) == MpResult::Ok));
    CHECK(nx == 0x73B6C0B344191Aull);
    CHECK((mperm_next(0x249249208000000ull, a1010, 2u, &nx) == MpResult::Ok));
    CHECK(nx == 0x249249240000000ull);
    nx = kSentinel;
    CHECK((mperm_next(0xFAC688ull, a8, 8u, &nx) == MpResult::NoNext));
    CHECK((mperm_next(0x249249240000000ull, a1010, 2u, &nx) == MpResult::NoNext));
    CHECK((mperm_next(0u, a0, 1u, &nx) == MpResult::NoNext));
    CHECK(nx == kSentinel);
    // BadMask examples for {2, 2}
    const u64 badm[] = {585u, 0u, 1025u, 4096u};
    for (u32 i = 0u; i < 4u; ++i) {
        rk = kSentinel;
        nx = kSentinel;
        CHECK((mperm_rank(badm[i], a22, 2u, &rk) == MpResult::BadMask));
        CHECK((mperm_next(badm[i], a22, 2u, &nx) == MpResult::BadMask));
        CHECK(rk == kSentinel);
        CHECK(nx == kSentinel);
    }
    // RankTooLarge
    q = kSentinel;
    CHECK((mperm_unrank(a22, 2u, 6u, &q) == MpResult::RankTooLarge));
    CHECK((mperm_unrank(a0, 1u, 1u, &q) == MpResult::RankTooLarge));
    CHECK((mperm_unrank(a0, 1u, 0u, &q) == MpResult::Ok));
    CHECK(q == 0u);
    CHECK((mperm_unrank(a22, 2u, ~0ull, &q) == MpResult::RankTooLarge));
    CHECK((mperm_unrank(a22, 2u, 1ull << 63u, &q) == MpResult::RankTooLarge));
    // zero-count labels keep their numeric value: {1, 0, 2} uses letters 0 and 2
    const u32 z102[] = {1u, 0u, 2u};
    const u64 zw[] = {18u, 130u, 144u};
    for (u32 i = 0u; i < 3u; ++i) {
        CHECK((mperm_rank(zw[i], z102, 3u, &rk) == MpResult::Ok));
        CHECK(rk == i);
        CHECK((mperm_unrank(z102, 3u, i, &q) == MpResult::Ok));
        CHECK(q == zw[i]);
    }
    rk = kSentinel;
    CHECK((mperm_rank(0x49u, z102, 3u, &rk) == MpResult::BadMask));
    CHECK((mperm_rank(0x1Bu, z102, 3u, &rk) == MpResult::BadMask));
    CHECK(rk == kSentinel);
    // mask 0 is valid exactly for {n, 0, ..., 0} with n at most 20 and otherwise BadMask; n = 0 has only mask 0
    const u32 n7[] = {7u, 0u, 0u};
    CHECK((mperm_rank(0u, n7, 3u, &rk) == MpResult::Ok));
    CHECK(rk == 0u);
    CHECK((mperm_next(0u, n7, 3u, &nx) == MpResult::NoNext));
    const u32 n07[] = {0u, 7u};
    CHECK((mperm_rank(0u, n07, 2u, &rk) == MpResult::BadMask));
    CHECK((mperm_rank(1u, a0, 1u, &rk) == MpResult::BadMask));
    CHECK((mperm_next(1ull << 63u, a0, 1u, &nx) == MpResult::BadMask));
    // BadArgument cases of the header, all four functions
    const u32 b1110[] = {11u, 10u};
    const u32 b21[] = {21u};
    const u32 bmax[] = {4294967295u, 1u};
    const u32 bwrap1[] = {2147483648u, 2147483648u};
    const u32 bwrap2[] = {4294967295u, 4294967295u};
    const u32* const bad_counts[] = {b1110, b21, bmax, bwrap1, bwrap2};
    const u32 bad_k[] = {2u, 1u, 2u, 2u, 2u};
    for (u32 i = 0u; i < 5u; ++i) {
        o = kSentinel;
        CHECK((mperm_count(bad_counts[i], bad_k[i], &o) == MpResult::BadArgument));
        CHECK((mperm_rank(0u, bad_counts[i], bad_k[i], &o) == MpResult::BadArgument));
        CHECK((mperm_unrank(bad_counts[i], bad_k[i], 0u, &o) == MpResult::BadArgument));
        CHECK((mperm_next(0u, bad_counts[i], bad_k[i], &o) == MpResult::BadArgument));
        CHECK(o == kSentinel);
    }
    // k = 0, k = 9 and k = 4294967295 reject without reading counts (a one-element array: an out-of-range read would be caught by the sanitizers)
    const u32 one[1] = {1u};
    const u32 ks[] = {0u, 9u, 4294967295u, 255u};
    for (u32 i = 0u; i < 4u; ++i) {
        o = kSentinel;
        CHECK((mperm_count(one, ks[i], &o) == MpResult::BadArgument));
        CHECK((mperm_rank(0u, one, ks[i], &o) == MpResult::BadArgument));
        CHECK((mperm_unrank(one, ks[i], 0u, &o) == MpResult::BadArgument));
        CHECK((mperm_next(0u, one, ks[i], &o) == MpResult::BadArgument));
        CHECK(o == kSentinel);
    }
    // k = 9 with nine valid-looking counts (a total of 9) is still BadArgument, and a bad k never reads counts: the pointer below is non-null and unreadable
    const u32 nine[9] = {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u};
    const u32* const bogus = reinterpret_cast<const u32*>(static_cast<std::uintptr_t>(0x1000u));
    const u32* const arrs[2] = {nine, bogus};
    const u32 bad_ks[4] = {9u, 0u, 10u, 4294967295u};
    for (u32 ai = 0u; ai < 2u; ++ai) {
        for (u32 ki = 0u; ki < 4u; ++ki) {
            if (ai == 0u && ki == 1u) {
                continue;
            }
            o = kSentinel;
            CHECK((mperm_count(arrs[ai], bad_ks[ki], &o) == MpResult::BadArgument));
            CHECK((mperm_rank(0u, arrs[ai], bad_ks[ki], &o) == MpResult::BadArgument));
            CHECK((mperm_rank(1ull << 63u, arrs[ai], bad_ks[ki], &o) == MpResult::BadArgument));
            CHECK((mperm_unrank(arrs[ai], bad_ks[ki], 0u, &o) == MpResult::BadArgument));
            CHECK((mperm_unrank(arrs[ai], bad_ks[ki], ~0ull, &o) == MpResult::BadArgument));
            CHECK((mperm_next(0u, arrs[ai], bad_ks[ki], &o) == MpResult::BadArgument));
            CHECK((mperm_next(1ull << 62u, arrs[ai], bad_ks[ki], &o) == MpResult::BadArgument));
            CHECK(o == kSentinel);
        }
    }
    // bits 60 to 63 on top of counts that are themselves bad: BadArgument comes first
    CHECK((mperm_rank(0xF000000000000000ull, b21, 1u, &o) == MpResult::BadArgument));
    CHECK((mperm_next(0xF000000000000000ull, b1110, 2u, &o) == MpResult::BadArgument));
    CHECK(o == kSentinel);
    // a null counts pointer or null output wins over a bad k, for every function
    CHECK((mperm_rank(0u, nullptr, 9u, &o) == MpResult::NullArgument));
    CHECK((mperm_rank(0u, nullptr, 0u, &o) == MpResult::NullArgument));
    CHECK((mperm_unrank(nullptr, 0u, 0u, &o) == MpResult::NullArgument));
    CHECK((mperm_next(0u, nullptr, 9u, &o) == MpResult::NullArgument));
    CHECK((mperm_next(0u, nullptr, 0u, &o) == MpResult::NullArgument));
    CHECK((mperm_rank(0u, nine, 9u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_unrank(nine, 0u, 0u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_next(0u, nine, 9u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_count(bogus, 9u, nullptr) == MpResult::NullArgument));
    CHECK(o == kSentinel);
    // output untouched after RankTooLarge
    o = kSentinel;
    CHECK((mperm_unrank(a22, 2u, 6u, &o) == MpResult::RankTooLarge));
    CHECK(o == kSentinel);
    CHECK((mperm_unrank(a0, 1u, 1u, &o) == MpResult::RankTooLarge));
    CHECK(o == kSentinel);
    CHECK((mperm_unrank(a1010, 2u, 184756u, &o) == MpResult::RankTooLarge));
    CHECK(o == kSentinel);
    // a count of 21 at each index of k = 8, and every split of a total of 21 as a + b with both at most 20
    u64 splits_bad = 0u;
    for (u32 idx = 0u; idx < 8u; ++idx) {
        u32 c[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
        c[idx] = 21u;
        o = kSentinel;
        if (mperm_count(c, 8u, &o) != MpResult::BadArgument || o != kSentinel) {
            ++splits_bad;
        }
        if (mperm_rank(0u, c, 8u, &o) != MpResult::BadArgument || mperm_unrank(c, 8u, 0u, &o) != MpResult::BadArgument || mperm_next(0u, c, 8u, &o) != MpResult::BadArgument) {
            ++splits_bad;
        }
    }
    for (u32 a = 1u; a <= 20u; ++a) {
        const u32 c[2] = {a, 21u - a};
        o = kSentinel;
        if (mperm_count(c, 2u, &o) != MpResult::BadArgument || o != kSentinel) {
            ++splits_bad;
        }
    }
    CHECK(splits_bad == 0u);
    // check order: null first (even with k = 0 or 9), then k, then counts, then mask, then rank, then NoNext
    CHECK((mperm_count(nullptr, 2u, &o) == MpResult::NullArgument));
    CHECK((mperm_count(nullptr, 0u, &o) == MpResult::NullArgument));
    CHECK((mperm_count(nullptr, 9u, &o) == MpResult::NullArgument));
    CHECK((mperm_count(a21, 0u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_count(a21, 9u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_count(b21, 1u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_rank(0u, nullptr, 0u, &o) == MpResult::NullArgument));
    CHECK((mperm_rank(0u, a22, 2u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_rank(4096u, a22, 2u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_unrank(nullptr, 9u, 0u, &o) == MpResult::NullArgument));
    CHECK((mperm_unrank(a22, 2u, 99u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_next(5u, nullptr, 3u, &o) == MpResult::NullArgument));
    CHECK((mperm_next(5u, a22, 2u, nullptr) == MpResult::NullArgument));
    CHECK((mperm_rank(4096u, b21, 1u, &o) == MpResult::BadArgument));
    CHECK((mperm_next(4096u, b1110, 2u, &o) == MpResult::BadArgument));
    CHECK((mperm_unrank(b21, 1u, ~0ull, &o) == MpResult::BadArgument));
    CHECK((mperm_rank(4096u, a22, 2u, &o) == MpResult::BadMask));
    CHECK((mperm_next(4096u, a22, 2u, &o) == MpResult::BadMask));
    CHECK(o == kSentinel);
}

TEST_CASE("mperm E1 count over every vector", "[mperm]") {
    const Pascal pas;
    Fnv h;
    u64 nv = 0u;
    u64 bad = 0u;
    u64 maxm = 0u;
    for_each_vector([&](u64, u32 k, const u32* c) {
        u64 out = kSentinel;
        const u64 want = pas.multinomial(c, k);
        if (mperm_count(c, k, &out) != MpResult::Ok || out != want) {
            ++bad;
        }
        if (want > maxm) {
            maxm = want;
        }
        h.put(want);
        ++nv;
    });
    CHECK(nv == 4292144u);
    CHECK(bad == 0u);
    CHECK(maxm == 117327450240000ull);
    CHECK(h.h == 0x415ECBA1A94FC94Eull);
}

TEST_CASE("mperm E2 exhaustive: every vector with M at most 500", "[mperm]") {
    const Pascal pas;
    Fnv h;
    u64 nv = 0u;
    u64 nw = 0u;
    u64 bad = 0u;
    for_each_vector([&](u64, u32 k, const u32* c) {
        const u64 m = pas.multinomial(c, k);
        if (m > kTExh) {
            return;
        }
        ++nv;
        h.put(m);
        const u32 n = total_of(c, k);
        u32 d[20];
        first_word(c, k, d);
        u64 r = 0u;
        for (;;) {
            const u64 w = pack(d, n);
            h.put(w);
            u64 rr = kSentinel;
            u64 uu = kSentinel;
            if (mperm_rank(w, c, k, &rr) != MpResult::Ok || rr != r) {
                ++bad;
            }
            if (mperm_unrank(c, k, r, &uu) != MpResult::Ok || uu != w) {
                ++bad;
            }
            const bool has = oracle_next(d, n);
            u64 nx = kSentinel;
            const MpResult res = mperm_next(w, c, k, &nx);
            if (has) {
                if (res != MpResult::Ok || nx != pack(d, n)) {
                    ++bad;
                }
            } else if (res != MpResult::NoNext || nx != kSentinel) {
                ++bad;
            }
            ++r;
            if (!has) {
                break;
            }
        }
        if (r != m) {
            ++bad;
        }
        nw += r;
    });
    CHECK(nv == 27608u);
    CHECK(nw == 4777808u);
    CHECK(bad == 0u);
    CHECK(h.h == 0x0601D81EF3540155ull);
}

TEST_CASE("mperm E2 light: vectors with M from 501 to 3000", "[mperm]") {
    const Pascal pas;
    Fnv h;
    u64 nv = 0u;
    u64 bad = 0u;
    for_each_vector([&](u64 idx, u32 k, const u32* c) {
        const u64 m = pas.multinomial(c, k);
        if (m <= kTExh || m > kTLight) {
            return;
        }
        ++nv;
        h.put(idx);
        h.put(m);
        const u32 n = total_of(c, k);
        u64 ranks[8] = {0u, 1u, m - 2u, m - 1u, 0u, 0u, 0u, 0u};
        seeded_ranks(idx, m, 4u, ranks + 4);
        for (u32 i = 0u; i < 8u; ++i) {
            u64 w = 0u;
            bad += check_rank_chain(c, k, n, m, ranks[i], 20u, &w);
            h.put(ranks[i]);
            h.put(w);
        }
    });
    CHECK(nv == 32466u);
    CHECK(bad == 0u);
    CHECK(h.h == 0x163B08A67BE366C1ull);
}

namespace {
void run_e3(u32 part, u64 want_digest) {
    const Pascal pas;
    u64 groups[9][21];
    for (u32 a = 0u; a < 9u; ++a) {
        for (u32 b = 0u; b < 21u; ++b) {
            groups[a][b] = 0u;
        }
    }
    for_each_vector([&](u64, u32 k, const u32* c) {
        if (pas.multinomial(c, k) > kTLight) {
            ++groups[k][total_of(c, k)];
        }
    });
    u64 seen[9][21];
    u64 per[9][21];
    for (u32 a = 0u; a < 9u; ++a) {
        for (u32 b = 0u; b < 21u; ++b) {
            seen[a][b] = 0u;
            per[a][b] = 0u;
        }
    }
    const u32 forced[6][8] = {{10u, 10u, 0u, 0u, 0u, 0u, 0u, 0u},   {3u, 3u, 3u, 3u, 3u, 3u, 2u, 0u}, {4u, 4u, 4u, 4u, 4u, 0u, 0u, 0u},
                              {2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u},     {5u, 5u, 5u, 5u, 0u, 0u, 0u, 0u}, {2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u}};
    const u32 forced_k[6] = {2u, 7u, 5u, 8u, 4u, 8u};
    Fnv h;
    u64 nsel = 0u;
    u64 bad = 0u;
    u64 forced_seen = 0u;
    u64 part_vectors = 0u;
    for_each_vector([&](u64 idx, u32 k, const u32* c) {
        const u64 m = pas.multinomial(c, k);
        if (m <= kTLight) {
            return;
        }
        const u32 n = total_of(c, k);
        const u64 j = seen[k][n];
        ++seen[k][n];
        u64 stride = groups[k][n] / kQ3;
        if (stride < 1u) {
            stride = 1u;
        }
        bool pick = (j % stride) == 0u;
        for (u32 f = 0u; f < 6u; ++f) {
            if (forced_k[f] == k) {
                u32 same = 0u;
                for (u32 s = 0u; s < k; ++s) {
                    if (forced[f][s] == c[s]) {
                        ++same;
                    }
                }
                if (same == k) {
                    ++forced_seen;
                    pick = true;
                }
            }
        }
        if (!pick) {
            return;
        }
        const u64 mine = nsel % 3u;
        ++nsel;
        ++per[k][n];
        if (mine != part) {
            return;
        }
        ++part_vectors;
        h.put(idx);
        h.put(m);
        u64 ranks[16] = {0u, 1u, 2u, m - 3u, m - 2u, m - 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
        seeded_ranks(idx, m, 10u, ranks + 6);
        for (u32 i = 0u; i < 16u; ++i) {
            u64 w = 0u;
            bad += check_rank_chain(c, k, n, m, ranks[i], 50u, &w);
            h.put(ranks[i]);
            h.put(w);
        }
    });
    u64 min_per = ~0ull;
    u64 pairs = 0u;
    for (u32 a = 1u; a < 9u; ++a) {
        for (u32 b = 0u; b < 21u; ++b) {
            if (per[a][b] > 0u) {
                ++pairs;
                if (per[a][b] < min_per) {
                    min_per = per[a][b];
                }
            }
        }
    }
    CHECK(forced_seen == 6u);
    CHECK(nsel == 204177u);
    CHECK(pairs == 84u);
    CHECK(min_per == 1u);
    CHECK(bad == 0u);
    CHECK(part_vectors == 68059u);
    CHECK(h.h == want_digest);
}

}  // namespace

TEST_CASE("mperm E3 large M, part 1 of 3: 16 ranks and 50 successors per vector", "[mperm]") { run_e3(0u, 0x71A7B9DDBC16AAB1ull); }
TEST_CASE("mperm E3 large M, part 2 of 3: 16 ranks and 50 successors per vector", "[mperm]") { run_e3(1u, 0x5BD32A250E24AC8Bull); }
TEST_CASE("mperm E3 large M, part 3 of 3: 16 ranks and 50 successors per vector", "[mperm]") { run_e3(2u, 0x1D9FAF1ADA554B08ull); }

TEST_CASE("mperm E4 chains of 100000 next steps", "[mperm]") {
    const Pascal pas;
    const u32 vec[6][8] = {{10u, 10u, 0u, 0u, 0u, 0u, 0u, 0u},   {3u, 3u, 3u, 3u, 3u, 3u, 2u, 0u}, {4u, 4u, 4u, 4u, 4u, 0u, 0u, 0u},
                           {2u, 2u, 2u, 2u, 2u, 2u, 2u, 2u},     {5u, 5u, 5u, 5u, 0u, 0u, 0u, 0u}, {2u, 2u, 2u, 2u, 3u, 3u, 3u, 3u}};
    const u32 vk[6] = {2u, 7u, 5u, 8u, 4u, 8u};
    Fnv h;
    u64 bad = 0u;
    u64 chains = 0u;
    for (u32 ci = 0u; ci < 6u; ++ci) {
        const u32* c = vec[ci];
        const u32 k = vk[ci];
        const u32 n = total_of(c, k);
        const u64 m = pas.multinomial(c, k);
        const u64 x = lcg(0xC0FFEEull + ci);
        const u64 starts[3] = {0u, (x >> 11u) % (m - kChain), m - 1u - kChain};
        for (u32 si = 0u; si < 3u; ++si) {
            u64 w = 0u;
            if (mperm_unrank(c, k, starts[si], &w) != MpResult::Ok) {
                ++bad;
                continue;
            }
            h.put(starts[si]);
            u32 d[20];
            unpack(w, n, d);
            for (u32 i = 0u; i <= kChain; ++i) {
                h.put(w);
                u64 rr = kSentinel;
                u64 uu = kSentinel;
                if (mperm_rank(w, c, k, &rr) != MpResult::Ok || rr != starts[si] + i) {
                    ++bad;
                }
                if (mperm_unrank(c, k, starts[si] + i, &uu) != MpResult::Ok || uu != w) {
                    ++bad;
                }
                if (i < kChain) {
                    if (!oracle_next(d, n)) {
                        ++bad;
                        break;
                    }
                    u64 nx = kSentinel;
                    if (mperm_next(w, c, k, &nx) != MpResult::Ok || nx != pack(d, n)) {
                        ++bad;
                    }
                    w = pack(d, n);
                }
            }
            // the chain that ends at M - 1 is at the last word: NoNext, output untouched
            if (starts[si] + kChain == m - 1u) {
                u64 nx = kSentinel;
                if (mperm_next(w, c, k, &nx) != MpResult::NoNext || nx != kSentinel) {
                    ++bad;
                }
            }
            ++chains;
        }
    }
    CHECK(chains == 18u);
    CHECK(bad == 0u);
    CHECK(h.h == 0x2E872661D7A83EC1ull);
}

TEST_CASE("mperm exhaustive masks for every vector with total at most 4", "[mperm]") {
    const Pascal pas;
    Fnv h;
    u64 nv = 0u;
    u64 tv = 0u;
    u64 ti = 0u;
    u64 bad = 0u;
    for_each_vector([&](u64, u32 k, const u32* c) {
        const u32 n = total_of(c, k);
        if (n > 4u) {
            return;
        }
        ++nv;
        u64 total_masks = 1u;
        for (u32 i = 0u; i < n; ++i) {
            total_masks *= 8u;
        }
        u64 nvalid = 0u;
        u64 prev = kSentinel;
        for (u64 mask = 0u; mask < total_masks; ++mask) {
            u32 d[4] = {0u, 0u, 0u, 0u};
            unpack(mask, n, d);
            u32 used[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
            u32 over = 0u;
            for (u32 i = 0u; i < n; ++i) {
                if (d[i] >= k) {
                    ++over;
                } else {
                    ++used[d[i]];
                }
            }
            u32 same = 0u;
            for (u32 s = 0u; s < k; ++s) {
                if (used[s] == c[s]) {
                    ++same;
                }
            }
            const bool valid = (over == 0u) && (same == k);
            u64 rk = kSentinel;
            u64 nx = kSentinel;
            const MpResult rr = mperm_rank(mask, c, k, &rk);
            const MpResult rn = mperm_next(mask, c, k, &nx);
            if (valid) {
                if (rr != MpResult::Ok || rk != nvalid) {
                    ++bad;
                }
                if (prev != kSentinel) {
                    u64 nn = kSentinel;
                    if (mperm_next(prev, c, k, &nn) != MpResult::Ok || nn != mask) {
                        ++bad;
                    }
                }
                prev = mask;
                ++nvalid;
            } else if (rr != MpResult::BadMask || rn != MpResult::BadMask || rk != kSentinel || nx != kSentinel) {
                ++bad;
            }
        }
        if (pas.multinomial(c, k) != nvalid) {
            ++bad;
        }
        u64 last_out = kSentinel;
        if (mperm_next(prev, c, k, &last_out) != MpResult::NoNext || last_out != kSentinel) {
            ++bad;
        }
        h.put(nvalid);
        h.put(total_masks - nvalid);
        tv += nvalid;
        ti += total_masks - nvalid;
        for (u64 mask = 0u; mask < total_masks; ++mask) {
            u64 rk = kSentinel;
            if (mperm_rank(mask, c, k, &rk) == MpResult::Ok) {
                h.put(mask);
            }
        }
    });
    CHECK(nv == 1286u);
    CHECK(tv == 10316u);
    CHECK(ti == 3410652u);
    CHECK(bad == 0u);
    CHECK(h.h == 0x9B910D167CDB3775ull);
}

namespace {
// 0 valid, 1 class A (bit at 3n or above), 2 class B (a digit at or above k), 3 class C0 (mask 0, wrong counts), 4 class C (other wrong multiplicity)
u32 classify(u64 mask, const u32* c, u32 k) {
    const u32 n = total_of(c, k);
    if ((mask >> (3u * n)) != 0u) {
        return 1u;
    }
    u32 d[20];
    unpack(mask, n, d);
    u32 used[8] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    for (u32 i = 0u; i < n; ++i) {
        if (d[i] >= k) {
            return 2u;
        }
        ++used[d[i]];
    }
    u32 same = 0u;
    for (u32 s = 0u; s < k; ++s) {
        if (used[s] == c[s]) {
            ++same;
        }
    }
    if (same == k) {
        return 0u;
    }
    return mask == 0u ? 3u : 4u;
}
void make_word(u32 n, u32 k, Draw& dr, u32* cnt, u32* d) {
    for (u32 s = 0u; s < k; ++s) {
        cnt[s] = 0u;
    }
    for (u32 i = 0u; i < n; ++i) {
        ++cnt[dr() % k];
    }
    first_word(cnt, k, d);
    for (u32 i = n - 1u; i >= 1u; --i) {
        const u32 j = static_cast<u32>(dr() % (i + 1u));
        std::swap(d[i], d[j]);
    }
}
}  // namespace

TEST_CASE("mperm invalid mask classes for n 5 to 20", "[mperm]") {
    Fnv h;
    u64 att[5] = {0u, 0u, 0u, 0u, 0u};
    u64 dist[5] = {0u, 0u, 0u, 0u, 0u};
    u64 skipped = 0u;
    u64 bad = 0u;
    u64 min_dist[5] = {~0ull, ~0ull, ~0ull, ~0ull, ~0ull};
    for (u32 n = 5u; n <= 20u; ++n) {
        u64 sets[5][600];
        u32 cnts[5] = {0u, 0u, 0u, 0u, 0u};
        for (u32 t = 0u; t < 240u; ++t) {
            Draw dr{0x1000ull * n + t + 1u};
            const u32 k = 1u + (t % 8u);
            u32 cnt[8];
            u32 d[20];
            make_word(n, k, dr, cnt, d);
            const u64 w = pack(d, n);
            u64 masks[6];
            u32 nm = 0u;
            u32 p = 3u * n + static_cast<u32>(dr() % (64u - 3u * n));
            masks[nm++] = w | (1ull << p);
            p = 60u + static_cast<u32>(dr() % 4u);
            masks[nm++] = w | (1ull << p);
            if (k < 8u) {
                const u32 pos = static_cast<u32>(dr() % n);
                const u32 L = k + static_cast<u32>(dr() % (8u - k));
                u32 e[20];
                for (u32 i = 0u; i < n; ++i) {
                    e[i] = d[i];
                }
                e[pos] = L;
                masks[nm++] = pack(e, n);
            }
            masks[nm++] = 0u;
            if (k >= 2u) {
                const u32 pos = static_cast<u32>(dr() % n);
                u32 L = static_cast<u32>(dr() % (k - 1u));
                if (L >= d[pos]) {
                    ++L;
                }
                u32 e[20];
                for (u32 i = 0u; i < n; ++i) {
                    e[i] = d[i];
                }
                e[pos] = L;
                masks[nm++] = pack(e, n);
            }
            u32 cnt2[8];
            u32 d2[20];
            make_word(n, k, dr, cnt2, d2);
            masks[nm++] = pack(d2, n);
            for (u32 i = 0u; i < nm; ++i) {
                const u32 cls = classify(masks[i], cnt, k);
                u64 rk = kSentinel;
                u64 nx = kSentinel;
                const MpResult rr = mperm_rank(masks[i], cnt, k, &rk);
                const MpResult rn = mperm_next(masks[i], cnt, k, &nx);
                if (cls == 0u) {
                    ++skipped;
                    u64 back = kSentinel;
                    if (rr != MpResult::Ok || (rn != MpResult::Ok && rn != MpResult::NoNext) || mperm_unrank(cnt, k, rk, &back) != MpResult::Ok || back != masks[i]) {
                        ++bad;
                    }
                    continue;
                }
                if (rr != MpResult::BadMask || rn != MpResult::BadMask || rk != kSentinel || nx != kSentinel) {
                    ++bad;
                }
                h.put(masks[i]);
                h.put(cls);
                sets[cls][cnts[cls]] = masks[i];
                ++cnts[cls];
            }
        }
        for (u32 c = 1u; c < 5u; ++c) {
            std::sort(sets[c], sets[c] + cnts[c]);
            const u64 dd = static_cast<u64>(std::unique(sets[c], sets[c] + cnts[c]) - sets[c]);
            att[c] += cnts[c];
            dist[c] += dd;
            if (dd < min_dist[c]) {
                min_dist[c] = dd;
            }
        }
    }
    CHECK(bad == 0u);
    CHECK(skipped == 1080u);
    CHECK(att[1] == 7680u);
    CHECK(dist[1] == 6803u);
    CHECK(att[2] == 3360u);
    CHECK(dist[2] == 3291u);
    CHECK(att[3] == 3360u);
    CHECK(dist[3] == 16u);
    CHECK(att[4] == 6600u);
    CHECK(dist[4] == 6503u);
    CHECK(min_dist[1] >= 100u);
    CHECK(min_dist[2] >= 100u);
    CHECK(min_dist[4] >= 100u);
    CHECK(h.h == 0x3B4B719EB875C7A0ull);
}

TEST_CASE("mperm top-letter boundaries: last word with a 1 to 3 letter prefix", "[mperm]") {
    const Pascal pas;
    u64 groups[21];
    u64 seen[21];
    for (u32 b = 0u; b < 21u; ++b) {
        groups[b] = 0u;
        seen[b] = 0u;
    }
    for_each_vector([&](u64, u32 k, const u32* c) {
        const u32 n = total_of(c, k);
        if (n >= 2u) {
            ++groups[n];
        }
    });
    Fnv h;
    u64 nsel = 0u;
    u64 att = 0u;
    u64 distinct = 0u;
    u64 nlast = 0u;
    u64 bad = 0u;
    for_each_vector([&](u64 idx, u32 k, const u32* c) {
        const u32 n = total_of(c, k);
        if (n < 2u) {
            return;
        }
        const u64 j = seen[n];
        ++seen[n];
        u64 stride = groups[n] / 1000u;
        if (stride < 1u) {
            stride = 1u;
        }
        if ((j % stride) != 0u) {
            return;
        }
        ++nsel;
        Draw dr{0xABCDEFull * (idx + 1u)};
        u32 d[20];
        first_word(c, k, d);
        for (u32 i = n - 1u; i >= 1u; --i) {
            const u32 jj = static_cast<u32>(dr() % (i + 1u));
            std::swap(d[i], d[jj]);
        }
        const u64 m = pas.multinomial(c, k);
        u64 ws[3] = {0u, 0u, 0u};
        u32 nws = 0u;
        for (u32 pl = 1u; pl <= 3u && pl <= n; ++pl) {
            u32 rest[8];
            for (u32 s = 0u; s < k; ++s) {
                rest[s] = c[s];
            }
            for (u32 i = 0u; i < pl; ++i) {
                --rest[d[i]];
            }
            u32 wd[20];
            for (u32 i = 0u; i < pl; ++i) {
                wd[i] = d[i];
            }
            u32 pos = pl;
            for (u32 s = k; s > 0u; --s) {
                for (u32 t = 0u; t < rest[s - 1u]; ++t) {
                    wd[pos] = s - 1u;
                    ++pos;
                }
            }
            const u64 w = pack(wd, n);
            ++att;
            bool dup = false;
            for (u32 q = 0u; q < nws; ++q) {
                if (ws[q] == w) {
                    dup = true;
                }
            }
            if (!dup) {
                ws[nws] = w;
                ++nws;
                ++distinct;
            }
            u64 rw = kSentinel;
            if (mperm_rank(w, c, k, &rw) != MpResult::Ok) {
                ++bad;
                continue;
            }
            u32 e[20];
            for (u32 i = 0u; i < n; ++i) {
                e[i] = wd[i];
            }
            const bool has = oracle_next(e, n);
            u64 nx = kSentinel;
            const MpResult res = mperm_next(w, c, k, &nx);
            if (has) {
                const u64 x = pack(e, n);
                u64 ux = kSentinel;
                u64 rx = kSentinel;
                if (res != MpResult::Ok || nx != x || rw + 1u >= m) {
                    ++bad;
                }
                if (mperm_unrank(c, k, rw + 1u, &ux) != MpResult::Ok || ux != x || mperm_rank(x, c, k, &rx) != MpResult::Ok || rx != rw + 1u) {
                    ++bad;
                }
                // the word after the boundary is the first word with its prefix: the part after the changed position is ascending
                u32 first_diff = 0u;
                while (first_diff < n && e[first_diff] == wd[first_diff]) {
                    ++first_diff;
                }
                u32 ascending = 1u;
                for (u32 i = first_diff + 1u; i + 1u < n; ++i) {
                    if (e[i] > e[i + 1u]) {
                        ascending = 0u;
                    }
                }
                if (ascending != 1u) {
                    ++bad;
                }
                h.put(w);
                h.put(x);
            } else {
                ++nlast;
                if (res != MpResult::NoNext || nx != kSentinel || rw + 1u != m) {
                    ++bad;
                }
                h.put(w);
                h.put(~0ull);
            }
        }
    });
    CHECK(nsel == 18296u);
    CHECK(att == 54768u);
    CHECK(distinct == 44154u);
    CHECK(nlast == 7274u);
    CHECK(bad == 0u);
    CHECK(h.h == 0xBCE482ABE4EBDA02ull);
}
