#!/usr/bin/env python3
"""Reference for core/invol (stdlib only). Prints golden digests and exact counts for the extents of tests/invol/invol_tests.cpp.

Usage: python3 tools/invol_ref.py [count|scan N|classes N|all]   (scan 16 takes a few minutes; all runs scan for n = 0 to 15 and classes for n = 0 to 6)

Digest: word-wise FNV-1a 64 over u64 values: h = ((h ^ x) * 0x100000001B3) mod 2^64, offset 0xCBF29CE484222325.

Independence from the library (which ranks with the numbers I_f and the forced-position mask):
- I_n is the closed form sum over k of n! / (2^k k! (n - 2k)!), not the recurrence I_n = I_(n-1) + (n - 1) I_(n-2); both are checked against each other.
- The enumeration of all involutions in lexicographic order is a direct successor rule on the value list (rightmost position that can take a larger value, then the smallest
  completion, which makes every remaining free position a fixed point). It uses no counting, no rank and no unrank. The n = 16 pass streams it in order.
- The ranks of the sampled words are found by streaming the enumeration and picking up the words at the sampled ranks; the library's rank or unrank is never reproduced.
- The successor test data is the enumeration itself: the successor of the word at rank r is the word at rank r + 1 (NoNext after the last). The sample digest folds, for each sampled rank r, the triple r, the word at r, and the word at r + 1 (or the NoNext word).
- Class counts are by brute force over all masks below 16^n for n up to 6, cross-checked with closed forms.
"""
import sys
from itertools import permutations
from math import factorial

M64 = (1 << 64) - 1
FNV_OFF = 0xCBF29CE484222325
FNV_P = 0x100000001B3
NONEXT = M64  # folded into a digest for a NoNext
SAMPLES = 2000
GOLD = 0x9E3779B97F4A7C15


def fnv(h, x):
    return ((h ^ (x & M64)) * FNV_P) & M64


def hx(h):
    return "0x%016X" % h


def i_closed(n):
    return sum(factorial(n) // (2 ** k * factorial(k) * factorial(n - 2 * k)) for k in range(n // 2 + 1))


def i_rec(n):
    a, b = 1, 1
    for k in range(2, n + 1):
        a, b = b, b + (k - 1) * a
    return b if n >= 1 else 1


I = [i_closed(n) for n in range(33)]
assert all(I[n] == i_rec(n) for n in range(33))
assert I[:5] == [1, 1, 2, 4, 10] and I[16] == 46206736 and I[31] == 3666624057550245376 and I[30] == 606917269909048576
assert I[31] <= M64 < I[32] and I[32] == 22481059424730751232


def pack(p):
    m = 0
    for v in p:
        m = (m << 4) | v
    return m


def enum_words(n):
    """All involution masks of n elements in lexicographic order, by the direct successor rule."""
    p = list(range(n))
    yield pack(p)
    while True:
        fm = 0
        for j in range(n):
            if p[j] > j:
                fm |= 1 << p[j]
        # fm now holds the positions forced by all of p; walk q downward, dropping the position forced by p[q]
        found = False
        for q in range(n - 1, -1, -1):
            if p[q] > q:
                fm &= ~(1 << p[q])
            if (fm >> q) & 1:
                continue
            v = max(p[q], q) + 1
            while v < n and (fm >> v) & 1:
                v += 1
            if v < n:
                for j in range(q + 1, n):
                    if j == v:
                        p[j] = q
                    elif not (fm >> j) & 1:
                        p[j] = j
                p[q] = v
                found = True
                break
        if not found:
            return
        yield pack(p)


def sample_ranks(n):
    return [((k * GOLD) & M64) % I[n] for k in range(SAMPLES)]


def scan(n):
    """Digest of the whole enumeration (the sentinel after the last word), the sampled-rank digest, and for n = 16 the digests by first value."""
    want = {}
    for r in sample_ranks(n):
        want[r] = None
        want[r + 1] = None
    h = FNV_OFF
    groups = []
    gh = FNV_OFF
    gfirst = -1
    gsize = 0
    r = 0
    for m in enum_words(n):
        h = ((h ^ m) * FNV_P) & M64
        if n >= 1:
            f = m >> (4 * (n - 1))
            if f != gfirst:
                if gfirst >= 0:
                    groups.append((gfirst, gh, gsize))
                gfirst = f
                gh = FNV_OFF
                gsize = 0
            gh = ((gh ^ m) * FNV_P) & M64
            gsize += 1
        if r in want:
            want[r] = m
        r += 1
    assert r == I[n], (r, I[n])
    h = fnv(h, NONEXT)
    if n >= 1:
        groups.append((gfirst, fnv(gh, NONEXT), gsize))
    sh = FNV_OFF
    for r in sample_ranks(n):
        nxt = want[r + 1] if r + 1 < I[n] else NONEXT
        sh = fnv(fnv(fnv(sh, r), want[r]), nxt)
    return h, sh, groups


def cmd_scan(n):
    h, sh, groups = scan(n)
    print("n=%d count=%d seq_digest=%s sample_digest=%s" % (n, I[n], hx(h), hx(sh)))
    if n == 16:
        # group k = the words whose first value is k; the size is counted while streaming and must equal I_15 for k = 0 and I_14 for k >= 1
        for f, g, sz in groups:
            assert sz == (I[15] if f == 0 else I[14]), (f, sz)
            print("n=16 first=%d size=%d digest=%s" % (f, sz, hx(g)))


def cycle_type_class(p):
    seen = [False] * len(p)
    three = False
    longer = False
    for i in range(len(p)):
        if not seen[i]:
            c, j = 0, i
            while not seen[j]:
                seen[j] = True
                j = p[j]
                c += 1
            if c == 3:
                three = True
            elif c >= 4:
                longer = True
    return "D1" if three else ("D2" if longer else "V")


def classes(n):
    """Brute force over all masks below 16^n (all have no bit at 4n or above): V valid, B a value at or above n, C a repeated value with all values below n,
    D1 distinct values below n with a 3-cycle, D2 distinct values below n, no 3-cycle, a longer cycle."""
    cnt = {"V": 0, "B": 0, "C": 0, "D1": 0, "D2": 0}
    for m in range(16 ** n):
        p = [(m >> (4 * (n - 1 - i))) & 15 for i in range(n)]
        if any(v >= n for v in p):
            cnt["B"] += 1
        elif len(set(p)) < n:
            cnt["C"] += 1
        else:
            cnt[cycle_type_class(p)] += 1
    return cnt


def classes_closed(n):
    d12 = factorial(n) - I[n]
    d1 = sum(1 for p in permutations(range(n)) if cycle_type_class(p) == "D1") if n <= 9 else None
    return {"V": I[n], "B": 16 ** n - n ** n, "C": n ** n - factorial(n), "D1+D2": d12, "D1": d1}


def cmd_classes(n):
    c = classes(n)
    cl = classes_closed(n)
    assert c["V"] == cl["V"] and c["B"] == cl["B"] and c["C"] == cl["C"] and c["D1"] + c["D2"] == cl["D1+D2"] and c["D1"] == cl["D1"]
    print("n=%d masks=%d V=%d B=%d C=%d D1=%d D2=%d" % (n, 16 ** n, c["V"], c["B"], c["C"], c["D1"], c["D2"]))


def cmd_count():
    for n in range(32):
        print("count n=%d I_n=%d" % (n, I[n]))
    print("I_32=%d is above 2^64 - 1 = %d" % (I[32], M64))
    h = FNV_OFF
    for n in range(32):
        h = fnv(h, I[n])
    print("count_digest=%s" % hx(h))


if __name__ == "__main__":
    a = sys.argv[1:] or ["all"]
    if a[0] == "count":
        cmd_count()
    elif a[0] == "scan":
        cmd_scan(int(a[1]))
    elif a[0] == "classes":
        cmd_classes(int(a[1]))
    else:
        cmd_count()
        for n in range(16):
            cmd_scan(n)
        for n in range(7):
            cmd_classes(n)
