#!/usr/bin/env python3
"""Independent reference for core/dret (Dyck words of semilength n with exactly d returns to the axis, as u64 masks).
Stdlib only. Method (different from the library table): counts come from the ballot closed form d C(2n - d, n) / (2n - d) and, as a second check, from the primitive-component convolution
(a word with d returns is d primitive words '(' W ')', so R(n, d) is the coefficient of x^n in (x C(x))^d with C the Catalan series). Rank and unrank write a word as runs u^a1 d^b1 ... u^am d^bm
(every a_i, b_i at least 1, partial heights at least 0, a return is a down run that ends at height 0) and count the completions of a prefix with a run DP memoised over (height, ups left,
returns left), not with a character table. next is unrank(rank + 1).
Layout: '(' is bit 0, ')' is bit 1, bit 2n - 1 is the first character. Usage: python3 tools/dret_ref.py selfcheck | gold PART OUTFILE [ARGS]."""
import sys
from functools import lru_cache
from math import comb

M64 = (1 << 64) - 1
FNV0 = 0xcbf29ce484222325
FNVP = 0x100000001b3
NMAX = 24


def mix(h, x):
    return ((h ^ x) * FNVP) & M64


def ballot(n, d):
    if n == 0:
        return 1 if d == 0 else 0
    if d < 1 or d > n:
        return 0
    return d * comb(2 * n - d, n) // (2 * n - d)


@lru_cache(maxsize=None)
def conv_row(d):
    """Coefficients (index = semilength) of (x C(x))^d, C the Catalan series, up to x^24."""
    cat = [comb(2 * j, j) // (j + 1) for j in range(NMAX + 1)]
    base = [0] + cat[:NMAX]  # x C(x): coefficient of x^j is Catalan(j - 1)
    row = [1] + [0] * NMAX
    for _ in range(d):
        nr = [0] * (NMAX + 1)
        for i, a in enumerate(row):
            if a:
                for j, b in enumerate(base):
                    if i + j <= NMAX and b:
                        nr[i + j] += a * b
        row = nr
    return tuple(row)


def conv_count(n, d):
    return conv_row(d)[n]


@lru_cache(maxsize=None)
def E(h, U, m):
    """Ways to finish when the next character starts a new up run (or the word ends): height h, U ups left, m returns left."""
    if U == 0:
        return 1 if (h == 0 and m == 0) else 0
    t = 0
    for a in range(1, U + 1):
        for b in range(1, h + a + 1):
            h2 = h + a - b
            m2 = m - (1 if h2 == 0 else 0)
            if m2 >= 0:
                t += E(h2, U - a, m2)
    return t


@lru_cache(maxsize=None)
def in_up(y, U, m):
    """Completions after a '(' at height y (the up run goes on for a' >= 0 more ups, then a down run of b >= 1 follows; it is a return when it ends at 0)."""
    t = 0
    for a in range(0, U + 1):
        for b in range(1, y + a + 1):
            h2 = y + a - b
            m2 = m - (1 if h2 == 0 else 0)
            if m2 >= 0:
                t += E(h2, U - a, m2)
    return t


@lru_cache(maxsize=None)
def in_down(y, U, m):
    """Completions after a ')' (or at the start) at height y: b' >= 0 more downs (a return when they end at 0 and b' >= 1), then a new up run or the end."""
    t = 0
    for b in range(0, y + 1):
        h2 = y - b
        m2 = m - (1 if (h2 == 0 and b >= 1) else 0)
        if m2 >= 0:
            t += E(h2, U, m2)
    return t


def count(n, d):
    return in_down(0, n, d)


def chars(mask, n):
    return [(mask >> (2 * n - 1 - j)) & 1 for j in range(2 * n)]


def valid(mask, n, d):
    if mask >> (2 * n):
        return False
    y = 0
    rets = 0
    for c in chars(mask, n):
        if c:
            if y == 0:
                return False
            if y == 1:
                rets += 1
            y -= 1
        else:
            y += 1
    return y == 0 and rets == d


def alt_count(y, U, m):
    """Words that take '(' at a position whose prefix is at height y, U ups left before the choice."""
    if U < 1:
        return 0
    return in_up(y + 1, U - 1, m)


def rank(mask, n, d):
    y = 0
    U = n
    m = d
    r = 0
    for c in chars(mask, n):
        if c:
            r += alt_count(y, U, m)
            if y == 1:
                m -= 1
            y -= 1
        else:
            y += 1
            U -= 1
    return r


def unrank(n, d, rk):
    if rk < 0 or rk >= count(n, d):
        raise ValueError('rank out of range')
    y = 0
    U = n
    m = d
    mask = 0
    for j in range(2 * n):
        open_ = alt_count(y, U, m)
        if rk < open_:
            y += 1
            U -= 1
        else:
            rk -= open_
            mask |= 1 << (2 * n - 1 - j)
            if y == 1:
                m -= 1
            y -= 1
    return mask


def nxt(mask, n, d):
    r = rank(mask, n, d) + 1
    if r >= count(n, d):
        return None
    return unrank(n, d, r)


def words(n, d):
    """Every valid word, in numeric order, by a depth-first walk pruned with the run counts."""
    out = []

    def go(i, y, U, m, acc):
        if i == 2 * n:
            out.append(acc)
            return
        if U >= 1 and in_up(y + 1, U - 1, m) > 0:
            go(i + 1, y + 1, U - 1, m, acc << 1)
        if y >= 1:
            m2 = m - 1 if y == 1 else m
            if m2 >= 0 and in_down(y - 1, U, m2) > 0:
                go(i + 1, y - 1, U, m2, (acc << 1) | 1)

    sys.setrecursionlimit(10000)
    if count(n, d) > 0:
        go(0, 0, n, d, 0)
    return out


def xs(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x & M64


def tri_seed(n, d):
    return (0x9E3779B97F4A7C15 * (n * 64 + d + 1)) & M64 or 1


def seed_c(n, d):
    return tri_seed(n, d) ^ 0x1234567


def seed_d(n, d):
    return tri_seed(n, d) ^ 0x7654321


def c_ranks(n, d, nc=16):
    N = count(n, d)
    rks = [0, N - 1, 1, N - 2]
    seen = set(rks)
    rej = 0
    x = seed_c(n, d)
    while len(rks) < nc:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        rks.append(v)
    return rks, rej


def d_ranks(n, d, nd):
    N = count(n, d)
    seen = set()
    rks0, _ = c_ranks(n, d)
    seen.update(rks0)
    x = seed_d(n, d)
    got = []
    rej = 0
    while len(got) < nd:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        got.append(v)
    return got, rej


def selfcheck():
    for n in range(0, 11):
        allw = {}

        def gen(i, y, acc):
            if i == 2 * n:
                if y == 0:
                    rt = 0
                    h = 0
                    for c in chars(acc, n):
                        h += -1 if c else 1
                        if h == 0:
                            rt += 1
                    allw.setdefault(rt, []).append(acc)
                return
            gen(i + 1, y + 1, acc << 1)
            if y > 0:
                gen(i + 1, y - 1, (acc << 1) | 1)

        gen(0, 0, 0)
        for d in range(0, 25):
            ws = sorted(allw.get(d, []))
            assert len(ws) == count(n, d) == ballot(n, d) == conv_count(n, d), (n, d)
            assert words(n, d) == ws, (n, d)
            for r, w in enumerate(ws):
                assert valid(w, n, d)
                assert rank(w, n, d) == r, (n, d, r)
                assert unrank(n, d, r) == w
                assert nxt(w, n, d) == (ws[r + 1] if r + 1 < len(ws) else None)
    for n in range(0, NMAX + 1):
        for d in range(0, NMAX + 1):
            assert count(n, d) == ballot(n, d) == conv_count(n, d), (n, d)
    print('selfcheck ok')


def class_tallies(n):
    """Exclusive classes over every mask below 2^(2n+1), all d 0..24: (high bit, negative prefix, wrong final height, wrong returns, valid) as cases for all 25 values of d."""
    high = neg = fin = 0
    shape_rets = {}
    for mask in range(1 << (2 * n + 1)):
        if mask >> (2 * n):
            high += 1
            continue
        y = 0
        bad = False
        rt = 0
        for c in chars(mask, n):
            if c:
                if y == 0:
                    bad = True
                    break
                if y == 1:
                    rt += 1
                y -= 1
            else:
                y += 1
        if bad:
            neg += 1
        elif y != 0:
            fin += 1
        else:
            shape_rets[rt] = shape_rets.get(rt, 0) + 1
    shape = sum(shape_rets.values())
    return high * 25, neg * 25, fin * 25, shape * 24, shape, shape_rets


def gold_a(out):
    h = FNV0
    pos = zero = ones = 0
    cs = set()
    for n in range(NMAX + 1):
        for d in range(NMAX + 1):
            c = count(n, d)
            h = mix(mix(mix(h, n), d), c)
            if c:
                pos += 1
                cs.add(c)
                if c == 1:
                    ones += 1
            else:
                zero += 1
    open(out, 'w').write('constexpr u64 kCountDigest = 0x%016xULL;\nconstexpr u32 kPositive = %d, kZero = %d, kDistinct = %d, kOnes = %d;\n' % (h, pos, zero, len(cs), ones))


def gold_u(out):
    """U: n 0..9, digest over the valid words (n, d ascending, numeric order) plus the class tallies."""
    h = FNV0
    th = tn = tf = tw = tv = 0
    words_total = 0
    for n in range(10):
        hi, ne, fi, wr, va, sp = class_tallies(n)
        th += hi
        tn += ne
        tf += fi
        tw += wr
        tv += va
        for d in range(NMAX + 1):
            for w in words(n, d):
                h = mix(mix(mix(h, n), d), w)
                words_total += 1
    open(out, 'w').write('constexpr u64 kUDigest = 0x%016xULL;\nconstexpr u64 kUHigh = %d, kUNeg = %d, kUFin = %d, kUWrong = %d, kUValid = %d, kUWords = %d;\n' % (h, th, tn, tf, tw, tv, words_total))


def b_pairs(limit=300000):
    return [(n, d) for n in range(10, NMAX + 1) for d in range(NMAX + 1) if 1 <= count(n, d) <= limit]


def gold_walk(out, g):
    """B walk group n0..n1: a digest over the words of every B pair in the group."""
    n0, n1 = [int(x) for x in g.split(',')]
    h = FNV0
    tot = 0
    pairs = 0
    for (n, d) in b_pairs():
        if n0 <= n <= n1:
            pairs += 1
            ws = words(n, d)
            assert len(ws) == count(n, d)
            for w in ws:
                h = mix(mix(mix(h, n), d), w)
            tot += len(ws)
    open(out, 'w').write('  {%d, %d, 0x%016xULL, %d, %d},\n' % (n0, n1, h, tot, pairs))


def c_pairs():
    return [(n, d) for n in range(10, NMAX + 1) for d in range(NMAX + 1) if count(n, d) > 300000]


def gold_c(out):
    h = FNV0
    rejt = 0
    ranks = 0
    for (n, d) in c_pairs():
        rks, rej = c_ranks(n, d)
        rejt += rej
        for r in rks:
            w = unrank(n, d, r)
            h = mix(mix(mix(mix(h, n), d), r), w)
            ranks += 1
    open(out, 'w').write('constexpr u64 kCDigest = 0x%016xULL;\nconstexpr u32 kCPairs = %d, kCRanks = %d, kCRej = %d;\n' % (h, len(c_pairs()), ranks, rejt))


D_PAIRS = [(24, 1), (24, 2), (24, 3), (24, 5), (24, 8), (24, 12), (24, 16), (23, 1), (23, 3), (23, 11), (22, 2), (21, 10)]


def gold_d(out, q):
    """Pair q of the D list: a digest per chunk of 1000 ranks (20 chunks), over (n, d, rank, mask, next)."""
    n, d = D_PAIRS[q]
    N = count(n, d)
    rks, rej = d_ranks(n, d, 20000)
    chunks = []
    for c in range(20):
        h = FNV0
        for r in rks[c * 1000:(c + 1) * 1000]:
            w = unrank(n, d, r)
            nx = unrank(n, d, r + 1) if r + 1 < N else 0
            h = mix(mix(mix(mix(mix(h, n), d), r), w), nx)
        chunks.append(h)
    open(out, 'w').write('  {%d, %d, %d, {%s}},\n' % (n, d, rej, ', '.join('0x%016xULL' % c for c in chunks)))


@lru_cache(maxsize=None)
def tail_set(h, U):
    """Return counts that a tail from height h (after a ')') with U ups left can have, from the run counts."""
    return tuple(q for q in range(0, NMAX + 1) if in_down(h, U, q) > 0)


def carry_class(w, n, d):
    """Scan the candidate positions from the right. Returns (carry index j or None, class, anyMore, anyFew, gaps, top8) with the ordered classes
    0 = A0 (accepted at the first candidate), 1 = MIXED, 2 = MORE only, 3 = FEW only. A skipped candidate is FEW when the returns used already exceed d or the tail needs
    fewer than it must have, MORE when the tail needs more than it can hold, a gap when the need is inside the range but not possible."""
    cs = chars(w, n)
    hy = []
    hr = []
    hu = []
    y = 0
    rets = 0
    U = n
    for c in cs:
        hy.append(y)
        hr.append(rets)
        hu.append(U)
        if c:
            if y == 1:
                rets += 1
            y -= 1
        else:
            y += 1
            U -= 1
    more = few = gaps = 0
    first = True
    for j in range(2 * n - 1, -1, -1):
        if cs[j] or hy[j] < 1:
            continue
        used = hr[j] + (1 if hy[j] == 1 else 0)
        S = tail_set(hy[j] - 1, hu[j])
        need = d - used
        if used <= d and need in S:
            cls = 0 if first else (1 if (more and few) else (2 if more else 3))
            return j, cls, more, few, gaps, (j < 8)
        first = False
        if used > d or need < min(S):
            few += 1
        elif need > max(S):
            more += 1
        else:
            gaps += 1
    return None, None, more, few, gaps, False


def e_tallies(pairs):
    t = {'cases': 0, 'nonext': 0, 'cls': [0, 0, 0, 0], 'anyMore': 0, 'anyFew': 0, 'both': 0, 'gaps': 0, 'top8': 0, 'second': 0}
    for (n, d) in pairs:
        ws = words(n, d)
        for idx, w in enumerate(ws):
            j, cls, more, few, gaps, top8 = carry_class(w, n, d)
            if j is None:
                assert idx == len(ws) - 1
                t['nonext'] += 1
                continue
            nx = ws[idx + 1]
            # the carry is the highest bit where the next word differs from the word, and the bits above it agree
            assert (w ^ nx).bit_length() - 1 == 2 * n - 1 - j
            assert (nx >> (2 * n - 1 - j)) & 1 == 1
            t['cases'] += 1
            t['cls'][cls] += 1
            t['anyMore'] += 1 if more else 0
            t['anyFew'] += 1 if few else 0
            t['both'] += 1 if (more and few) else 0
            t['gaps'] += gaps
            t['top8'] += 1 if top8 else 0
            t['second'] += 1 if (nx ^ w) >> (2 * n - 2) else 0
    return t


def gold_e(out, which):
    if which == 'u':
        pairs = [(n, d) for n in range(10) for d in range(NMAX + 1) if count(n, d) > 0]
    else:
        n0, n1 = [int(x) for x in which.split(',')]
        pairs = [p for p in b_pairs() if n0 <= p[0] <= n1]
    t = e_tallies(pairs)
    open(out, 'w').write('  // %s\n  {%d, %d, {%d, %d, %d, %d}, %d, %d, %d, %d, %d, %d},\n' % (which, t['cases'], t['nonext'], t['cls'][0], t['cls'][1], t['cls'][2], t['cls'][3], t['anyMore'], t['anyFew'], t['both'], t['gaps'], t['top8'], t['second']))


if __name__ == '__main__':
    a = sys.argv[1:]
    if a and a[0] == 'selfcheck':
        selfcheck()
    elif a and a[0] == 'gold':
        part, out = a[1], a[2]
        if part == 'a':
            gold_a(out)
        elif part == 'u':
            gold_u(out)
        elif part == 'walk':
            gold_walk(out, a[3])
        elif part == 'c':
            gold_c(out)
        elif part == 'e':
            gold_e(out, a[3])
        elif part == 'd':
            gold_d(out, int(a[3]))
        else:
            sys.exit('unknown part')
    else:
        sys.exit('usage: selfcheck | gold PART OUTFILE [ARGS]')
