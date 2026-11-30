#!/usr/bin/env python3
"""Independent reference for core/sparsek (k-subsets of {0..n-1} with every two chosen elements at least g apart, as u64 masks in numeric order). Exact Python integers.

Methods used here (none of them is the library's gap compression plus Pascal table):
  count   a position DP: f[L][r][b] = number of ways to fill the L lowest positions with r more chosen elements when the next b positions are blocked
          (choosing a position blocks the g - 1 positions after it). The count is f[n][k][0]. The closed form comb(t, k) from the header is a second, shared check.
  rank    most significant position first with that state: every set bit adds the number of completions with a 0 at that position.
  unrank  the same walk: take 0 while the rank is below the size of the 0 block, otherwise subtract it and take 1.
  list    sorted suffix lists keyed by (positions, elements, blocked) for the digests; brute force over all masks for small cases (selfcheck).
The reference has no successor rule: next is unrank(rank + 1).
Shared with the library (disclosed in docs/sparsek.md): the lexicographic block counting idea, and the header's count formula M(n, k, g) = C(t, k) used for the count digest (the DP cross-checks it for every triple).
Digest: FNV-1a style over whole 64-bit values: h = (h ^ x) * 0x100000001b3 mod 2^64, from 0xcbf29ce484222325. The digests are computed once, by this script.
Usage: sparsek_ref.py selfcheck | gold PART OUTFILE [FROM TO] | pops   (PART: a, walk (group index range), c, d, e (group index range))
"""
import sys
from math import comb
M64 = (1 << 64) - 1
FNV0 = 0xcbf29ce484222325
FNVP = 0x100000001b3
U_MAX = 12           # extent U: n up to this, k 0..14, g 1..64, every mask below 2^(n+1)
U_KMAX = 14
B_LIM = 100000       # extent B: n above U_MAX and 1 <= count <= this (complete walks)
B_STEP = 64          # B round trips at index 0, count - 1 and every 64th index
C_RANKS = 16
D_TRIPLES = [(64, 32, 1), (64, 31, 1), (64, 33, 1), (64, 30, 1), (64, 34, 1), (64, 28, 1), (64, 36, 1), (64, 24, 1), (64, 40, 1), (63, 32, 1), (63, 31, 1), (62, 31, 1)]
D_RANKS = 20000
_F = {}


def mix(h, x):
    return ((h ^ x) * FNVP) & M64


def ftab(g):
    if g not in _F:
        f = [[[1 if r == 0 else 0 for _ in range(g)] for r in range(65)]]
        for L in range(1, 65):
            p = f[-1]
            cur = []
            for r in range(65):
                row = []
                for b in range(g):
                    v = p[r][b - 1 if b > 0 else 0]
                    if b == 0 and r >= 1:
                        v += p[r - 1][g - 1]
                    row.append(v)
                cur.append(row)
            f.append(cur)
        _F[g] = f
    return _F[g]


def count_dp(n, k, g):
    return ftab(g)[n][k][0]


def count_comb(n, k, g):
    if k == 0:
        return 1
    t = n - (k - 1) * (g - 1)
    return comb(t, k) if t >= k else 0


def count(n, k, g):
    return count_dp(n, k, g)


def rank(mask, n, k, g):
    f = ftab(g)
    r, b, rk = k, 0, 0
    for i in range(n - 1, -1, -1):
        if (mask >> i) & 1:
            rk += f[i][r][b - 1 if b > 0 else 0]
            r -= 1
            b = g - 1
        else:
            b = b - 1 if b > 0 else 0
    return rk


def unrank(n, k, g, rk):
    f = ftab(g)
    assert 0 <= rk < f[n][k][0]
    r, b, m = k, 0, 0
    for i in range(n - 1, -1, -1):
        z = f[i][r][b - 1 if b > 0 else 0]
        if rk < z:
            b = b - 1 if b > 0 else 0
        else:
            rk -= z
            assert b == 0 and r >= 1
            m |= 1 << i
            r -= 1
            b = g - 1
    assert rk == 0 and r == 0
    return m


def valid(mask, n, k, g):
    if mask >> n:
        return False
    els = [i for i in range(n) if (mask >> i) & 1]
    if len(els) != k:
        return False
    return all(b - a >= g for a, b in zip(els, els[1:]))


def words(n, k, g):
    """All valid masks in numeric order."""
    memo = {}

    def S(L, r, b):
        key = (L, r, b)
        if key in memo:
            return memo[key]
        if L == 0:
            res = [0] if r == 0 else []
        else:
            res = list(S(L - 1, r, b - 1 if b > 0 else 0))
            if b == 0 and r >= 1:
                top = 1 << (L - 1)
                res += [top | x for x in S(L - 1, r - 1, g - 1)]
        memo[key] = res
        return res
    return S(n, k, 0)


def xs(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x


def tri_seed(n, k, g):
    return (n << 16) | (k << 8) | g


def seed_c(n, k, g):
    return ((tri_seed(n, k, g) * 0x9E3779B97F4A7C15) + 0x1234567) & M64


def seed_d(n, k, g):
    return ((tri_seed(n, k, g) * 0xD1B54A32D192ED03) + 0x7654321) & M64


def c_ranks(n, k, g):
    N = count(n, k, g)
    out = [0, N - 1, 1, N - 2]
    seen = set(out)
    x = seed_c(n, k, g)
    rej = 0
    while len(out) < C_RANKS:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        out.append(v)
    return out, rej


def d_ranks(n, k, g):
    N = count(n, k, g)
    seen = set(c_ranks(n, k, g)[0])
    out = []
    x = seed_d(n, k, g)
    rej = 0
    while len(out) < D_RANKS:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        out.append(v)
    return out, rej


def carry_cases(n, k, g):
    """For every carry index j and position p of element j: lower elements packed against it (so none of them can move), element j + 1 at p + g + 1 with the elements above it at gap g
    (j = k - 1: any p up to n - 2). Yields (mask, expected next): element j moves to p + 1 and the lower elements return to i * g."""
    for j in range(k):
        for p in range(j * g, n):
            els = [p - (j - i) * g for i in range(j)] + [p]
            if j == k - 1:
                if p + 1 > n - 1:
                    continue
            else:
                top = p + g + 1 + (k - 2 - j) * g
                if top > n - 1:
                    continue
                els += [p + g + 1 + t * g for t in range(k - 1 - j)]
            m = 0
            for e in els:
                m |= 1 << e
            nxt = 0
            for e in els[j + 1:]:
                nxt |= 1 << e
            nxt |= 1 << (p + 1)
            for i in range(j):
                nxt |= 1 << (i * g)
            yield m, nxt


def walk_groups():
    """Groups (nlo, nhi, klo, khi, glo, ghi). Rows with nhi <= U_MAX are extent U (every mask below 2^(n+1), k up to U_KMAX); the others are extent B (every triple with count in 1..B_LIM)."""
    gr = [(0, 10, 0, U_KMAX, 1, 64), (11, 11, 0, U_KMAX, 1, 64), (12, 12, 0, U_KMAX, 1, 64)]
    cur, acc = U_MAX + 1, 0
    for n in range(U_MAX + 1, 65):
        w = 0
        for k in range(65):
            for g in range(1, 65):
                c = count_comb(n, k, g)
                if 0 < c <= B_LIM:
                    w += c
        if acc + w > 3500000 and n > cur:
            gr.append((cur, n - 1, 0, 64, 1, 64))
            cur, acc = n, 0
        acc += w
    gr.append((cur, 64, 0, 64, 1, 64))
    return gr


def e_groups():
    cases = {}
    for g in range(1, 65):
        t = 0
        for n in range(1, 65):
            for k in range(1, 65):
                for j in range(k):
                    lo = j * g
                    hi = (n - 2) if j == k - 1 else n - 1 - (g + 1 + (k - 2 - j) * g)
                    t += max(0, hi - lo + 1)
        cases[g] = t
    gr, cur, acc = [], 1, 0
    for g in range(1, 65):
        if acc + cases[g] > 420000 and g > cur:
            gr.append((cur, g - 1))
            cur, acc = g, 0
        acc += cases[g]
    gr.append((cur, 64))
    return gr


def selfcheck():
    for g in range(1, 65):
        f = ftab(g)
        for n in range(65):
            for k in range(65):
                assert f[n][k][0] == count_comb(n, k, g), (n, k, g)
    for n in range(0, 13):
        for k in range(0, 8):
            for g in (1, 2, 3, 5, 13):
                ws = [m for m in range(1 << n) if valid(m, n, k, g)]
                assert ws == words(n, k, g)
                assert len(ws) == count(n, k, g)
                for i, w in enumerate(ws):
                    assert rank(w, n, k, g) == i and unrank(n, k, g, i) == w
    for n in range(1, 21):
        for k in range(1, 6):
            for g in (1, 2, 3, 4):
                for m, nxt in carry_cases(n, k, g):
                    assert valid(m, n, k, g) and valid(nxt, n, k, g)
                    assert rank(nxt, n, k, g) == rank(m, n, k, g) + 1
    # header examples
    assert [hex(m) for m in words(5, 2, 2)] == ['0x5', '0x9', '0xa', '0x11', '0x12', '0x14']
    assert [hex(m) for m in words(8, 3, 3)] == ['0x49', '0x89', '0x91', '0x92']
    assert count(64, 32, 1) == 1832624140942590534
    print('selfcheck ok')


def gold_a(L):
    h = FNV0
    vals = []
    for n in range(65):
        for k in range(65):
            for g in range(1, 65):
                c = count_dp(n, k, g)
                vals.append(c)
                h = mix(h, c)
    L.append('constexpr u64 kCountDigest = 0x%016xULL;' % h)
    L.append('constexpr u32 kDistinctCounts = %d;' % len(set(vals)))
    L.append('constexpr u32 kPositive = %d, kZero = %d;' % (sum(1 for v in vals if v), sum(1 for v in vals if not v)))
    neg = nonneg = 0
    for n in range(65):
        for k in range(1, 65):
            for g in range(1, 65):
                t = n - (k - 1) * (g - 1)
                if t < 0:
                    neg += 1
                elif t < k:
                    nonneg += 1
    L.append('constexpr u32 kNegT = %d, kSmallT = %d;' % (neg, nonneg))
    btri = 0
    for n in range(U_MAX + 1, 65):
        for k in range(65):
            for g in range(1, 65):
                c = count_comb(n, k, g)
                if 0 < c <= B_LIM:
                    btri += len(set(range(0, c, B_STEP)) | {0, c - 1})
    L.append('constexpr u64 kBRoundTrips = %d;' % btri)
    tot = j0 = jtop = low = 0
    top = 0
    for n in range(1, 65):
        for k in range(1, 65):
            for g in range(1, 65):
                for j in range(k):
                    lo = j * g
                    hi = (n - 2) if j == k - 1 else n - 1 - (g + 1 + (k - 2 - j) * g)
                    c = max(0, hi - lo + 1)
                    tot += c
                    if j == 0:
                        j0 += c
                    if j == k - 1:
                        jtop += c
                    if j >= 1:
                        low += c
    L.append('constexpr u64 kECases = %d, kEJ0 = %d, kETop = %d, kELower = %d;' % (tot, j0, jtop, low))


def gold_walk(L, g0, g1):
    gr = walk_groups()
    for gi in range(g0, min(g1, len(gr) - 1) + 1):
        n0, n1, k0, k1, g_0, g_1 = gr[gi]
        h = FNV0
        wd = tr = hi = wr = gp = 0
        for n in range(n0, n1 + 1):
            for k in range(k0, k1 + 1):
                for g in range(g_0, g_1 + 1):
                    c = count_comb(n, k, g)
                    if n <= U_MAX or 0 < c <= B_LIM:
                        if c > 0:
                            tr += 1
                            for w in words(n, k, g):
                                h = mix(h, w)
                            wd += c
        if n1 <= U_MAX:
            # tallies of the mask classes (exclusive, in the order high bit, wrong count, gap) over every mask below 2^(n+1)
            for n in range(n0, n1 + 1):
                for mask in range(1 << (n + 1)):
                    high = mask >> n
                    pc = bin(mask).count('1')
                    els = [i for i in range(n + 1) if (mask >> i) & 1]
                    mg = min((b - a for a, b in zip(els, els[1:])), default=99)
                    for k in range(k0, k1 + 1):
                        if high:
                            hi += g_1 - g_0 + 1
                        elif pc != k:
                            wr += g_1 - g_0 + 1
                        else:
                            ok = sum(1 for g in range(g_0, g_1 + 1) if k < 2 or g <= mg)
                            gp += (g_1 - g_0 + 1) - ok
        L.append('  {%d, %d, %d, %d, %d, %d, 0x%016xULL, %d, %d, %d, %d, %d},' % (n0, n1, k0, k1, g_0, g_1, h, wd, tr, hi, wr, gp))


def gold_c(L):
    for n in range(0, 65):
        if n <= U_MAX:
            L.append('  {0, 0, 0, 0},')
            continue
        h = FNV0
        trs = ranks = rej = 0
        for k in range(65):
            for g in range(1, 65):
                c = count_comb(n, k, g)
                if c > B_LIM:
                    rk, rj = c_ranks(n, k, g)
                    trs += 1
                    rej += rj
                    for v in rk:
                        h = mix(mix(h, v), unrank(n, k, g, v))
                        ranks += 1
        L.append('  {0x%016xULL, %d, %d, %d},  // n %d' % (h, trs, ranks, rej, n))


def gold_d(L):
    for (n, k, g) in D_TRIPLES:
        rk, rj = d_ranks(n, k, g)
        h = FNV0
        for v in rk:
            h = mix(mix(h, v), unrank(n, k, g, v))
        L.append('  {0x%016xULL, 1, %d, %d},  // (%d, %d, %d) count %d' % (h, len(rk), rj, n, k, g, count(n, k, g)))


def gold_e(L, g0, g1):
    gr = e_groups()
    for gi in range(g0, min(g1, len(gr) - 1) + 1):
        glo, ghi = gr[gi]
        h = FNV0
        cases = 0
        for g in range(glo, ghi + 1):
            for n in range(1, 65):
                for k in range(1, 65):
                    for m, nxt in carry_cases(n, k, g):
                        assert rank(nxt, n, k, g) == rank(m, n, k, g) + 1 and valid(m, n, k, g) and valid(nxt, n, k, g)
                        h = mix(mix(h, m), nxt)
                        cases += 1
        L.append('  {%d, %d, 0x%016xULL, %d},' % (glo, ghi, h, cases))


def gold(part, out, x0=0, x1=0):
    L = []
    if part == 'a':
        gold_a(L)
    elif part == 'walk':
        gold_walk(L, x0, x1)
    elif part == 'c':
        gold_c(L)
    elif part == 'd':
        gold_d(L)
    elif part == 'e':
        gold_e(L, x0, x1)
    elif part == 'groups':
        L.append('walk groups: %s' % (walk_groups(),))
        L.append('e groups: %s' % (e_groups(),))
    open(out, 'w').write('\n'.join(L) + '\n')


def pops():
    vals = [count_comb(n, k, g) for n in range(65) for k in range(65) for g in range(1, 65)]
    print('triples', len(vals), 'max', max(vals), 'distinct', len(set(vals)), 'positive', sum(1 for v in vals if v))


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'selfcheck':
        selfcheck()
    elif len(sys.argv) > 1 and sys.argv[1] == 'gold':
        gold(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 0, int(sys.argv[5]) if len(sys.argv) > 5 else 0)
    elif len(sys.argv) > 1 and sys.argv[1] == 'pops':
        pops()
    else:
        print(__doc__)
