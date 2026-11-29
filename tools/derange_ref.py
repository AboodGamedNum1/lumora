#!/usr/bin/env python3
"""Reference for core/derange (stdlib only). Prints golden digests and exact counts for each extent of tests/derange/derange_tests.cpp.

Usage: python3 tools/derange_ref.py [count|e1|e2a|e2b|e3a|e3b|e4|small|classes|bound|all]   (default all)

Digest: word-wise FNV-1a 64 over u64 values: h = ((h ^ x) * 0x100000001B3) mod 2^64, offset 0xCBF29CE484222325.

Independence from the library (which uses a completion table t[m][k] = t[m][k-1] - t[m-1][k-1]):
- Enumeration (e1, e2a, e2b) is a plain depth-first search over values in increasing order: no counting at all.
- Counting is inclusion-exclusion (the sum of (-1)^i n!/i!) and, for ranks, a memoised subset DP: completions(used set) = the sum over the unused
  values that are not the current position. This is a different recurrence from the table.
- Successors use the closed feasibility rule (a suffix of m positions can be completed unless m = 1 and the last value left is n - 1), not a table.
"""
import sys
from math import factorial

M64 = (1 << 64) - 1
FNV_OFF = 0xCBF29CE484222325
FNV_P = 0x100000001B3
NONEXT = M64  # fed into digests for a NoNext


def fnv(h, x):
    return ((h ^ (x & M64)) * FNV_P) & M64


def hx(h):
    return "0x%016X" % h


def d_incl_excl(n):
    return sum((-1) ** i * (factorial(n) // factorial(i)) for i in range(n + 1))


D = [d_incl_excl(n) for n in range(21)]
assert D[:5] == [1, 0, 1, 2, 9] and D[16] == 7697064251745 and D[20] == 895014631192902121


def pack(ds):
    m = 0
    for v in ds:
        m = (m << 4) | v
    return m


def unpack(m, n):
    return [(m >> (4 * (n - 1 - i))) & 15 for i in range(n)]


def dfs(n, lo=None, hi=None):
    """All derangements of n in increasing order (as ints); lo..hi restricts the first value (n >= 1)."""
    d = [0] * n

    def rec(i, used, acc):
        if i == n:
            yield acc
            return
        a, b = 0, n
        if i == 0 and lo is not None:
            a, b = lo, hi + 1
        for v in range(a, b):
            if v != i and not (used >> v) & 1:
                yield from rec(i + 1, used | (1 << v), (acc << 4) | v)

    if n == 0:
        yield 0
        return
    yield from rec(0, 0, 0)


# ---- subset DP (rank / unrank) ----
class Dp:
    def __init__(self, n):
        self.n = n
        self.memo = {}

    def cnt(self, used):
        n = self.n
        if used == (1 << n) - 1:
            return 1
        r = self.memo.get(used)
        if r is None:
            i = bin(used).count("1")
            r = 0
            for v in range(n):
                if v != i and not (used >> v) & 1:
                    r += self.cnt(used | (1 << v))
            self.memo[used] = r
        return r

    def rank(self, ds):
        used = 0
        r = 0
        for i, x in enumerate(ds):
            for v in range(x):
                if v != i and not (used >> v) & 1:
                    r += self.cnt(used | (1 << v))
            used |= 1 << x
        return r

    def unrank(self, r):
        n = self.n
        used = 0
        out = []
        for i in range(n):
            for v in range(n):
                if v != i and not (used >> v) & 1:
                    c = self.cnt(used | (1 << v))
                    if r < c:
                        out.append(v)
                        used |= 1 << v
                        break
                    r -= c
        return out


_dps = {}


def dp(n):
    if n not in _dps:
        _dps[n] = Dp(n)
    return _dps[n]


# ---- successor by the closed feasibility rule ----
def feasible(n, i, used):
    """Can the positions i..n-1 be completed given the used value set (positions 0..i-1 filled)?"""
    m = n - i
    if m <= 0:
        return True
    if m == 1:
        for u in range(n):
            if not (used >> u) & 1:
                return u != n - 1
    return True


def next_ref(ds, n):
    ds = list(ds)
    for p in range(n - 2, -1, -1):
        pre = 0
        for x in ds[:p]:
            pre |= 1 << x
        for v in range(ds[p] + 1, n):
            if v == p or (pre >> v) & 1:
                continue
            used = pre | (1 << v)
            if feasible(n, p + 1, used):
                out = ds[:p] + [v]
                for i in range(p + 1, n):
                    for u in range(n):
                        if u != i and not (used >> u) & 1 and feasible(n, i + 1, used | (1 << u)):
                            out.append(u)
                            used |= 1 << u
                            break
                return out, p
    return None, -1


def rng(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x & M64


def valid_mask(m, n):
    """First-failing-property classification: 'V' valid, else A (high bit), B (value >= n), C (repeat), D (fixed point)."""
    if n < 16 and (m >> (4 * n)) != 0:
        return "A"
    ds = unpack(m, n)
    if any(v >= n for v in ds):
        return "B"
    if len(set(ds)) != n:
        return "C"
    if any(ds[i] == i for i in range(n)):
        return "D"
    return "V"


# ---- extents ----
def run_count():
    h = FNV_OFF
    for n in range(21):
        h = fnv(h, D[n])
    print("count digest", hx(h), "D_16", D[16], "D_20", D[20])


def run_enum(name, ns, lo=None, hi=None):
    h = FNV_OFF
    total = 0
    for n in ns:
        c = 0
        for w in dfs(n, lo, hi):
            h = fnv(h, w)
            c += 1
        total += c
        if lo is None:
            assert c == D[n]
        h = fnv(h, c)
    print(name, "digest", hx(h), "words", total)


def sample_ranks(n):
    Dn = D[n]
    out = [0, 1, 2, Dn - 3, Dn - 2, Dn - 1]
    st = Dn // 30000
    out += [j * st for j in range(30000)]
    x = 0x9E3779B97F4A7C15 ^ n
    for _ in range(20000):
        x = rng(x)
        out.append(x % Dn)
    return out


def run_e3(name, ns):
    h = FNV_OFF
    tot_ranks = tot_succ = 0
    for n in ns:
        dpn = dp(n)
        ranks = sample_ranks(n)
        for r in ranks:
            ds = dpn.unrank(r)
            h = fnv(h, pack(ds))
            tot_ranks += 1
            cur = ds
            for _ in range(30):
                cur, p = next_ref(cur, n)
                if cur is None:
                    h = fnv(h, NONEXT)
                    break
                h = fnv(h, pack(cur))
                tot_succ += 1
        h = fnv(h, len(ranks))
    print(name, "digest", hx(h), "ranks", tot_ranks, "successors", tot_succ)


def run_e4():
    h = FNV_OFF
    steps = 0
    for n in (12, 14, 16):
        dpn = dp(n)
        x = rng(0xE4 ^ n)
        for r in (0, x % D[n], D[n] - 100001):
            cur = dpn.unrank(r)
            h = fnv(h, pack(cur))
            for _ in range(100000):
                cur, p = next_ref(cur, n)
                h = fnv(h, pack(cur))
                steps += 1
            h = fnv(h, dpn.rank(cur))
    print("e4 digest", hx(h), "steps", steps)


def run_small():
    h = FNV_OFF
    tv = ti = 0
    for n in range(6):
        v = 0
        for m in range(16 ** n):
            if valid_mask(m, n) == "V":
                h = fnv(h, m)
                v += 1
        ti += 16 ** n - v
        tv += v
        h = fnv(h, v)
        print("  n=%d masks %d valid %d invalid %d" % (n, 16 ** n, v, 16 ** n - v))
    print("small digest", hx(h), "valid", tv, "invalid", ti)


CLASSES = "ABCD"
ATT = 400


def gen_class(n, c):
    """Return the list of accepted masks (ATT attempts) for class c at n, or None when the class is empty for this n."""
    if (c in "AB") and n == 16:
        return None
    x = 0xC1A55 ^ (n << 8) ^ ord(c)
    out = []
    low_mask = (1 << (4 * n)) - 1
    t = 0
    while len(out) < ATT:
        t += 1
        if c == "A":
            x = rng(x)
            low = x & low_mask
            x = rng(x)
            h = x % ((1 << (64 - 4 * n)) - 1) + 1
            if len(out) % 4 == 3:
                h |= 1 << (63 - 4 * n)
            m = low | (h << (4 * n))
        else:
            ds = []
            if c == "D":
                ds = list(range(n))
                for i in range(n - 1, 0, -1):
                    x = rng(x)
                    j = x % (i + 1)
                    ds[i], ds[j] = ds[j], ds[i]
            else:
                for i in range(n):
                    x = rng(x)
                    ds.append((x & 15) if c == "B" else x % n)
            m = pack(ds)
        if valid_mask(m, n) == c:
            out.append(m)
    return out


def run_classes():
    h = FNV_OFF
    tot = {c: [0, 0] for c in CLASSES}
    print("  n  class attempts distinct")
    for n in range(6, 17):
        for c in CLASSES:
            L = gen_class(n, c)
            if L is None:
                print("  %2d %s 0 0 (empty: %s)" % (n, c, "no bit at 4n or above" if c == "A" else "every 4-bit value is below 16"))
                h = fnv(h, 0)
                continue
            for m in L:
                h = fnv(h, m)
            tot[c][0] += len(L)
            tot[c][1] += len(set(L))
            print("  %2d %s %d %d" % (n, c, len(L), len(set(L))))
    print("classes digest", hx(h), "totals", tot)


def greedy(n, prefix, largest):
    """Complete a prefix with the smallest (or largest) feasible value at every position (closed feasibility rule, no counting)."""
    out = list(prefix)
    used = 0
    for x in out:
        used |= 1 << x
    for i in range(len(out), n):
        rng_ = range(n - 1, -1, -1) if largest else range(n)
        for u in rng_:
            if u != i and not (used >> u) & 1 and feasible(n, i + 1, used | (1 << u)):
                out.append(u)
                used |= 1 << u
                break
    return out


def boundary_words(n):
    """First, second, second last, last derangement, then for p = 0..n-2 the word made of the first derangement up to position p and the largest completion."""
    Dn = D[n]
    first = greedy(n, [], False)
    words = [first]
    nx, _ = next_ref(first, n)
    if nx is not None:
        words.append(nx)
    if Dn >= 2:
        words.append(dp(n).unrank(Dn - 2))
    words.append(greedy(n, [], True))
    for p in range(0, n - 1):
        words.append(greedy(n, first[:p + 1], True))
    return words


def run_bound():
    h = FNV_OFF
    cnt = 0
    piv = {}
    for n in range(2, 17):
        for w in boundary_words(n):
            h = fnv(h, pack(w))
            nx, p = next_ref(w, n)
            h = fnv(h, NONEXT if nx is None else pack(nx))
            if nx is not None:
                piv.setdefault(n, set()).add(p)
            cnt += 1
    print("bound digest", hx(h), "words", cnt)
    print("  pivot positions reached per n:", {n: sorted(s) for n, s in piv.items()})


RUN = {"count": run_count, "e1": lambda: run_enum("e1 (n 0..10)", range(11)),
       "e2a": lambda: run_enum("e2a (n 11, first value 1..5)", [11], 1, 5),
       "e2b": lambda: run_enum("e2b (n 11, first value 6..10)", [11], 6, 10),
       "e3a": lambda: run_e3("e3a (n 12..14)", (12, 13, 14)), "e3b": lambda: run_e3("e3b (n 15..16)", (15, 16)),
       "e4": run_e4, "small": run_small, "classes": run_classes, "bound": run_bound}

if __name__ == "__main__":
    which = sys.argv[1] if len(sys.argv) > 1 else "all"
    for k in (RUN if which == "all" else [which]):
        RUN[k]()
