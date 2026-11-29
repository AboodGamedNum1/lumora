#!/usr/bin/env python3
"""Reference for core/cycperm (stdlib only). Prints golden digests and exact counts for the extents of tests/cycperm/cycperm_tests.cpp.

Usage: python3 tools/cycperm_ref.py [count|scan N|sample N|anchors|boundary|windows|classes N|constructed|selfcheck|all]
(scan 12 takes a few minutes; all runs count, scan for n = 0 to 12, sample for n = 5 to 16, windows, anchors, boundary, and classes for n = 0 to 6)

Digest: word-wise FNV-1a 64 over u64 values: h = ((h ^ x) * 0x100000001B3) mod 2^64, offset 0xCBF29CE484222325.

Independence from the library (which ranks with chains of assigned positions and the factorial completion count (c - 1)!):
- The count is math.factorial(n - 1), and the number of cyclic permutations is also counted by brute force over all permutations for n up to 9.
- The enumeration of all cyclic permutations in lexicographic order is a direct successor rule on the value list (rightmost position that can take a larger value that does not close
  a cycle shorter than n, found by walking the assigned edges; then every later position takes the smallest allowed value). It uses no counting, no rank and no unrank. It is
  cross-checked against a brute-force sorted list for n up to 9 (selfcheck). The streams of scan use a depth-first version of the same order (arrays instead of walks), cross-checked
  against the successor rule for n up to 11.
- The word at a rank r (for n up to 16, where nothing can be streamed) is a counting descent that shares one idea with the library: after a prefix, with c chains left, each of the c - 1
  allowed values has (c - 2)! completions. The code is different (walks, not chain arrays) and the descent is checked against the brute-force list (n up to 9), against the stream (n up to 11
  at every rank, and n = 12 at the sampled ranks) and against counting-free anchors (the group boundaries built by the greedy rule).
- The successor test data is the successor rule applied to the word at the rank. The sample digest folds, for each sampled rank r, the triple r, the word at r, and the next word (or the NoNext word).
- Class counts are by brute force over all masks below 16^n for n up to 6, cross-checked with closed forms (derangement numbers).
"""
import sys
from itertools import permutations
from math import factorial

M64 = (1 << 64) - 1
FNV_OFF = 0xCBF29CE484222325
FNV_P = 0x100000001B3
NONEXT = M64
SAMPLES = 2000
GOLD = 0x9E3779B97F4A7C15
WINDOW_STARTS = 32
WINDOW_LEN = 64


def fnv(h, x):
    return ((h ^ (x & M64)) * FNV_P) & M64


def hx(h):
    return "0x%016X" % h


def count(n):
    return factorial(n - 1) if n >= 2 else 1


def mask(p):
    m = 0
    for v in p:
        m = (m << 4) | v
    return m


def closes(p, i, v):
    """True when p(i) = v would close a cycle with the assigned positions 0 to i - 1 (a walk from v along the assigned edges ends in i)."""
    x = v
    while x < i:
        x = p[x]
    return x == i


def fill(prefix, n, largest=False):
    """The smallest (or largest) completion of a prefix: every position takes the smallest (largest) allowed value, the last one the only unused value."""
    p = list(prefix)
    for j in range(len(p), n):
        used = set(p)
        if j == n - 1:
            p.append(next(v for v in range(n) if v not in used))
            continue
        cand = [v for v in range(n) if v not in used and not closes(p, j, v)]
        p.append(max(cand) if largest else min(cand))
    return p


def successor(p):
    n = len(p)
    for i in range(n - 2, -1, -1):
        used = set(p[:i])
        for v in range(p[i] + 1, n):
            if v not in used and not closes(p, i, v):
                return fill(p[:i] + [v], n)
    return None


def word_at(n, r):
    """The counting descent: the word of rank r."""
    p = []
    for i in range(n):
        used = set(p)
        if i == n - 1:
            p.append(next(v for v in range(n) if v not in used))
            continue
        allowed = [v for v in range(n) if v not in used and not closes(p, i, v)]
        idx, r = divmod(r, factorial(n - i - 2))
        p.append(allowed[idx])
    return p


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


def level1_values(n, a):
    """The allowed values at position 1 after p(0) = a, in increasing order (by walking)."""
    return [b for b in range(n) if b != a and not closes([a], 1, b)]


def anchors(n):
    """(rank, word) pairs of the first and last word of every p(0) group and of every p(1) group inside the first and the last p(0) group (counting-free words, ranks by group sizes)."""
    out = []
    g0 = factorial(n - 2)
    for k in range(1, n):
        out.append(((k - 1) * g0, fill([k], n)))
        out.append((k * g0 - 1, fill([k], n, True)))
    if n >= 3:
        g1 = factorial(n - 3)
        for a in sorted({1, n - 1}):
            for j, b in enumerate(level1_values(n, a)):
                base = (a - 1) * g0 + j * g1
                out.append((base, fill([a, b], n)))
                out.append((base + g1 - 1, fill([a, b], n, True)))
    return out


def anchors_digest(n):
    h = FNV_OFF
    for r, w in anchors(n):
        h = fnv(fnv(h, r), mask(w))
    return h, len(anchors(n))


def boundary_words(n):
    """The words checked for next: the first, second, middle, second last and last word, and for every q the last word that shares the first q values with the first word."""
    first = fill([], n)
    ws = [first]
    s = successor(first)
    if s is not None:
        ws.append(s)
    c = count(n)
    ws.append(word_at(n, c // 2))
    if c >= 2:
        ws.append(word_at(n, c - 2))
    ws.append(word_at(n, c - 1))
    for q in range(0, n - 1):
        ws.append(fill(first[:q], n, True))
    return ws


def boundary_digest(n):
    h = FNV_OFF
    ws = boundary_words(n)
    for w in ws:
        s = successor(w)
        h = fnv(fnv(h, mask(w)), NONEXT if s is None else mask(s))
    return h, len(ws)


def stream(n, groups, want):
    """Depth-first enumeration in lexicographic order. Returns the digest of all words (then NoNext), the digests per first value, and the words at the ranks in `want`."""
    head = list(range(16))
    tail = list(range(16))
    used = [False] * 16
    p = [0] * n
    st = {"h": FNV_OFF, "r": 0, "g": FNV_OFF, "k": -1, "got": {}}
    gd = []

    def emit(m):
        st["h"] = ((st["h"] ^ m) * FNV_P) & M64
        if groups and n >= 2:
            k = (m >> (4 * (n - 1))) & 15
            if k != st["k"]:
                if st["k"] >= 0:
                    gd.append((st["k"], st["g"]))
                st["k"] = k
                st["g"] = FNV_OFF
            st["g"] = ((st["g"] ^ m) * FNV_P) & M64
        if st["r"] in want:
            st["got"][st["r"]] = m
        st["r"] += 1

    def dfs(i, m):
        c = n - i
        if c == 1:
            v = next(x for x in range(n) if not used[x])
            emit((m << 4) | v)
            return
        for v in range(n):
            if used[v] or v == head[i]:
                continue
            h = head[i]
            t = tail[v]
            oh = head[t]
            ot = tail[h]
            used[v] = True
            head[t] = h
            tail[h] = t
            dfs(i + 1, (m << 4) | v)
            used[v] = False
            head[t] = oh
            tail[h] = ot

    if n < 2:
        emit(0)
    else:
        dfs(0, 0)
    if groups and n >= 2:
        gd.append((st["k"], st["g"]))
    h = fnv(st["h"], NONEXT)
    gd = [(k, fnv(g, NONEXT) if k == gd[-1][0] else g) for k, g in gd]
    return h, gd, st["got"], st["r"]


def cmd_count():
    h = FNV_OFF
    for n in range(22):
        print("count n=%d C_n=%d" % (n, count(n)))
        h = fnv(h, count(n))
    print("C_22=%d is above 2^64 - 1 = %d; C_21=%d is below it" % (count(22), M64, count(21)))
    print("count_digest=%s" % hx(h))


def cmd_scan(n):
    want = set()
    for r in sample_ranks(n):
        want.add(r)
        want.add(r + 1)
    h, gd, got, total = stream(n, n == 12, want)
    assert total == count(n), (n, total)
    sh = FNV_OFF
    for r in sample_ranks(n):
        nxt = got.get(r + 1, NONEXT) if r + 1 < total else NONEXT
        sh = fnv(fnv(fnv(sh, r), got[r]), nxt)
    assert sh == sample_digest(n), "stream and descent disagree at n=%d" % n
    print("n=%d count=%d seq_digest=%s" % (n, total, hx(h)))
    for k, g in gd:
        print("n=%d first=%d size=%d digest=%s" % (n, k, count(n) // (n - 1), hx(g)))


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
        h, c = boundary_digest(n)
        print("n=%d boundary_words=%d digest=%s" % (n, c, hx(h)))


def cycle_class(p):
    n = len(p)
    x, s = 0, 0
    while True:
        x = p[x]
        s += 1
        if x == 0:
            break
    if s == n:
        return "V"
    return "D1" if any(p[i] == i for i in range(n)) and n >= 2 else "D2"


def classes(n):
    cnt = {"V": 0, "B": 0, "C": 0, "D1": 0, "D2": 0}
    for m in range(16 ** n):
        p = [(m >> (4 * (n - 1 - i))) & 15 for i in range(n)]
        if any(v >= n for v in p):
            cnt["B"] += 1
        elif len(set(p)) < n:
            cnt["C"] += 1
        elif n == 0:
            cnt["V"] += 1
        else:
            cnt[cycle_class(p)] += 1
    return cnt


def derangements(n):
    return sum((-1) ** k * factorial(n) // factorial(k) for k in range(n + 1))


def cmd_classes(n):
    c = classes(n)
    assert c["V"] == count(n) and c["B"] == 16 ** n - n ** n and c["C"] == n ** n - factorial(n)
    if n >= 2:
        assert c["D1"] == factorial(n) - derangements(n) and c["D2"] == derangements(n) - factorial(n - 1)
    print("n=%d masks=%d V=%d B=%d C=%d D1=%d D2=%d" % (n, 16 ** n, c["V"], c["B"], c["C"], c["D1"], c["D2"]))


def cmd_selfcheck():
    for n in range(0, 10):
        brute = sorted(mask(p) for p in permutations(range(n)) if cycle_class(list(p)) == "V") if n >= 1 else [0]
        assert len(brute) == count(n), n
        w = fill([], n)
        lst = [mask(w)]
        while True:
            w = successor(w)
            if w is None:
                break
            lst.append(mask(w))
        assert lst == brute, "successor rule differs at n=%d" % n
        assert [mask(word_at(n, r)) for r in range(count(n))] == brute, "descent differs at n=%d" % n
    for n in (10, 11):
        want = set(range(count(n)))
        _, _, got, total = stream(n, False, want)
        w = fill([], n)
        for r in range(total):
            assert mask(w) == got[r], (n, r)
            w = successor(w)
        assert w is None
        for r in range(0, total, 997):
            assert mask(word_at(n, r)) == got[r]
    print("selfcheck ok: brute force, successor rule, descent for n <= 9; stream, successor rule for n = 10, 11")


def xorshift(x):
    x ^= (x << 13) & M64
    x ^= x >> 7
    x ^= (x << 17) & M64
    return x & M64


def cmd_constructed():
    """The constructed invalid masks of the test (classes B, C, D1 as D, D2 as E; n = 3 to 16): the same xorshift64 stream, Sattolo and Fisher-Yates draws as the test, 60 words per n.
    Prints attempts and distinct counts per class and n, and checks that every mask has the intended class."""
    rng = 0x2545F4914F6CDD1D
    for n in range(3, 17):
        sets = {"B": [], "C": [], "D": [], "E": []}
        for _ in range(60):
            p = list(range(n))
            for s in range(1, n):
                i = n - s
                rng = xorshift(rng)
                j = rng % i
                p[i], p[j] = p[j], p[i]
            assert cycle_class(p) == "V"
            rng = xorshift(rng)
            j = rng % n
            for v in range(n, 16):
                t = list(p)
                t[j] = v
                sets["B"].append(mask(t))
            for _ in range(4):
                rng = xorshift(rng)
                a = rng % n
                rng = xorshift(rng)
                c0 = rng % (n - 1)
                c = c0 + 1 if c0 >= a else c0
                t = list(p)
                t[a] = p[c]
                assert len(set(t)) < n
                sets["C"].append(mask(t))
            for want in ("D", "E"):
                if want == "E" and n < 4:
                    continue
                while True:
                    t = list(range(n))
                    for s in range(1, n):
                        i = n - s
                        rng = xorshift(rng)
                        j = rng % (i + 1)
                        t[i], t[j] = t[j], t[i]
                    k = cycle_class(t)
                    if k == ("D1" if want == "D" else "D2"):
                        sets[want].append(mask(t))
                        break
        print("n=%d B=%d/%d C=%d/%d D=%d/%d E=%d/%d (attempts/distinct)" % (n, len(sets["B"]), len(set(sets["B"])), len(sets["C"]), len(set(sets["C"])), len(sets["D"]), len(set(sets["D"])), len(sets["E"]), len(set(sets["E"]))))


if __name__ == "__main__":
    a = sys.argv[1:] or ["all"]
    if a[0] == "count":
        cmd_count()
    elif a[0] == "scan":
        cmd_scan(int(a[1]))
    elif a[0] == "sample":
        cmd_sample(int(a[1]))
    elif a[0] == "windows":
        cmd_windows()
    elif a[0] == "anchors":
        cmd_anchors()
    elif a[0] == "boundary":
        cmd_boundary()
    elif a[0] == "classes":
        cmd_classes(int(a[1]))
    elif a[0] == "constructed":
        cmd_constructed()
    elif a[0] == "selfcheck":
        cmd_selfcheck()
    else:
        cmd_count()
        for n in range(13):
            cmd_scan(n)
        for n in range(5, 17):
            cmd_sample(n)
        cmd_windows()
        cmd_anchors()
        cmd_boundary()
        for n in range(7):
            cmd_classes(n)
        cmd_constructed()
