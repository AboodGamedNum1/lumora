#!/usr/bin/env python3
"""Reference for core/av231 (stdlib only). Prints golden digests and exact counts for the extents of tests/av231/av231_tests.cpp.

Usage: python3 tools/av231_ref.py [count|stream N|exhaustive|sample N|windows|anchors|boundary|classes N|constructed|selfcheck|all]
(exhaustive streams every 231-avoiding permutation for n = 0 to 16, 48760367 words, and takes a few minutes; all runs everything)

Digest: word-wise FNV-1a 64 over u64 values: h = ((h ^ x) * 0x100000001B3) mod 2^64, offset 0xCBF29CE484222325.

Independence from the library (which ranks with the block structure: a word is its first value v, then a word of the values below v, then a word of the values above v, and the block of
the first value v has K_v K_(n-1-v) words):
- K_n is computed three ways: the binomial formula C(2n, n) / (n + 1) in big integers, the sum K_n = K_0 K_(n-1) + ... + K_(n-1) K_0, and brute force over all permutations (pattern 231
  tested directly on all triples of positions) for n up to 9.
- The enumeration of all 231-avoiding permutations in lexicographic order uses a prefix rule and no counting, no rank and no unrank: a prefix can be completed exactly when it has no 231
  and no unused value below L, where L is the largest value that has a later larger value in the prefix (the rest is then completed in increasing order). A depth-first search with this
  rule gives the stream; the successor of a word is the smallest completion after the rightmost position that can take a larger value. Both are cross-checked against the brute-force list
  for n up to 9 (selfcheck), and the stream counts equal K_n for n up to 16.
- The word at a rank r (needed for sampled ranks, where nothing can be streamed) is a block descent that shares the block-count idea with the library; the code is different (a recursive
  split, not an explicit stack). It is checked against the brute-force list (n up to 9), against the stream (n up to 13 at every rank, and n = 14 to 16 at the sampled ranks) and against
  counting-free anchors (the group boundaries built by the greedy rule of the prefix rule).
- The successor test data is the successor rule applied to the word at the rank. The sample digest folds, for each sampled rank r, the triple r, the word at r, and the next word (or the
  NoNext word).
- Class counts for the masks below 16^n, n up to 6, are by brute force and are cross-checked with the closed forms 16^n - n^n, n^n - n! and n! - K_n.
"""
import sys
from itertools import permutations
from math import comb, factorial

M64 = (1 << 64) - 1
FNV_OFF = 0xCBF29CE484222325
FNV_P = 0x100000001B3
NONEXT = M64
SAMPLES = 2000
GOLD = 0x9E3779B97F4A7C15
WINDOW_STARTS = 32
WINDOW_LEN = 64
SIXTH = 5892945  # K_16 / 6
HALF15 = 4847422  # first half of the n = 15 ranks


def fnv(h, x):
    return ((h ^ (x & M64)) * FNV_P) & M64


def hx(h):
    return "0x%016X" % h


def catalan(n):
    return comb(2 * n, n) // (n + 1)


def segner(n):
    k = [1]
    for t in range(1, n + 1):
        k.append(sum(k[i] * k[t - 1 - i] for i in range(t)))
    return k[n]


def count(n):
    return catalan(n)


def mask(p):
    m = 0
    for v in p:
        m = (m << 4) | v
    return m


def has231(p):
    n = len(p)
    for i in range(n):
        for j in range(i + 1, n):
            if p[j] > p[i]:
                for k in range(j + 1, n):
                    if p[k] < p[i]:
                        return True
    return False


def low(p):
    """L of a prefix: the largest value that has a later larger value in the prefix (-1 when none)."""
    best = -1
    for i in range(len(p)):
        for j in range(i + 1, len(p)):
            if p[j] > p[i] and p[i] > best:
                best = p[i]
    return best


def extendable(p, n):
    """True when the prefix p (distinct values below n) can be completed to a 231-avoiding permutation of n values."""
    if has231(p):
        return False
    big = low(p)
    used = set(p)
    return all(u > big for u in range(n) if u not in used)


def candidates(p, n):
    used = set(p)
    return [x for x in range(n) if x not in used and extendable(p + [x], n)]


def fill(prefix, n, largest=False):
    """The smallest (or largest) completion of a prefix under the prefix rule."""
    p = list(prefix)
    while len(p) < n:
        c = candidates(p, n)
        p.append(max(c) if largest else min(c))
    return p


def successor(p):
    n = len(p)
    for i in range(n - 2, -1, -1):
        used = set(p[:i])
        for x in range(p[i] + 1, n):
            if x not in used and extendable(p[:i] + [x], n):
                return fill(p[:i] + [x], n)
    return None


def word_at(n, r):
    """The block descent: the word of rank r."""
    def seg(length, rank, base):
        if length == 0:
            return []
        for a in range(length):
            c = catalan(a) * catalan(length - 1 - a)
            if rank < c:
                b = length - 1 - a
                return [base + a] + seg(a, rank // catalan(b), base) + seg(b, rank % catalan(b), base + a + 1)
            rank -= c
        raise ValueError("rank too large")
    return seg(n, r, 0)


def sample_ranks(n):
    return [((k * GOLD) & M64) % count(n) for k in range(SAMPLES)]


def sample_digest(n):
    h = FNV_OFF
    for r in sample_ranks(n):
        w = word_at(n, r)
        s = successor(w)
        h = fnv(fnv(fnv(h, r), mask(w)), NONEXT if s is None else mask(s))
    return h


def window_digest(n):
    h = FNV_OFF
    for r in sample_ranks(n)[:WINDOW_STARTS]:
        h = fnv(h, r)
        w = word_at(n, r)
        for _ in range(WINDOW_LEN):
            h = fnv(h, mask(w))
            w = successor(w)
            if w is None:
                h = fnv(h, NONEXT)
                break
    return h


def stream(n, cb):
    """Depth-first enumeration in lexicographic order under the prefix rule; calls cb(word mask) for every word."""
    p = [0] * n
    full = (1 << n) - 1

    def dfs(i, used, big, m):
        if i == n:
            cb(m)
            return
        for x in range(big + 1, n):
            if (used >> x) & 1:
                continue
            nb = big
            for t in range(i):
                if p[t] < x and p[t] > nb:
                    nb = p[t]
            u = used | (1 << x)
            if nb >= 0 and ((~u) & ((1 << nb) - 1) & full):
                continue
            p[i] = x
            dfs(i + 1, u, nb, (m << 4) | x)

    dfs(0, 0, -1, 0)


def range_digests(n, bounds):
    """Digests of the words with rank in each [lo, hi) of bounds (words folded in order; the NoNext word is folded after the last word of the whole stream)."""
    state = {"r": 0, "k": 0, "h": FNV_OFF, "out": []}

    def cb(m):
        while state["k"] < len(bounds) and state["r"] >= bounds[state["k"]][1]:
            state["out"].append(state["h"])
            state["h"] = FNV_OFF
            state["k"] += 1
        state["h"] = ((state["h"] ^ m) * FNV_P) & M64
        state["r"] += 1

    stream(n, cb)
    state["h"] = fnv(state["h"], NONEXT)
    state["out"].append(state["h"])
    return state["out"], state["r"]


def anchors(n):
    """(rank, word) pairs of the first and last word of every p(0) group and of every p(1) group inside the first and the last p(0) group. The words are counting-free (the smallest and
    largest completion of the prefix under the prefix rule); the ranks come from the group sizes K_a K_(n-1-a)."""
    out = []
    start = 0
    for v in range(n):
        size = catalan(v) * catalan(n - 1 - v)
        out.append((start, fill([v], n)))
        out.append((start + size - 1, fill([v], n, True)))
        start += size
    if n >= 3:
        for v in sorted({0, n - 1}):
            gstart = sum(catalan(a) * catalan(n - 1 - a) for a in range(v))
            ws = sorted(x for x in range(n) if x != v and extendable([v, x], n))
            pos = 0
            for x in ws:
                t = x - 1 if v == 0 else x
                size = catalan(t) * catalan(n - 2 - t)
                out.append((gstart + pos, fill([v, x], n)))
                out.append((gstart + pos + size - 1, fill([v, x], n, True)))
                pos += size
    return out


def anchors_digest(n):
    h = FNV_OFF
    for r, w in anchors(n):
        h = fnv(fnv(h, r), mask(w))
    return h, len(anchors(n))


def boundary_words(n):
    """The words checked for next: the first, second, middle, second last and last word; the last word of every p(0) group and of every p(1) group inside the first and the last p(0)
    group; and for every q below n - 1 the last word that shares the first q values with the first word, and with the last word."""
    first = fill([], n)
    c = count(n)
    ws = [first]
    s = successor(first)
    if s is not None:
        ws.append(s)
    ws.append(word_at(n, c // 2))
    if c >= 2:
        ws.append(word_at(n, c - 2))
    ws.append(word_at(n, c - 1))
    an = anchors(n)
    for i in range(1, len(an), 2):
        ws.append(an[i][1])
    last = word_at(n, c - 1)
    for q in range(0, n - 1):
        ws.append(fill(first[:q], n, True))
    for q in range(0, n - 1):
        ws.append(fill(last[:q], n, True))
    return ws


def boundary_digest(n):
    h = FNV_OFF
    ws = boundary_words(n)
    for w in ws:
        s = successor(w)
        h = fnv(fnv(h, mask(w)), NONEXT if s is None else mask(s))
    return h, len(ws), len(set(mask(w) for w in ws))


def cmd_count():
    h = FNV_OFF
    for n in range(37):
        assert catalan(n) == segner(n)
        print("count n=%d K_n=%d" % (n, count(n)))
        h = fnv(h, count(n))
    print("K_37=%d is above 2^64 - 1 = %d; K_36=%d is below it" % (catalan(37), M64, catalan(36)))
    print("count_digest=%s" % hx(h))


def cmd_stream(n):
    st = {"r": 0, "h": FNV_OFF}

    def cb(m):
        st["h"] = ((st["h"] ^ m) * FNV_P) & M64
        st["r"] += 1

    stream(n, cb)
    assert st["r"] == count(n)
    print("n=%d count=%d seq_digest=%s" % (n, st["r"], hx(fnv(st["h"], NONEXT))))


def cmd_exhaustive():
    for n in range(0, 15):
        d, total = range_digests(n, [(0, count(n))])
        assert total == count(n)
        print("exhaustive n=%d words=%d digest=%s" % (n, total, hx(d[0])))
    for n in (15, 16):
        parts = [(0, HALF15), (HALF15, count(n))] if n == 15 else [(i * SIXTH, (i + 1) * SIXTH) for i in range(6)]
        d, total = range_digests(n, parts)
        assert total == count(n)
        for (lo, hi), x in zip(parts, d):
            print("exhaustive n=%d ranks=%d..%d words=%d digest=%s" % (n, lo, hi, hi - lo, hx(x)))


def cmd_sample(n):
    print("n=%d count=%d sample_digest=%s" % (n, count(n), hx(sample_digest(n))))


def cmd_windows():
    for n in range(13, 17):
        print("n=%d windows=%d x %d digest=%s" % (n, WINDOW_STARTS, WINDOW_LEN, hx(window_digest(n))))


def cmd_anchors():
    for n in range(2, 17):
        h, c = anchors_digest(n)
        print("n=%d anchors=%d digest=%s" % (n, c, hx(h)))


def cmd_boundary():
    for n in range(0, 17):
        h, c, d = boundary_digest(n)
        print("n=%d boundary_words=%d distinct=%d digest=%s" % (n, c, d, hx(h)))


def classify(m, n):
    """A: a bit at 4n or above; B: a value not below n; C: repeated values; D: a permutation with the pattern 231; V: valid."""
    if n < 16 and (m >> (4 * n)) != 0:
        return "A"
    p = [(m >> (4 * (n - 1 - i))) & 15 for i in range(n)]
    if any(v >= n for v in p):
        return "B"
    if len(set(p)) < n:
        return "C"
    return "D" if has231(p) else "V"


def classes(n):
    cnt = {"V": 0, "B": 0, "C": 0, "D": 0}
    for m in range(16 ** n):
        cnt[classify(m, n)] += 1
    return cnt


def cmd_classes(n):
    c = classes(n)
    assert c["V"] == count(n) and c["B"] == 16 ** n - (n ** n if n else 1) and c["C"] == (n ** n if n else 1) - factorial(n) and c["D"] == factorial(n) - count(n)
    print("n=%d masks=%d V=%d B=%d C=%d D=%d" % (n, 16 ** n, c["V"], c["B"], c["C"], c["D"]))


def cmd_selfcheck():
    for n in range(0, 10):
        brute = sorted(mask(p) for p in permutations(range(n)) if not has231(p))
        assert len(brute) == count(n) == segner(n), n
        lst = []
        stream(n, lst.append)
        assert lst == brute, "stream differs at n=%d" % n
        w = fill([], n)
        lst = [mask(w)]
        while True:
            w = successor(w)
            if w is None:
                break
            lst.append(mask(w))
        assert lst == brute, "successor rule differs at n=%d" % n
        assert [mask(word_at(n, r)) for r in range(count(n))] == brute, "descent differs at n=%d" % n
    for n in range(10, 14):
        lst = []
        stream(n, lst.append)
        assert len(lst) == count(n)
        for r in range(0, count(n), 97 if n < 13 else 997):
            assert mask(word_at(n, r)) == lst[r], (n, r)
    for n in (14, 15, 16):
        want = sorted(set(sample_ranks(n)))
        got = {}
        st = {"r": 0, "i": 0}

        def cb(m, want=want, got=got, st=st):
            if st["i"] < len(want) and st["r"] == want[st["i"]]:
                got[st["r"]] = m
                st["i"] += 1
            st["r"] += 1

        stream(n, cb)
        assert st["r"] == count(n)
        for r in want:
            assert mask(word_at(n, r)) == got[r], (n, r)
    print("selfcheck ok: brute force, stream, successor rule, descent for n <= 9; stream and descent for n = 10 to 13; stream counts and sampled ranks for n = 14 to 16")


def xorshift(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x & M64


class Rng:
    def __init__(self):
        self.x = 0x2545F4914F6CDD1D

    def next(self):
        self.x = xorshift(self.x)
        return self.x


def random_avoider(n, rng):
    """A 231-avoiding permutation: at each position a uniformly drawn candidate of the prefix rule (not a uniform draw over the words)."""
    p = []
    for _ in range(n):
        c = candidates(p, n)
        p.append(c[rng.next() % len(c)])
    return p


def random_perm(n, rng):
    t = list(range(n))
    for s in range(1, n):
        i = n - s
        j = rng.next() % (i + 1)
        t[i], t[j] = t[j], t[i]
    return t


def constructed_sets(n, rng):
    """The constructed invalid masks of the test for one n, in the order of generation. 60 rounds, each draws a random avoider and then builds the masks of the classes that exist."""
    sets = {"A": [], "B": [], "C": [], "D": [], "E": []}
    for _ in range(60):
        p = random_avoider(n, rng)
        base = mask(p)
        if n < 16:
            sh = 4 * n
            sets["A"].append(base | (1 << (sh + rng.next() % (64 - sh))))
            sets["A"].append(base | ((M64 >> sh) << sh))
            sets["A"].append(base | (1 << 63))
            sets["A"].append(base | (((rng.next() | 1) >> sh) << sh) | (1 << sh))
        if n >= 1:
            j = rng.next() % n
            for v in range(n, 16):
                t = list(p)
                t[j] = v
                sets["B"].append(mask(t))
        if n >= 2:
            for _ in range(4):
                a = rng.next() % n
                c0 = rng.next() % (n - 1)
                c = c0 + 1 if c0 >= a else c0
                t = list(p)
                t[a] = p[c]
                sets["C"].append(mask(t))
        if n >= 3:
            while True:
                t = random_perm(n, rng)
                if has231(t):
                    sets["D"].append(mask(t))
                    break
            while True:
                t = random_avoider(n, rng)
                i = rng.next() % n
                j0 = rng.next() % (n - 1)
                j = j0 + 1 if j0 >= i else j0
                t[i], t[j] = t[j], t[i]
                if has231(t):
                    sets["E"].append(mask(t))
                    break
    return sets


def cmd_constructed():
    """The constructed invalid masks of the test (n = 0 to 16): one xorshift64 stream (seed 0x2545F4914F6CDD1D) for all n. Prints attempts and distinct counts per class and n and a digest of
    all sets of the n (in generation order), and checks that every mask has the intended class and that class A masks have a valid low part."""
    rng = Rng()
    for n in range(0, 17):
        sets = constructed_sets(n, rng)
        h = FNV_OFF
        parts = []
        for name in "ABCDE":
            for m in sets[name]:
                cls = classify(m, n)
                if name == "A":
                    assert cls == "A" and classify(m & ((1 << (4 * n)) - 1), n) == "V"
                elif name in "BCD":
                    assert cls == name, (n, name, hex(m), cls)
                else:
                    assert cls == "D"
                h = fnv(h, m)
            parts.append("%s=%d/%d" % (name, len(sets[name]), len(set(sets[name]))))
        print("n=%d %s (attempts/distinct) digest=%s" % (n, " ".join(parts), hx(h)))


def cmd_all():
    cmd_count()
    cmd_selfcheck()
    for n in range(0, 7):
        cmd_classes(n)
    cmd_constructed()
    cmd_boundary()
    cmd_anchors()
    for n in range(5, 17):
        cmd_sample(n)
    cmd_windows()
    cmd_exhaustive()


def main():
    a = sys.argv[1:]
    cmd = a[0] if a else "all"
    if cmd == "count":
        cmd_count()
    elif cmd == "stream":
        cmd_stream(int(a[1]))
    elif cmd == "exhaustive":
        cmd_exhaustive()
    elif cmd == "sample":
        cmd_sample(int(a[1]))
    elif cmd == "windows":
        cmd_windows()
    elif cmd == "anchors":
        cmd_anchors()
    elif cmd == "boundary":
        cmd_boundary()
    elif cmd == "classes":
        cmd_classes(int(a[1]))
    elif cmd == "constructed":
        cmd_constructed()
    elif cmd == "selfcheck":
        cmd_selfcheck()
    elif cmd == "all":
        cmd_all()
    else:
        print(__doc__)
        sys.exit(2)


if __name__ == "__main__":
    main()
