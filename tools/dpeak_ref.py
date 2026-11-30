#!/usr/bin/env python3
"""Independent reference for core/dpeak (Dyck words of semilength n with exactly k peaks, as u64 masks).
Stdlib only. Method (different from the library table): a word is written as runs u^a1 d^b1 ... u^ak d^bk (every a_i, b_i at least 1, sum of a = sum of b = n, every
partial height at least 0), one run pair per peak. Counts come from the Narayana closed form and, as a second check, from a run DP. Rank and unrank count the completions of a
prefix with that run DP (memoised over (height, ups left, peaks left)), not with a character table that carries the last-character flag. next is unrank(rank + 1).
Layout: '(' is bit 0, ')' is bit 1, bit 2n - 1 is the first character. Usage: python3 tools/dpeak_ref.py selfcheck | gold PART OUTFILE [ARGS]."""
import sys
from functools import lru_cache
from math import comb

M64 = (1 << 64) - 1
FNV0 = 0xcbf29ce484222325
FNVP = 0x100000001b3


def mix(h, x):
    return ((h ^ x) * FNVP) & M64


def narayana(n, k):
    if n == 0:
        return 1 if k == 0 else 0
    if k < 1 or k > n:
        return 0
    return comb(n, k) * comb(n, k - 1) // n


@lru_cache(maxsize=None)
def E(h, U, m):
    """Ways to finish when the next character starts a new up run (or the word ends): height h, U ups left, m peaks left."""
    if m == 0:
        return 1 if (U == 0 and h == 0) else 0
    t = 0
    for a in range(1, U + 1):
        for b in range(1, h + a + 1):
            t += E(h + a - b, U - a, m - 1)
    return t


@lru_cache(maxsize=None)
def in_up(y, U, m):
    """Completions after a '(' at height y (the up run goes on for a' >= 0 more ups, then a down run of b >= 1 closes the peak)."""
    if m == 0:
        return 0
    t = 0
    for a in range(0, U + 1):
        for b in range(1, y + a + 1):
            t += E(y + a - b, U - a, m - 1)
    return t


@lru_cache(maxsize=None)
def in_down(y, U, m):
    """Completions after a ')' (or at the start) at height y: b' >= 0 more downs, then a new up run or the end."""
    return sum(E(y - b, U, m) for b in range(0, y + 1))


def count(n, k):
    return in_down(0, n, k)


def chars(mask, n):
    return [(mask >> (2 * n - 1 - j)) & 1 for j in range(2 * n)]


def valid(mask, n, k):
    if mask >> (2 * n):
        return False
    y = 0
    peaks = 0
    prev = 0
    for c in chars(mask, n):
        if c:
            if y == 0:
                return False
            if prev == 1:
                peaks += 1
            y -= 1
            prev = 0
        else:
            y += 1
            prev = 1
    return y == 0 and peaks == k


def alt_count(y, U, m):
    """Words that take '(' at a position whose prefix is at height y, U ups left before the choice."""
    if U < 1:
        return 0
    return in_up(y + 1, U - 1, m)


def rank(mask, n, k):
    y = 0
    U = n
    m = k
    prev = 0
    r = 0
    for c in chars(mask, n):
        if c:
            r += alt_count(y, U, m)
            if prev == 1:
                m -= 1
            y -= 1
            prev = 0
        else:
            y += 1
            U -= 1
            prev = 1
    return r


def unrank(n, k, rk):
    if rk < 0 or rk >= count(n, k):
        raise ValueError('rank out of range')
    y = 0
    U = n
    m = k
    prev = 0
    mask = 0
    for j in range(2 * n):
        open_ = alt_count(y, U, m)
        if rk < open_:
            y += 1
            U -= 1
            prev = 1
        else:
            rk -= open_
            mask |= 1 << (2 * n - 1 - j)
            if prev == 1:
                m -= 1
            y -= 1
            prev = 0
    return mask


def nxt(mask, n, k):
    r = rank(mask, n, k) + 1
    if r >= count(n, k):
        return None
    return unrank(n, k, r)


def words(n, k):
    """Every valid word, in numeric order, by a depth-first walk pruned with the run counts."""
    out = []

    def go(i, y, U, m, prev, acc):
        if i == 2 * n:
            out.append(acc)
            return
        # '(' first
        if U >= 1 and in_up(y + 1, U - 1, m) > 0:
            go(i + 1, y + 1, U - 1, m, 1, acc << 1)
        if y >= 1:
            m2 = m - 1 if prev == 1 else m
            if m2 >= 0:
                # count of the completion after this ')': in_down(y - 1, U, m2)
                if in_down(y - 1, U, m2) > 0:
                    go(i + 1, y - 1, U, m2, 0, (acc << 1) | 1)

    sys.setrecursionlimit(10000)
    if count(n, k) > 0:
        go(0, 0, n, k, 0, 0)
    return out


def xs(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x & M64


def tri_seed(n, k):
    return (0x9E3779B97F4A7C15 * (n * 64 + k + 1)) & M64 or 1


def seed_c(n, k):
    return tri_seed(n, k) ^ 0x1234567


def seed_d(n, k):
    return tri_seed(n, k) ^ 0x7654321


def c_ranks(n, k, nc=16):
    N = count(n, k)
    rks = [0, N - 1, 1, N - 2]
    seen = set(rks)
    rej = 0
    x = seed_c(n, k)
    while len(rks) < nc:
        x = xs(x)
        v = x % N
        if v in seen:
            rej += 1
            continue
        seen.add(v)
        rks.append(v)
    return rks, rej


def d_ranks(n, k, nd):
    N = count(n, k)
    seen = set()
    rks0, _ = c_ranks(n, k)
    seen.update(rks0)
    x = seed_d(n, k)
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
        # brute force: every Dyck word by plain recursion, peaks counted by scanning
        def gen(i, y, acc):
            if i == 2 * n:
                if y == 0:
                    pk = 0
                    prev = 0
                    for c in chars(acc, n):
                        if c and prev:
                            pk += 1
                        prev = 0 if c else 1
                    allw.setdefault(pk, []).append(acc)
                return
            gen(i + 1, y + 1, acc << 1)
            if y > 0:
                gen(i + 1, y - 1, (acc << 1) | 1)
        gen(0, 0, 0)
        for k in range(0, 21):
            ws = sorted(allw.get(k, []))
            assert len(ws) == count(n, k) == narayana(n, k), (n, k)
            assert words(n, k) == ws, (n, k)
            for r, w in enumerate(ws):
                assert rank(w, n, k) == r, (n, k, r)
                assert unrank(n, k, r) == w
                assert nxt(w, n, k) == (ws[r + 1] if r + 1 < len(ws) else None)
    for n in range(0, 21):
        for k in range(0, 21):
            assert count(n, k) == narayana(n, k), (n, k)
    print('selfcheck ok')


def fnv_words(ws):
    h = FNV0
    for w in ws:
        h = mix(h, w)
    return h


def class_tallies(n):
    """Exclusive classes over every mask below 2^(2n+1), all k 0..20: (high bit, negative prefix, wrong final height, wrong peaks, valid)."""
    high = neg = fin = 0
    shape_peaks = {}
    for mask in range(1 << (2 * n + 1)):
        if mask >> (2 * n):
            high += 1
            continue
        y = 0
        bad = False
        prev = 0
        pk = 0
        for c in chars(mask, n):
            if c:
                if y == 0:
                    bad = True
                    break
                if prev:
                    pk += 1
                y -= 1
                prev = 0
            else:
                y += 1
                prev = 1
        if bad:
            neg += 1
        elif y != 0:
            fin += 1
        else:
            shape_peaks[pk] = shape_peaks.get(pk, 0) + 1
    shape = sum(shape_peaks.values())
    return high * 21, neg * 21, fin * 21, shape * 20, shape, shape_peaks


def gold_a(out):
    h = FNV0
    pos = zero = ones = 0
    cs = set()
    for n in range(21):
        for k in range(21):
            c = count(n, k)
            h = mix(mix(mix(h, n), k), c)
            if c:
                pos += 1
                cs.add(c)
                if c == 1:
                    ones += 1
            else:
                zero += 1
    open(out, 'w').write('constexpr u64 kCountDigest = 0x%016xULL;\nconstexpr u32 kPositive = %d, kZero = %d, kDistinct = %d, kOnes = %d;\n' % (h, pos, zero, len(cs), ones))


def gold_u(out):
    """U: n 0..9, digest over the valid words (n, k ascending, numeric order) plus the class tallies."""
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
        for k in range(21):
            for w in words(n, k):
                h = mix(mix(mix(h, n), k), w)
                words_total += 1
    open(out, 'w').write('constexpr u64 kUDigest = 0x%016xULL;\nconstexpr u64 kUHigh = %d, kUNeg = %d, kUFin = %d, kUWrong = %d, kUValid = %d, kUWords = %d;\n' % (h, th, tn, tf, tw, tv, words_total))


def b_pairs(limit=300000):
    return [(n, k) for n in range(10, 21) for k in range(21) if 1 <= count(n, k) <= limit]


def gold_walk(out, g):
    """B walk groups: n 10..11, n 12, n 13..14, n 15, n 16, n 17..20 style groups are chosen by the caller as n ranges."""
    n0, n1 = [int(x) for x in g.split(',')]
    h = FNV0
    tot = 0
    pairs = 0
    for (n, k) in b_pairs():
        if n0 <= n <= n1:
            pairs += 1
            ws = words(n, k)
            assert len(ws) == count(n, k)
            for w in ws:
                h = mix(mix(mix(h, n), k), w)
            tot += len(ws)
    open(out, 'w').write('  {%d, %d, 0x%016xULL, %d, %d},\n' % (n0, n1, h, tot, pairs))


def c_pairs():
    return [(n, k) for n in range(10, 21) for k in range(21) if count(n, k) > 300000]


def gold_c(out):
    h = FNV0
    rejt = 0
    ranks = 0
    for (n, k) in c_pairs():
        rks, rej = c_ranks(n, k)
        rejt += rej
        for r in rks:
            w = unrank(n, k, r)
            h = mix(mix(mix(mix(h, n), k), r), w)
            ranks += 1
    open(out, 'w').write('constexpr u64 kCDigest = 0x%016xULL;\nconstexpr u32 kCPairs = %d, kCRanks = %d, kCRej = %d;\n' % (h, len(c_pairs()), ranks, rejt))


D_PAIRS = [(20, 10), (20, 11), (20, 9), (20, 12), (20, 8), (20, 13), (19, 10), (19, 9), (19, 11), (19, 8), (19, 12), (18, 9)]


def gold_d(out, q):
    """Pair q of the D list: a digest per chunk of 1000 ranks (20 chunks), over (n, k, rank, mask, next)."""
    n, k = D_PAIRS[q]
    N = count(n, k)
    rks, rej = d_ranks(n, k, 20000)
    chunks = []
    for c in range(20):
        h = FNV0
        for r in rks[c * 1000:(c + 1) * 1000]:
            w = unrank(n, k, r)
            nx = unrank(n, k, r + 1) if r + 1 < N else 0
            h = mix(mix(mix(mix(mix(h, n), k), r), w), nx)
        chunks.append(h)
    open(out, 'w').write('  {%d, %d, %d, {%s}},\n' % (n, k, rej, ', '.join('0x%016xULL' % c for c in chunks)))


@lru_cache(maxsize=None)
def tail_set(h, U):
    """Peak counts that a tail from height h with U ups left (after a ')') can have, from the run counts."""
    return tuple(q for q in range(0, 21) if in_down(h, U, q) > 0)


def carry_class(w, n, k):
    """Scan the candidate positions from the right. Returns (next word or None, class, anyMore, anyFew, gaps, top8) with the ordered classes
    0 = A0 (accepted at the first candidate), 1 = MIXED, 2 = MORE only, 3 = FEW only."""
    cs = chars(w, n)
    hy = []
    hp = []
    hf = []
    hu = []
    y = 0
    peaks = 0
    f = 0
    U = n
    for c in cs:
        hy.append(y)
        hp.append(peaks)
        hf.append(f)
        hu.append(U)
        if c:
            if f:
                peaks += 1
            y -= 1
            f = 0
        else:
            y += 1
            U -= 1
            f = 1
    more = few = gaps = 0
    first = True
    for j in range(2 * n - 1, -1, -1):
        if cs[j] or hy[j] < 1:
            continue
        used = hp[j] + hf[j]
        S = tail_set(hy[j] - 1, hu[j])
        need = k - used
        if used <= k and need in S:
            cls = 0 if first else (1 if (more and few) else (2 if more else 3))
            nx = unrank(n, k, rank(w, n, k) + 1)
            return nx, cls, more, few, gaps, (j < 8)
        first = False
        if used > k or need < min(S):
            few += 1
        elif need > max(S):
            more += 1
        else:
            gaps += 1
    return None, None, more, few, gaps, False


def e_tallies(pairs):
    t = {'cases': 0, 'nonext': 0, 'cls': [0, 0, 0, 0], 'anyMore': 0, 'anyFew': 0, 'both': 0, 'gaps': 0, 'top8': 0, 'second': 0}
    for (n, k) in pairs:
        ws = words(n, k)
        for idx, w in enumerate(ws):
            nx, cls, more, few, gaps, top8 = carry_class(w, n, k)
            if nx is None:
                assert idx == len(ws) - 1
                t['nonext'] += 1
                continue
            assert nx == ws[idx + 1]
            t['cases'] += 1
            t['cls'][cls] += 1
            t['anyMore'] += 1 if more else 0
            t['anyFew'] += 1 if few else 0
            t['both'] += 1 if (more and few) else 0
            t['gaps'] += gaps
            t['top8'] += 1 if top8 else 0
            cs = chars(w, n)
            # the carry sits at the second character from the left (the first is always '(' at height 0)
            t['second'] += 1 if (nx ^ w) >> (2 * n - 2) else 0
    return t


def gold_e(out, which):
    if which == 'u':
        pairs = [(n, k) for n in range(10) for k in range(21) if count(n, k) > 0]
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
