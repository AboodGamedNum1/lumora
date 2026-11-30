#!/usr/bin/env python3
"""Independent reference for core/bcomp (bounded composition ranking). Exact Python integers, no shared code with the library.

Methods used here (none of them is the library's sliding-window table):
  count   closed form by inclusion-exclusion over the parts above m: C(n,k,m) = sum_i (-1)^i C(k,i) C(n-k-i*m+k-1, k-1) (exact big integers, no wrap).
  list    a plain recursive generator in lexicographic order (small and walk extents) and a brute force over itertools.product (self check only).
  unrank  lexicographic counting with the closed-form counts and a bisect over cumulative block sizes.
  rank    the same counting, summed over smaller values.
  next    a plain odometer: try to raise the rightmost position by 1 and test the feasibility of the sum with explicit bounds, then fill the rest with the smallest feasible values by search.
Digests are FNV-1a 64 over bytes. Usage: bcomp_ref.py selfcheck | gold [OUTDIR] | classes
"""
import sys, os, json, itertools, bisect
from math import comb
M64 = (1 << 64) - 1
FNV0 = 0xcbf29ce484222325
FNVP = 0x100000001b3
LIM_B = 2000        # walk extent: every triple with 1 <= count <= LIM_B
NC = 6              # sampled ranks per triple above LIM_B
ND_TRIPLES = [(64, 32, 64), (64, 31, 64), (64, 33, 64), (64, 30, 64), (64, 34, 64), (64, 28, 64),
              (64, 36, 64), (64, 24, 64), (64, 40, 64), (63, 32, 64), (63, 31, 64), (62, 31, 64)]
ND_RANKS = 20000
STEP_B = 32         # B round trips at index 0, count-1 and every STEP_B-th index


def fnv(h, data):
    for b in data:
        h = ((h ^ b) * FNVP) & M64
    return h


def le8(x):
    return x.to_bytes(8, 'little')


def cnt(n, k, m):
    if k == 0:
        return 1 if n == 0 else 0
    if n < k:
        return 0
    big_n = n - k
    s = 0
    for i in range(k + 1):
        t = big_n - i * m
        if t < 0:
            break
        term = comb(k, i) * comb(t + k - 1, k - 1)
        s += -term if i & 1 else term
    return s


def gen_all(n, k, m):
    """All compositions in lexicographic order (recursive generator)."""
    if k == 0:
        if n == 0:
            yield ()
        return
    for v in range(1, min(m, n) + 1):
        rest = n - v
        if k - 1 <= rest <= (k - 1) * m:
            for tail in gen_all(rest, k - 1, m):
                yield (v,) + tail


def brute(n, k, m):
    return [p for p in itertools.product(range(1, m + 1), repeat=k) if sum(p) == n]


class Counter:
    """Closed-form counts for one m, with cumulative block sizes cached for the unrank bisect."""
    def __init__(self, m):
        self.m = m
        self.cc = [[cnt(s, j, m) for s in range(65)] for j in range(65)]
        self.cum = {}

    def cumlist(self, r, rem):
        key = (r, rem)
        v = self.cum.get(key)
        if v is None:
            acc = 0
            v = []
            for u in range(1, min(self.m, rem) + 1):
                acc += self.cc[r - 1][rem - u]
                v.append(acc)
            self.cum[key] = v
        return v

    def unrank(self, n, k, rank):
        assert 0 <= rank < self.cc[k][n]
        out = []
        rem = n
        for i in range(k):
            cl = self.cumlist(k - i, rem)
            idx = bisect.bisect_right(cl, rank)
            if idx > 0:
                rank -= cl[idx - 1]
            out.append(idx + 1)
            rem -= idx + 1
        return out

    def rank(self, parts, n):
        k = len(parts)
        rank = 0
        rem = n
        for i, p in enumerate(parts):
            for v in range(1, p):
                if v <= rem:
                    rank += self.cc[k - i - 1][rem - v]
            rem -= p
        return rank


def odometer_next(parts, n, m):
    """Plain successor: raise the rightmost position that can be raised by 1 with a feasible rest, then the smallest feasible fill."""
    k = len(parts)
    for i in range(k - 1, -1, -1):
        v = parts[i] + 1
        if v > m:
            continue
        prefix = sum(parts[:i]) + v
        rest = k - i - 1
        if prefix + rest <= n <= prefix + rest * m:
            out = list(parts[:i]) + [v]
            tot = prefix
            for j in range(i + 1, k):
                left = k - j - 1
                w = 1
                while not (tot + w + left <= n <= tot + w + left * m):
                    w += 1
                out.append(w)
                tot += w
            return out
    return None


def xorshift(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x


def seed_for(n, k, m, salt):
    s = (((n + 1) | ((k + 1) << 8) | (m << 16) | (salt << 24)) * 0x9E3779B97F4A7C15) & M64
    x = s ^ 0x2545F4914F6CDD1D
    x = xorshift(x)
    x = xorshift(x)
    return x


def c_ranks(n, k, m, c):
    """The NC ranks of extent C for one triple: 0, c-1, 1, c-2, then draws that differ from all earlier ones. Returns (ranks, rejected draws)."""
    ranks = [0, c - 1, 1, c - 2]
    x = seed_for(n, k, m, 1)
    rej = 0
    while len(ranks) < NC:
        x = xorshift(x)
        r = x % c
        if r in ranks:
            rej += 1
        else:
            ranks.append(r)
    return ranks, rej


def d_ranks(n, k, m, c):
    used = set(c_ranks(n, k, m, c)[0])
    x = seed_for(n, k, m, 2)
    out = []
    rej = 0
    while len(out) < ND_RANKS:
        x = xorshift(x)
        r = x % c
        if r in used:
            rej += 1
        else:
            used.add(r)
            out.append(r)
    return out, rej


def feed_sample(h, ctr, n, k, c, r):
    a = ctr.unrank(n, k, r)
    h = fnv(h, a)
    if r < c - 1:
        nx = odometer_next(a, n, ctr.m)
        assert nx is not None
        h = fnv(h, nx)
    else:
        assert odometer_next(a, n, ctr.m) is None
        h = fnv(h, b'\x00')
    return h


def per_m(m):
    ctr = Counter(m)
    res = {'m': m}
    # A: all counts
    h = FNV0
    pos = zero = 0
    for k in range(65):
        for n in range(65):
            c = ctr.cc[k][n]
            h = fnv(h, le8(c))
            if c:
                pos += 1
            else:
                zero += 1
    res['A'] = h
    res['pos'] = pos
    res['zero'] = zero
    # B: walks
    hb = FNV0
    btri = bcomp = brt = 0
    hist = [0] * 64   # hist[p]: walk steps whose first changed position is p
    for k in range(65):
        for n in range(65):
            c = ctr.cc[k][n]
            if 1 <= c <= LIM_B:
                btri += 1
                hb = fnv(hb, bytes((n, k, m)))
                idx = 0
                prev = None
                for p in gen_all(n, k, m):
                    hb = fnv(hb, bytes(p))
                    if idx % STEP_B == 0 or idx == c - 1:
                        brt += 1
                        assert ctr.unrank(n, k, idx) == list(p)
                        assert ctr.rank(list(p), n) == idx
                    if prev is not None:
                        assert odometer_next(list(prev), n, m) == list(p)
                        hist[next(q for q in range(k) if prev[q] != p[q])] += 1
                    prev = p
                    idx += 1
                assert idx == c
                assert odometer_next(list(prev), n, m) is None
                bcomp += c
    res['B'] = hb
    res['btri'] = btri
    res['bcomp'] = bcomp
    res['brt'] = brt
    res['hist'] = hist
    # C: sampled ranks
    hc = FNV0
    ctri = crej = 0
    for k in range(65):
        for n in range(65):
            c = ctr.cc[k][n]
            if c > LIM_B:
                ctri += 1
                ranks, rej = c_ranks(n, k, m, c)
                crej += rej
                hc = fnv(hc, bytes((n, k, m)))
                for r in ranks:
                    hc = feed_sample(hc, ctr, n, k, c, r)
    res['C'] = hc
    res['ctri'] = ctri
    res['crej'] = crej
    return res


def gold_d():
    out = []
    ctr = Counter(64)
    for (n, k, m) in ND_TRIPLES:
        c = ctr.cc[k][n]
        assert m == 64 and c > 10 ** 15 and c > LIM_B
        ranks, rej = d_ranks(n, k, m, c)
        h = fnv(FNV0, bytes((n, k, m)))
        for r in ranks:
            h = feed_sample(h, ctr, n, k, c, r)
        # no overlap with the C ranks of the same triple
        assert not (set(ranks) & set(c_ranks(n, k, m, c)[0])) and len(set(ranks)) == ND_RANKS
        out.append({'n': n, 'k': k, 'm': m, 'count': c, 'digest': h, 'rej': rej})
    return out


def classes():
    zk0 = znk = znm = 0
    pk0 = pk = 0
    for m in range(1, 65):
        for k in range(65):
            for n in range(65):
                c = cnt(n, k, m)
                if k == 0:
                    if n == 0:
                        pk0 += 1
                    else:
                        zk0 += 1
                elif n < k:
                    assert c == 0
                    znk += 1
                elif n > k * m:
                    assert c == 0
                    znm += 1
                else:
                    assert c > 0
                    pk += 1
    return {'pos_k0': pk0, 'pos_k>0': pk, 'zero_k0_n>0': zk0, 'zero_n<k': znk, 'zero_n>km': znm}


def selfcheck():
    for m in range(1, 7):
        ctr = Counter(m)
        for k in range(0, 7):
            for n in range(0, 15):
                lst = [list(p) for p in brute(n, k, m)]
                assert cnt(n, k, m) == len(lst), (n, k, m)
                assert [list(p) for p in gen_all(n, k, m)] == lst
                for i, p in enumerate(lst):
                    assert ctr.unrank(n, k, i) == p
                    assert ctr.rank(p, n) == i
                    nx = odometer_next(p, n, m)
                    assert nx == (lst[i + 1] if i + 1 < len(lst) else None)
    # header examples
    ex = [(0, 0, 1, 1), (5, 0, 3, 0), (4, 2, 3, 3), (6, 3, 3, 7), (5, 3, 2, 3), (7, 2, 3, 0), (8, 8, 1, 1), (9, 3, 9, 28), (10, 4, 4, 44),
          (12, 5, 3, 30), (20, 6, 5, 1506), (40, 20, 3, 377379369), (64, 1, 64, 1), (64, 1, 63, 0), (64, 2, 63, 63), (64, 10, 10, 271421810),
          (64, 16, 64, 122131734269895), (64, 32, 2, 1), (64, 32, 64, 916312070471295267), (64, 64, 64, 1)]
    for n, k, m, c in ex:
        assert cnt(n, k, m) == c, (n, k, m)
    mx = max(cnt(n, k, m) for m in (1, 2, 3, 63, 64) for k in range(65) for n in range(65))
    assert mx == comb(63, 31) == 916312070471295267
    c10 = Counter(4)
    assert c10.rank([2, 1, 3, 4], 10) == 10 and c10.unrank(10, 4, 22) == [3, 1, 2, 4]
    assert Counter(5).unrank(20, 6, 100) == [1, 4, 5, 1, 5, 4] and Counter(5).rank([3, 3, 3, 3, 4, 4], 20) == 547
    assert Counter(10).unrank(64, 10, 200000000) == [9, 3, 6, 5, 8, 9, 3, 4, 8, 9]
    assert Counter(3).unrank(40, 20, 100000000) == [1, 3, 2, 2, 1, 1, 3, 3, 3, 1, 2, 2, 3, 2, 3, 2, 3, 1, 1, 1]
    print('selfcheck ok')


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    if sys.argv[1] == 'selfcheck':
        selfcheck()
    elif sys.argv[1] == 'classes':
        print(json.dumps(classes()))
    elif sys.argv[1] == 'gold':
        out = sys.argv[2] if len(sys.argv) > 2 else '.'
        os.makedirs(out, exist_ok=True)
        for m in range(1, 65):
            f = os.path.join(out, 'm%02d.json' % m)
            if not os.path.exists(f):
                r = per_m(m)
                with open(f + '.tmp', 'w') as fh:
                    json.dump(r, fh)
                os.rename(f + '.tmp', f)
                print('m', m, 'done', flush=True)
        f = os.path.join(out, 'd.json')
        if not os.path.exists(f):
            with open(f, 'w') as fh:
                json.dump(gold_d(), fh)
            print('d done', flush=True)


if __name__ == '__main__':
    main()
