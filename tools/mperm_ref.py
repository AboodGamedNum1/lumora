#!/usr/bin/env python3
"""Reference for core/mperm (stdlib only). Prints golden FNV-1a 64 digests and exact counts for each extent of tests/mperm/mperm_tests.cpp.

Usage: python3 tools/mperm_ref.py [e1|e2|e2l|e3|e4|small|inv|top|all]   (default all)

Independence: the successor/enumeration paths (e2, e2l successors, e4) use a swap-and-reverse next-permutation on a list of letters: no counting, no ranking.
The rank/unrank path for large M (e2l, e3 and the first word of e4 chains) uses the counting identity (words starting with letter s = M_rem * rem[s] / n_rem),
the same idea as the library, so those digests prove agreement with the identity and with the successor chain, not an independent derivation of the identity.
The e2 digest (exhaustive, M at most 500) is independent: its words come from next-permutation only, and the test checks rank and unrank against the position.
"""
import sys
from math import factorial

MASK64 = (1 << 64) - 1
FNV_OFF = 0xCBF29CE484222325
FNV_PRIME = 0x100000001B3
T_EXH = 500      # exhaustive extent: M <= T_EXH
T_LIGHT = 3000   # light extent: T_EXH < M <= T_LIGHT
Q_E3 = 4000      # per (k, n) group quota for the E3 stride
F = [factorial(i) for i in range(21)]


class Fnv:
    __slots__ = ("h",)

    def __init__(self):
        self.h = FNV_OFF

    def u(self, v):
        h = self.h
        for b in (v & MASK64).to_bytes(8, "little"):
            h = ((h ^ b) * FNV_PRIME) & MASK64
        self.h = h

    def hex(self):
        return "0x%016X" % self.h


def multinomial(c):
    r = F[sum(c)]
    for x in c:
        r //= F[x]
    return r


def vectors():
    """Canonical order: k = 1..8, counts lexicographic (first count ascending), each 0..20, total at most 20."""
    for k in range(1, 9):
        cur = [0] * k

        def rec(i, left):
            if i == k:
                yield tuple(cur)
                return
            for x in range(left + 1):
                cur[i] = x
                yield from rec(i + 1, left - x)

        yield from rec(0, 20)


def word_mask(d):
    w = 0
    for x in d:
        w = (w << 3) | x
    return w


def next_perm(d):
    """In-place swap-and-reverse next permutation of a list. False when d is the last arrangement."""
    n = len(d)
    i = n - 2
    while i >= 0 and d[i] >= d[i + 1]:
        i -= 1
    if i < 0:
        return False
    j = n - 1
    while d[j] <= d[i]:
        j -= 1
    d[i], d[j] = d[j], d[i]
    d[i + 1:] = d[i + 1:][::-1]
    return True


def first_word(c):
    return [s for s in range(len(c)) for _ in range(c[s])]


def unrank_digits(c, r):
    rem = list(c)
    m = multinomial(c)
    assert 0 <= r < m
    nrem = sum(c)
    out = []
    for _ in range(sum(c)):
        for s in range(len(rem)):
            w = m * rem[s] // nrem
            assert m * rem[s] % nrem == 0
            if r < w:
                break
            r -= w
        out.append(s)
        m = w
        rem[s] -= 1
        nrem -= 1
    return out


def rank_digits(c, d):
    rem = list(c)
    m = multinomial(c)
    nrem = sum(c)
    r = 0
    for x in d:
        sm = sum(rem[:x])
        r += m * sm // nrem
        m = m * rem[x] // nrem
        rem[x] -= 1
        nrem -= 1
    return r


def lcg(x):
    return (x * 6364136223846793005 + 1442695040888963407) & MASK64


def seeded_ranks(idx, m, count):
    x = (0x9E3779B97F4A7C15 * (idx + 1)) & MASK64
    out = []
    for _ in range(count):
        x = lcg(x)
        out.append((x >> 11) % m)
    return out


def e1():
    h = Fnv()
    n = 0
    for v in vectors():
        h.u(multinomial(v))
        n += 1
    print("E1 vectors", n, "digest", h.hex())


def e2():
    h = Fnv()
    nv = nw = 0
    for v in vectors():
        m = multinomial(v)
        if m > T_EXH:
            continue
        nv += 1
        h.u(m)
        d = first_word(v)
        cnt = 0
        while True:
            h.u(word_mask(d))
            cnt += 1
            if not next_perm(d):
                break
        assert cnt == m
        nw += cnt
    print("E2 exhaustive M<=%d: vectors %d words %d digest %s" % (T_EXH, nv, nw, h.hex()))


def e2l():
    h = Fnv()
    nv = 0
    for idx, v in enumerate(vectors()):
        m = multinomial(v)
        if m <= T_EXH or m > T_LIGHT:
            continue
        nv += 1
        h.u(idx)
        h.u(m)
        for r in [0, 1, m - 2, m - 1] + seeded_ranks(idx, m, 4):
            d = unrank_digits(v, r)
            assert rank_digits(v, d) == r
            h.u(r)
            h.u(word_mask(d))
    print("E2 light %d<M<=%d: vectors %d ranks/vector 8 digest %s" % (T_EXH, T_LIGHT, nv, h.hex()))


def e3_selection():
    g = {}
    for v in vectors():
        if multinomial(v) > T_LIGHT:
            key = (len(v), sum(v))
            g[key] = g.get(key, 0) + 1
    return g


def forced_vectors():
    return [(10, 10), (3, 3, 3, 3, 3, 3, 2), (4, 4, 4, 4, 4), (2,) * 8, (5, 5, 5, 5), (2, 2, 2, 2, 3, 3, 3, 3)]


E3_PARTS = 3


def e3():
    """The selected vectors are dealt to E3_PARTS test cases in turn (the j-th selected vector goes to part j mod 3); each part has its own digest."""
    g = e3_selection()
    stride = {key: max(1, n // Q_E3) for key, n in g.items()}
    forced = set(forced_vectors())
    ordv = {}
    hs = [Fnv() for _ in range(E3_PARTS)]
    nsel = 0
    per = {}
    nforced_extra = 0
    cnt = [0] * E3_PARTS
    for idx, v in enumerate(vectors()):
        m = multinomial(v)
        if m <= T_LIGHT:
            continue
        key = (len(v), sum(v))
        j = ordv.get(key, 0)
        ordv[key] = j + 1
        pick = (j % stride[key] == 0)
        if not pick and v in forced:
            pick = True
            nforced_extra += 1
        if not pick:
            continue
        part = nsel % E3_PARTS
        nsel += 1
        cnt[part] += 1
        per[key] = per.get(key, 0) + 1
        h = hs[part]
        h.u(idx)
        h.u(m)
        for r in [0, 1, 2, m - 3, m - 2, m - 1] + seeded_ranks(idx, m, 10):
            d = unrank_digits(v, r)
            h.u(r)
            h.u(word_mask(d))
    print("E3 M>%d: vectors available %d, selected %d (forced extras %d), min per (k,n) pair %d over %d pairs" % (
        T_LIGHT, sum(g.values()), nsel, nforced_extra, min(per.values()), len(per)))
    for p in range(E3_PARTS):
        print("E3 part %d: vectors %d digest %s" % (p, cnt[p], hs[p].hex()))


CHAIN = 100000


def e4():
    h = Fnv()
    nch = 0
    for ci, v in enumerate(forced_vectors()):
        m = multinomial(v)
        x = lcg((0xC0FFEE + ci) & MASK64)
        mid = (x >> 11) % (m - CHAIN)
        for start in (0, mid, m - 1 - CHAIN):
            d = unrank_digits(v, start)
            h.u(start)
            for i in range(CHAIN + 1):
                h.u(word_mask(d))
                if i < CHAIN:
                    assert next_perm(d)
            nch += 1
        # the chain that ends at M-1 must be at the last word: one more step must fail
        assert not next_perm(d)
    print("E4 chains %d (3 per vector, %d steps each) digest %s" % (nch, CHAIN, h.hex()))


def digits_of(mask, n):
    return [(mask >> (3 * (n - 1 - i))) & 7 for i in range(n)]


def valid_mask(mask, c):
    n = sum(c)
    k = len(c)
    if mask >> (3 * n):
        return False
    d = digits_of(mask, n)
    return all(x < k for x in d) and all(d.count(s) == c[s] for s in range(k))


def small():
    h = Fnv()
    nv = 0
    tv = ti = 0
    for v in vectors():
        n = sum(v)
        if n > 4:
            continue
        nv += 1
        nvalid = 0
        for mask in range(8 ** n):
            if valid_mask(mask, v):
                nvalid += 1
        assert nvalid == multinomial(v)
        h.u(nvalid)
        h.u(8 ** n - nvalid)
        tv += nvalid
        ti += 8 ** n - nvalid
        for mask in range(8 ** n):
            if valid_mask(mask, v):
                h.u(mask)
    print("SMALL vectors %d valid masks %d invalid masks %d digest %s" % (nv, tv, ti, h.hex()))


CLS = {"A": 1, "B": 2, "C0": 3, "C": 4}
NCASE = 240


def classify(mask, c):
    """First failing property. None when the mask is valid."""
    n = sum(c)
    k = len(c)
    if mask >> (3 * n):
        return "A"
    d = digits_of(mask, n)
    if any(x >= k for x in d):
        return "B"
    if all(d.count(s) == c[s] for s in range(k)):
        return None
    return "C0" if mask == 0 else "C"


class Draw:
    def __init__(self, s):
        self.s = s & MASK64

    def __call__(self):
        self.s = lcg(self.s)
        return self.s >> 33


def make_word(n, k, dr):
    cnt = [0] * k
    for _ in range(n):
        cnt[dr() % k] += 1
    d = first_word(cnt)
    for i in range(n - 1, 0, -1):
        j = dr() % (i + 1)
        d[i], d[j] = d[j], d[i]
    return cnt, d


def inv_cases(n, t):
    """Yields (mask, counts) attempts of one case, in a fixed order."""
    dr = Draw(0x1000 * n + t + 1)
    k = 1 + (t % 8)
    cnt, d = make_word(n, k, dr)
    w = word_mask(d)
    out = []
    p = 3 * n + dr() % (64 - 3 * n)
    out.append(w | (1 << p))
    p = 60 + dr() % 4
    out.append(w | (1 << p))
    if k < 8:
        pos = dr() % n
        L = k + dr() % (8 - k)
        e = list(d)
        e[pos] = L
        out.append(word_mask(e))
    out.append(0)
    if k >= 2:
        pos = dr() % n
        L = dr() % (k - 1)
        if L >= d[pos]:
            L += 1
        e = list(d)
        e[pos] = L
        out.append(word_mask(e))
    _, d2 = make_word(n, k, dr)
    out.append(word_mask(d2))
    return cnt, out


def inv():
    h = Fnv()
    tot = {c: [0, 0] for c in CLS}
    rows = []
    nvalid_skipped = 0
    for n in range(5, 21):
        sets = {c: [] for c in CLS}
        for t in range(NCASE):
            cnt, masks = inv_cases(n, t)
            for m in masks:
                c = classify(m, cnt)
                if c is None:
                    nvalid_skipped += 1
                    continue
                sets[c].append(m)
                h.u(m)
                h.u(CLS[c])
        row = []
        for c in CLS:
            a = len(sets[c])
            dd = len(set(sets[c]))
            tot[c][0] += a
            tot[c][1] += dd
            row.append("%s %d/%d" % (c, a, dd))
        rows.append("n=%d %s" % (n, "  ".join(row)))
    print("INV (attempts/distinct per class and n) digest %s; valid masks skipped %d" % (h.hex(), nvalid_skipped))
    for r in rows:
        print("   ", r)
    print("    totals", {c: tuple(v) for c, v in tot.items()})


def top():
    g = {}
    for v in vectors():
        n = sum(v)
        if n >= 2:
            g[n] = g.get(n, 0) + 1
    stride = {n: max(1, c // 1000) for n, c in g.items()}
    seen = {}
    h = Fnv()
    nsel = 0
    att = 0
    dist = set()
    nlast = 0
    for idx, v in enumerate(vectors()):
        n = sum(v)
        if n < 2:
            continue
        j = seen.get(n, 0)
        seen[n] = j + 1
        if j % stride[n]:
            continue
        nsel += 1
        dr = Draw(0xABCDEF * (idx + 1))
        k = len(v)
        d = first_word(v)
        for i in range(n - 1, 0, -1):
            jj = dr() % (i + 1)
            d[i], d[jj] = d[jj], d[i]
        for pl in range(1, min(3, n) + 1):
            pre = d[:pl]
            rest = list(v)
            for x in pre:
                rest[x] -= 1
            desc = [s for s in range(k - 1, -1, -1) for _ in range(rest[s])]
            wd = pre + desc
            w = word_mask(wd)
            att += 1
            dist.add((idx, w))
            e = list(wd)
            if next_perm(e):
                x = word_mask(e)
                assert rank_digits(v, e) == rank_digits(v, wd) + 1
            else:
                x = MASK64
                nlast += 1
            h.u(w)
            h.u(x)
    print("TOP vectors %d attempts %d distinct %d (last words, NoNext: %d) digest %s" % (nsel, att, len(dist), nlast, h.hex()))
    print("    vectors with total n:", {n: g[n] for n in sorted(g)})


def main():
    modes = sys.argv[1:] or ["all"]
    fns = {"e1": e1, "e2": e2, "e2l": e2l, "e3": e3, "e4": e4, "small": small, "inv": inv, "top": top}
    for m in modes:
        if m == "all":
            for f in fns.values():
                f()
        else:
            fns[m]()


if __name__ == "__main__":
    main()
