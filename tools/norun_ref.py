#!/usr/bin/env python3
"""Independent reference for core/norun (binary words with no run of r or more 1 bits, ranked as u64 masks). Exact Python integers, no shared code with the library.

Methods used here (none of them is the library's sliding-window table):
  count   a run-state automaton DP: g[L][s] = number of valid completions of L remaining symbols when the current trailing run of ones has length s
          (append 0: state 0; append 1: state s + 1, allowed only below r). The count is g[n][0]. A brute force over all 2^n words cross-checks it for n <= 18.
  rank    most significant symbol first with the run state: every 1 symbol adds the size of the block of the 0 branch, g[remaining - 1][0].
  unrank  the same walk: take the 0 branch while the rank is below the block size g[remaining - 1][0], otherwise subtract it and take the 1 branch.
  list    sorted suffix lists built from the run allowance (used for the walk digests; a brute force check for small cases).
The reference needs no successor rule: the successor of a word is unrank(rank + 1).
Shared with the library (disclosed in docs/norun.md): the lexicographic counting idea (a rank is a sum of block sizes of the smaller siblings) and the header definitions.
Digest: FNV-1a style over whole 64-bit values: h = (h ^ x) * 0x100000001b3 mod 2^64, from 0xcbf29ce484222325.
Usage: norun_ref.py selfcheck | gold PART OUTFILE [FROM TO] | pops   (PART: a, walk (group index range), c, d, e (r range))
"""
import sys
M64 = (1 << 64) - 1
FNV0 = 0xcbf29ce484222325
FNVP = 0x100000001b3
U_MAX = 17           # extent U: every n up to this, every r, every mask below 2^(n+1)
B_LIM = 300000       # extent B: n above U_MAX and count at most this (complete walks)
B_STEP = 64          # B round trips at index 0, count - 1 and every 64th index
C_RANKS = 16         # extent C: ranks per pair (4 anchors + 12 draws)
D_PAIRS = [(64, 3), (64, 4), (64, 8), (64, 16), (64, 32), (64, 63), (64, 64), (63, 5), (62, 10), (61, 20), (60, 40), (60, 6)]
D_RANKS = 20000
_G = {}


def walk_groups():
    """Walk groups (nlo, nhi, rlo, rhi). Rows with nhi <= U_MAX are extent U (every mask below 2^(n+1)); the others are extent B (complete walks of the pairs with count <= B_LIM)."""
    gr = [(0, 13, 1, 64), (14, 14, 1, 64), (15, 15, 1, 64), (16, 16, 1, 64), (17, 17, 1, 32), (17, 17, 33, 64)]
    cur = 1
    acc = 0
    for r in range(1, 65):
        c = count(18, r)
        if acc + c > 3000000 and r > cur:
            gr.append((18, 18, cur, r - 1))
            cur = r
            acc = 0
        acc += c
    gr.append((18, 18, cur, 64))
    gr += [(19, 20, 1, 64), (21, 25, 1, 64), (26, 64, 1, 64)]
    return gr


def mix(h, x):
    return ((h ^ x) * FNVP) & M64


def gtab(r):
    if r not in _G:
        g = [[1] * r]
        for L in range(1, 65):
            p = g[-1]
            g.append([p[0] + (p[s + 1] if s + 1 < r else 0) for s in range(r)])
        _G[r] = g
    return _G[r]


def count(n, r):
    return gtab(r)[n][0]


def rank(mask, n, r):
    g = gtab(r)
    rk = 0
    for i in range(n - 1, -1, -1):
        if (mask >> i) & 1:
            rk += g[i][0]
    return rk


def unrank(n, r, rk):
    g = gtab(r)
    assert 0 <= rk < g[n][0]
    s = 0
    m = 0
    for i in range(n - 1, -1, -1):
        blk = g[i][0]
        if rk < blk:
            s = 0
        else:
            rk -= blk
            m |= 1 << i
            s += 1
            assert s < r
    assert rk == 0
    return m


def valid(mask, n, r):
    if mask >> n:
        return False
    run = 0
    for i in range(n - 1, -1, -1):
        if (mask >> i) & 1:
            run += 1
            if run >= r:
                return False
        else:
            run = 0
    return True


def words(n, r):
    """All valid words in numeric order, by sorted suffix lists keyed by (length, allowance of further ones)."""
    memo = {}

    def S(L, e):
        e = min(e, L)
        k = (L, e)
        if k in memo:
            return memo[k]
        if L == 0:
            res = [0]
        else:
            res = list(S(L - 1, r - 1))
            if e >= 1:
                top = 1 << (L - 1)
                res += [top | x for x in S(L - 1, e - 1)]
        memo[k] = res
        return res
    return S(n, r - 1)


def xs(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x


def seed_c(n, r):
    return ((((n << 8) | r) * 0x9E3779B97F4A7C15) + 0x1234567) & M64


def seed_d(n, r):
    return ((((n << 8) | r) * 0xD1B54A32D192ED03) + 0x7654321) & M64


def c_ranks(n, r):
    """16 distinct ranks: 0, count - 1, 1, count - 2, then 12 xorshift64 draws (rank = draw mod count); returns (ranks, rejected draws)."""
    N = count(n, r)
    out = [0, N - 1, 1, N - 2]
    seen = set(out)
    x = seed_c(n, r)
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


def d_ranks(n, r):
    N = count(n, r)
    seen = set(c_ranks(n, r)[0])
    out = []
    x = seed_d(n, r)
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


def low_word(p, r):
    """Largest valid word of length p: runs of r - 1 ones separated by single zeros, from the top."""
    m = 0
    run = 0
    for i in range(p - 1, -1, -1):
        if run < r - 1:
            m |= 1 << i
            run += 1
        else:
            run = 0
    return m


def carry_cases(n, r):
    for p in range(n):
        for u in range(0, min(r - 2, n - 1 - p) + 1):
            m = low_word(p, r)
            for k in range(1, u + 1):
                m |= 1 << (p + k)
            nxt = ((m >> (p + 1)) << (p + 1)) | (1 << p)
            yield p, u, m, nxt


def selfcheck():
    import itertools
    for n in range(0, 15):
        for r in range(1, 17):
            ws = [m for m in range(1 << n) if valid(m, n, r)]
            assert ws == words(n, r) if n < 12 else True
            assert len(ws) == count(n, r)
            for i, w in enumerate(ws):
                assert rank(w, n, r) == i and unrank(n, r, i) == w
    for n in range(15, 19):
        for r in (2, 3, 5, 9, 22):
            c = sum(1 for m in range(1 << n) if valid(m, n, r))
            assert c == count(n, r), (n, r)
    assert count(64, 64) == M64 and count(0, 7) == 1 and count(64, 1) == 1
    for n in range(1, 25):
        for r in range(2, 8):
            for p, u, m, nxt in carry_cases(n, r):
                assert valid(m, n, r) and valid(nxt, n, r)
                assert rank(nxt, n, r) == rank(m, n, r) + 1
                assert not (m >> p) & 1
    print('selfcheck ok')


def e_stats():
    total = 0
    below = 0
    top = 0
    for n in range(1, 65):
        for r in range(2, 65):
            for p in range(n):
                k = min(r - 2, n - 1 - p) + 1
                total += k
                if p >= r:
                    below += k
                if p == n - 1:
                    top += k
    return total, below, top


def gold_a(L):
    h = FNV0
    vals = []
    for n in range(65):
        for r in range(1, 65):
            c = count(n, r)
            vals.append(c)
            h = mix(h, c)
    L.append('constexpr u64 kCountDigest = 0x%016xULL;' % h)
    L.append('constexpr u32 kDistinctCounts = %d;' % len(set(vals)))
    mx = 0
    for r in range(1, 65):
        for j in range(r + 1, 65):
            mx = max(mx, count(j, r) + count(j - 1 - r, r))
    L.append('// max over all pairs of N(j, r) + N(j - 1 - r, r), j > r: %d (below 2^64 = %d)' % (mx, 1 << 64))
    L.append('constexpr u64 kMaxPreSub = %dULL;' % mx)
    btri = 0
    for n in range(U_MAX + 1, 65):
        for r in range(1, 65):
            c = count(n, r)
            if c <= B_LIM:
                btri += len(set(range(0, c, B_STEP)) | {0, c - 1})
    L.append('constexpr u64 kBRoundTrips = %d;' % btri)
    tot, below, top = e_stats()
    L.append('constexpr u64 kECases = %d, kEBelow = %d, kETop = %d;' % (tot, below, top))


def gold_walk(L, g0, g1):
    gr = walk_groups()
    for gi in range(g0, min(g1, len(gr) - 1) + 1):
        n0, n1, r0, r1 = gr[gi]
        h = FNV0
        wd = pr = run = 0
        for n in range(n0, n1 + 1):
            for r in range(r0, r1 + 1):
                c = count(n, r)
                if n <= U_MAX or c <= B_LIM:
                    pr += 1
                    for w in words(n, r):
                        h = mix(h, w)
                    wd += c
                    if n <= U_MAX:
                        run += (1 << n) - c
        L.append('  {%d, %d, %d, %d, 0x%016xULL, %d, %d, %d},' % (n0, n1, r0, r1, h, wd, pr, run))


def gold_c(L):
    for n in range(0, 65):
        if n <= U_MAX:
            L.append('  {0, 0, 0, 0},')
            continue
        h = FNV0
        pairs = ranks = rej = 0
        for r in range(1, 65):
            c = count(n, r)
            if c > B_LIM:
                rk, rj = c_ranks(n, r)
                pairs += 1
                rej += rj
                for v in rk:
                    h = mix(mix(h, v), unrank(n, r, v))
                    ranks += 1
        L.append('  {0x%016xULL, %d, %d, %d},  // n %d' % (h, pairs, ranks, rej, n))


def gold_d(L):
    for (n, r) in D_PAIRS:
        rk, rj = d_ranks(n, r)
        h = FNV0
        for v in rk:
            h = mix(mix(h, v), unrank(n, r, v))
        L.append('  {0x%016xULL, 1, %d, %d},  // (%d, %d) count %d' % (h, len(rk), rj, n, r, count(n, r)))


def gold_e(L, r0, r1):
    for r in range(r0, r1 + 1):
        h = FNV0
        for n in range(1, 65):
            for p, u, m, nxt in carry_cases(n, r):
                assert rank(nxt, n, r) == rank(m, n, r) + 1 and valid(m, n, r) and valid(nxt, n, r)
                h = mix(mix(h, m), nxt)
        L.append('  0x%016xULL,  // r %d' % (h, r))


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
    open(out, 'w').write('\n'.join(L) + '\n')


def pops():
    vals = [count(n, r) for n in range(65) for r in range(1, 65)]
    print('pairs', len(vals), 'max', max(vals), 'distinct', len(set(vals)), 'n<r', sum(1 for n in range(65) for r in range(1, 65) if n < r))
    print('E cases', e_stats())


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'selfcheck':
        selfcheck()
    elif len(sys.argv) > 1 and sys.argv[1] == 'gold':
        gold(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 0, int(sys.argv[5]) if len(sys.argv) > 5 else 0)
    elif len(sys.argv) > 1 and sys.argv[1] == 'pops':
        pops()
    else:
        print(__doc__)
